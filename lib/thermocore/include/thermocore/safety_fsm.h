#pragma once

#include <cstdint>

namespace thermocore {

enum class SystemState {
  BOOT_SCAN,
  IDLE_SAFE,
  LOAD_ON,
  ALARM_THERMAL,
  FAIL_SENSOR,
};

struct Inputs {
  bool sensorFoundAtBoot = false;
  bool readingValid = false;
  float temperatureC = 0.0f;
  bool controlOnRequested = false;
  bool controlOffRequested = false;
};

struct Outputs {
  SystemState state = SystemState::BOOT_SCAN;
  int pwm = 0;
  bool thermalAlarmActive = false;
  bool sensorFailActive = false;
  bool controlAccepted = false;
};

// Máquina de segurança pura (sem I/O). update() deve ser chamado uma vez por
// ciclo de amostragem do sensor (ver NFR-TIM-001/002 em spec.md); nunca a
// partir de ISR. applyControl() pode ser chamado a qualquer momento (ex.: no
// handler HTTP de /control) para resposta imediata do botão ON/OFF, sem
// afetar o contador de debounce de falha do sensor.
class SafetyController {
 public:
  SafetyController(float thresholdC = 80.0f, uint8_t debounceCount = 3,
                    int pwmOn = 1023);

  Outputs update(const Inputs& in);
  Outputs applyControl(bool onRequested, bool offRequested);
  SystemState state() const { return state_; }

 private:
  SystemState state_ = SystemState::BOOT_SCAN;
  uint8_t invalidStreak_ = 0;
  bool loadRequested_ = false;
  bool riskActive_ = false;
  const float thresholdC_;
  const uint8_t debounceCount_;
  const int pwmOn_;
};

}  // namespace thermocore
