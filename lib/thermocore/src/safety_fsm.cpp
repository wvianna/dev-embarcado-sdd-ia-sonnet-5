#include "thermocore/safety_fsm.h"

namespace thermocore {

SafetyController::SafetyController(float thresholdC, uint8_t debounceCount,
                                    int pwmOn)
    : thresholdC_(thresholdC), debounceCount_(debounceCount), pwmOn_(pwmOn) {}

Outputs SafetyController::update(const Inputs& in) {
  Outputs out;

  if (state_ == SystemState::BOOT_SCAN) {
    if (in.sensorFoundAtBoot) {
      state_ = SystemState::IDLE_SAFE;
      invalidStreak_ = 0;
      loadRequested_ = false;
    }
    out.state = state_;
    out.pwm = 0;
    return out;
  }

  // Debounce de falha de leitura (D-010): só confirma FAIL_SENSOR após N
  // leituras inválidas consecutivas; uma única leitura válida já zera o
  // contador (recuperação imediata, D-012).
  if (in.readingValid) {
    invalidStreak_ = 0;
  } else if (invalidStreak_ < 255) {
    invalidStreak_++;
  }

  const bool failConfirmed = invalidStreak_ >= debounceCount_;
  const bool thermalTrip = in.readingValid && in.temperatureC >= thresholdC_;
  const bool riskActive = failConfirmed || thermalTrip;
  riskActive_ = riskActive;

  // Comandos manuais (FR-CTL-002/003, FR-SAF-003): OFF sempre aceito; ON só
  // é aceito fora de condição de risco.
  bool controlAccepted = false;
  if (in.controlOffRequested) {
    loadRequested_ = false;
    controlAccepted = true;
  } else if (in.controlOnRequested) {
    if (!riskActive) {
      loadRequested_ = true;
      controlAccepted = true;
    }
  }

  SystemState newState;
  int pwm;
  bool thermalAlarm = false;
  bool sensorFail = false;

  if (failConfirmed) {
    newState = SystemState::FAIL_SENSOR;
    pwm = 0;
    sensorFail = true;
    loadRequested_ = false;  // exige novo comando ON após recuperação (ADR-002)
  } else if (thermalTrip) {
    newState = SystemState::ALARM_THERMAL;
    pwm = 0;
    thermalAlarm = true;
    loadRequested_ = false;  // idem, evita retomada automática pós-alarme
  } else {
    newState = loadRequested_ ? SystemState::LOAD_ON : SystemState::IDLE_SAFE;
    pwm = loadRequested_ ? pwmOn_ : 0;
  }

  state_ = newState;
  out.state = newState;
  out.pwm = pwm;
  out.thermalAlarmActive = thermalAlarm;
  out.sensorFailActive = sensorFail;
  out.controlAccepted = controlAccepted;
  return out;
}

Outputs SafetyController::applyControl(bool onRequested, bool offRequested) {
  Outputs out;

  if (state_ == SystemState::BOOT_SCAN) {
    out.state = state_;
    out.pwm = 0;
    return out;
  }

  bool controlAccepted = false;
  if (offRequested) {
    loadRequested_ = false;
    controlAccepted = true;
  } else if (onRequested) {
    if (!riskActive_) {
      loadRequested_ = true;
      controlAccepted = true;
    }
  }

  SystemState newState = state_;
  int pwm = 0;
  bool thermalAlarm = (state_ == SystemState::ALARM_THERMAL);
  bool sensorFail = (state_ == SystemState::FAIL_SENSOR);

  if (!riskActive_) {
    newState = loadRequested_ ? SystemState::LOAD_ON : SystemState::IDLE_SAFE;
    pwm = loadRequested_ ? pwmOn_ : 0;
    state_ = newState;
  }

  out.state = newState;
  out.pwm = pwm;
  out.thermalAlarmActive = thermalAlarm;
  out.sensorFailActive = sensorFail;
  out.controlAccepted = controlAccepted;
  return out;
}

}  // namespace thermocore
