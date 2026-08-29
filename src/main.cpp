#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "config.h"
#include "thermocore/buzzer_pattern.h"
#include "thermocore/safety_fsm.h"
#include "web/dashboard_html.h"

namespace {

OneWire oneWire(PIN_SENSOR_TEMP);
DallasTemperature sensors(&oneWire);
DeviceAddress sensorAddr;
bool sensorFound = false;

ESP8266WebServer server(HTTP_PORT);

thermocore::SafetyController safety(THERMAL_THRESHOLD_C, FAIL_DEBOUNCE_COUNT,
                                     PWM_ON);
thermocore::BuzzerPattern buzzerThermal(BUZZER_THERMAL_ON_MS,
                                        BUZZER_THERMAL_OFF_MS);
thermocore::BuzzerPattern buzzerFail(BUZZER_FAIL_ON_MS, BUZZER_FAIL_OFF_MS);

thermocore::Outputs lastOutputs;
float lastTempC = 0.0f;
bool lastBuzzerOn = false;
unsigned long lastSampleMs = 0;

float trendBuf[TREND_CAPACITY];
size_t trendCount = 0;
size_t trendNext = 0;

unsigned long idleWindowStart = 0;
unsigned long idleLoopCount = 0;
unsigned long idleRefLoopsPerSec = 1;
int idlePercent = 0;

void applyPwm(int pwm) { analogWrite(PIN_LOAD_PWM, pwm); }

void pushTrend(float value) {
  trendBuf[trendNext] = value;
  trendNext = (trendNext + 1) % TREND_CAPACITY;
  if (trendCount < TREND_CAPACITY) trendCount++;
}

const char* stateName(thermocore::SystemState s) {
  switch (s) {
    case thermocore::SystemState::BOOT_SCAN: return "BOOT_SCAN";
    case thermocore::SystemState::IDLE_SAFE: return "IDLE_SAFE";
    case thermocore::SystemState::LOAD_ON: return "LOAD_ON";
    case thermocore::SystemState::ALARM_THERMAL: return "ALARM_THERMAL";
    case thermocore::SystemState::FAIL_SENSOR: return "FAIL_SENSOR";
  }
  return "UNKNOWN";
}

void handleRoot() { server.send_P(200, "text/html", DASHBOARD_HTML); }

void handleJson() {
  static char buf[2048];
  const uint32_t sketchSize = ESP.getSketchSize();
  const uint32_t freeSketch = ESP.getFreeSketchSpace();
  const int flashUsedPct =
      (int)((sketchSize * 100UL) / (sketchSize + freeSketch));

  int n = snprintf(
      buf, sizeof(buf),
      "{\"temp\":%.1f,\"state\":\"%s\",\"pwm\":%d,\"load\":%s,\"alarm\":%s,"
      "\"buzzer\":%s,\"idle\":%d,\"heapFree\":%lu,\"flashUsedPct\":%d,"
      "\"uptime\":%lu,\"trend\":[",
      lastTempC, stateName(lastOutputs.state), lastOutputs.pwm,
      lastOutputs.state == thermocore::SystemState::LOAD_ON ? "true" : "false",
      lastOutputs.thermalAlarmActive ? "true" : "false",
      lastBuzzerOn ? "true" : "false", idlePercent,
      (unsigned long)ESP.getFreeHeap(), flashUsedPct,
      (unsigned long)(millis() / 1000));

  const size_t oldest = (trendCount < TREND_CAPACITY) ? 0 : trendNext;
  for (size_t i = 0; i < trendCount && n < (int)sizeof(buf); i++) {
    const size_t idx = (oldest + i) % TREND_CAPACITY;
    n += snprintf(buf + n, sizeof(buf) - n, "%s%.1f", i == 0 ? "" : ",",
                  trendBuf[idx]);
  }
  snprintf(buf + n, sizeof(buf) - n, "]}");
  server.send(200, "application/json", buf);
}

void handleControl() {
  bool on = false;
  bool off = false;
  if (server.hasArg("on")) {
    const String v = server.arg("on");
    if (v == "1") on = true;
    else if (v == "0") off = true;
  }
  const auto out = safety.applyControl(on, off);
  lastOutputs.state = out.state;
  lastOutputs.pwm = out.pwm;
  applyPwm(out.pwm);

  char buf[64];
  snprintf(buf, sizeof(buf), "{\"accepted\":%s,\"on\":%s}",
           out.controlAccepted ? "true" : "false",
           out.state == thermocore::SystemState::LOAD_ON ? "true" : "false");
  server.send(200, "application/json", buf);
}

// Varredura de boot (FR-SNS-001). Retry limitado é aceitável apenas aqui,
// antes do loop periódico entrar em regime (ver sensor-onwire.md: begin()
// não revarre sozinho, precisa ser chamado de novo a cada tentativa).
bool scanOneWireAtBoot() {
  for (uint8_t attempt = 0; attempt < BOOT_SCAN_MAX_ATTEMPTS; attempt++) {
    sensors.begin();
    if (sensors.getDeviceCount() > 0 && sensors.getAddress(sensorAddr, 0)) {
      return true;
    }
    delay(BOOT_SCAN_RETRY_DELAY_MS);
  }
  return false;
}

String buildApSsid() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  return "ESP8266_" + mac.substring(6);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  analogWriteRange(1023);
  applyPwm(0);

  sensorFound = scanOneWireAtBoot();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
                     IPAddress(255, 255, 255, 0));
  WiFi.softAP(buildApSsid().c_str());  // AP aberto, ver NFR-SEC-001

  server.on("/", HTTP_GET, handleRoot);
  server.on("/json", HTTP_GET, handleJson);
  server.on("/control", HTTP_POST, handleControl);
  server.begin();

  // Calibração do metric de "idle": mede loops/s logo após o boot (com AP e
  // servidor já ativos) como referência de 100% ocioso.
  const unsigned long calStart = millis();
  unsigned long calCount = 0;
  while (millis() - calStart < 1000) {
    server.handleClient();
    calCount++;
  }
  idleRefLoopsPerSec = calCount > 0 ? calCount : 1;
  idleWindowStart = millis();

  thermocore::Inputs boot;
  boot.sensorFoundAtBoot = sensorFound;
  lastOutputs = safety.update(boot);
}

void loop() {
  server.handleClient();
  const unsigned long now = millis();

  idleLoopCount++;
  if (now - idleWindowStart >= 1000) {
    idlePercent = constrain(
        (int)((idleLoopCount * 100UL) / idleRefLoopsPerSec), 0, 100);
    idleLoopCount = 0;
    idleWindowStart = now;
  }

  // Buzzer atualizado a cada iteração do loop (NFR-TIM-002: sem delay/ISR).
  const bool thermalOn =
      buzzerThermal.update(now, lastOutputs.thermalAlarmActive);
  const bool failOn = buzzerFail.update(now, lastOutputs.sensorFailActive);
  lastBuzzerOn = thermalOn || failOn;
  digitalWrite(PIN_BUZZER, lastBuzzerOn ? HIGH : LOW);

  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;

    thermocore::Inputs in;
    in.sensorFoundAtBoot = sensorFound;
    if (sensorFound) {
      sensors.requestTemperatures();
      const float t = sensors.getTempC(sensorAddr);
      const bool valid =
          (t != DEVICE_DISCONNECTED_C) && (t > -55.0f) && (t < 125.0f);
      in.readingValid = valid;
      in.temperatureC = t;
      if (valid) lastTempC = t;
    }

    lastOutputs = safety.update(in);
    applyPwm(lastOutputs.pwm);
    if (in.readingValid) pushTrend(lastTempC);
  }
}
