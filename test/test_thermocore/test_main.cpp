#include <unity.h>

#include "thermocore/buzzer_pattern.h"
#include "thermocore/safety_fsm.h"

using thermocore::BuzzerPattern;
using thermocore::Inputs;
using thermocore::SafetyController;
using thermocore::SystemState;

void setUp(void) {}
void tearDown(void) {}

// CA-SNS-001: sem sensor detectado, carga permanece bloqueada em BOOT_SCAN.
static void test_boot_scan_blocks_load_until_sensor_found(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = false;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::BOOT_SCAN, out.state);
  TEST_ASSERT_EQUAL(0, out.pwm);

  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
}

// FR-CTL-002: comando ON aplica PWM fixo 1023; OFF aplica 0.
static void test_control_on_off_fixed_pwm(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  ctrl.update(in);  // sai de BOOT_SCAN

  in.controlOnRequested = true;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::LOAD_ON, out.state);
  TEST_ASSERT_EQUAL(1023, out.pwm);
  TEST_ASSERT_TRUE(out.controlAccepted);

  in.controlOnRequested = false;
  in.controlOffRequested = true;
  out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
  TEST_ASSERT_EQUAL(0, out.pwm);
}

// CA-SAF-001: temperatura >= 80C força PWM=0 no mesmo ciclo.
static void test_thermal_alarm_forces_pwm_zero(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  ctrl.update(in);
  in.controlOnRequested = true;
  ctrl.update(in);  // LOAD_ON

  in.temperatureC = 80.0f;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::ALARM_THERMAL, out.state);
  TEST_ASSERT_EQUAL(0, out.pwm);
  TEST_ASSERT_TRUE(out.thermalAlarmActive);
}

// CA-SAF-002: comando ON é rejeitado durante ALARM_THERMAL.
static void test_control_on_rejected_during_alarm(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 85.0f;
  ctrl.update(in);  // ALARM_THERMAL

  in.controlOnRequested = true;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::ALARM_THERMAL, out.state);
  TEST_ASSERT_FALSE(out.controlAccepted);
  TEST_ASSERT_EQUAL(0, out.pwm);
}

// CA-SNS-002: 3 leituras inválidas consecutivas confirmam FAIL_SENSOR.
static void test_fail_sensor_after_three_invalid_readings(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  ctrl.update(in);  // IDLE_SAFE

  in.readingValid = false;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
  out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
  out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::FAIL_SENSOR, out.state);
  TEST_ASSERT_TRUE(out.sensorFailActive);
  TEST_ASSERT_EQUAL(0, out.pwm);
}

// CA-SNS-003 / D-012: 1 leitura válida já recupera de FAIL_SENSOR no mesmo ciclo.
static void test_fail_sensor_recovers_immediately(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = false;
  in.temperatureC = 25.0f;
  ctrl.update(in);  // sai de BOOT_SCAN (não conta como leitura inválida)
  ctrl.update(in);
  ctrl.update(in);
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::FAIL_SENSOR, out.state);

  in.readingValid = true;
  out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
  TEST_ASSERT_FALSE(out.sensorFailActive);
}

// ADR-002: carga não retoma automaticamente após sair de FAIL_SENSOR/ALARM.
static void test_load_does_not_resume_automatically_after_fail(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  ctrl.update(in);
  in.controlOnRequested = true;
  ctrl.update(in);  // LOAD_ON

  in.readingValid = false;
  ctrl.update(in);
  ctrl.update(in);
  ctrl.update(in);  // FAIL_SENSOR, loadRequested_ zerado

  in.readingValid = true;
  in.controlOnRequested = false;
  auto out = ctrl.update(in);
  TEST_ASSERT_EQUAL(SystemState::IDLE_SAFE, out.state);
  TEST_ASSERT_EQUAL(0, out.pwm);
}

// FR-ALM-001: buzzer térmico alterna 150ms ON / 2000ms OFF.
static void test_buzzer_thermal_cycle(void) {
  BuzzerPattern buzzer(150, 2000);
  TEST_ASSERT_TRUE(buzzer.update(0, true));
  TEST_ASSERT_TRUE(buzzer.update(149, true));
  TEST_ASSERT_FALSE(buzzer.update(150, true));
  TEST_ASSERT_FALSE(buzzer.update(2149, true));
  TEST_ASSERT_TRUE(buzzer.update(2150, true));
}

// FR-ALM-003: buzzer para imediatamente quando activate=false (não latching).
static void test_buzzer_stops_when_deactivated(void) {
  BuzzerPattern buzzer(150, 2000);
  buzzer.update(0, true);
  TEST_ASSERT_FALSE(buzzer.update(50, false));
  // Reativado, a fase deve reiniciar do zero.
  TEST_ASSERT_TRUE(buzzer.update(10000, true));
}

// applyControl(): resposta imediata do botão ON/OFF (usada pelo handler HTTP
// de /control) sem afetar o contador de debounce de falha do sensor.
static void test_apply_control_responds_immediately_when_safe(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 25.0f;
  ctrl.update(in);  // IDLE_SAFE

  auto out = ctrl.applyControl(/*on=*/true, /*off=*/false);
  TEST_ASSERT_TRUE(out.controlAccepted);
  TEST_ASSERT_EQUAL(SystemState::LOAD_ON, out.state);
  TEST_ASSERT_EQUAL(1023, out.pwm);
}

// applyControl() não pode ligar a carga durante ALARM_THERMAL/FAIL_SENSOR.
static void test_apply_control_blocked_during_risk(void) {
  SafetyController ctrl;
  Inputs in;
  in.sensorFoundAtBoot = true;
  in.readingValid = true;
  in.temperatureC = 85.0f;
  ctrl.update(in);  // sai de BOOT_SCAN (temperatura ainda não avaliada)
  ctrl.update(in);  // ALARM_THERMAL

  auto out = ctrl.applyControl(/*on=*/true, /*off=*/false);
  TEST_ASSERT_FALSE(out.controlAccepted);
  TEST_ASSERT_EQUAL(SystemState::ALARM_THERMAL, out.state);
  TEST_ASSERT_EQUAL(0, out.pwm);
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_boot_scan_blocks_load_until_sensor_found);
  RUN_TEST(test_control_on_off_fixed_pwm);
  RUN_TEST(test_thermal_alarm_forces_pwm_zero);
  RUN_TEST(test_control_on_rejected_during_alarm);
  RUN_TEST(test_fail_sensor_after_three_invalid_readings);
  RUN_TEST(test_fail_sensor_recovers_immediately);
  RUN_TEST(test_load_does_not_resume_automatically_after_fail);
  RUN_TEST(test_buzzer_thermal_cycle);
  RUN_TEST(test_buzzer_stops_when_deactivated);
  RUN_TEST(test_apply_control_responds_immediately_when_safe);
  RUN_TEST(test_apply_control_blocked_during_risk);
  return UNITY_END();
}
