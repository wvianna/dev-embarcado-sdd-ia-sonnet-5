#pragma once

#include <cstdint>

namespace thermocore {

// Gerador de ciclo ON/OFF não bloqueante (ex.: buzzer). update() deve ser
// chamado a cada iteração do loop principal, nunca a partir de ISR/Timer.
class BuzzerPattern {
 public:
  BuzzerPattern(uint32_t onMs, uint32_t offMs) : onMs_(onMs), offMs_(offMs) {}

  // nowMs: millis() atual. activate: se o padrão deve estar em execução.
  // Retorna true se o pino deve estar em nível ativo (ON) neste instante.
  bool update(uint32_t nowMs, bool activate) {
    if (!activate) {
      wasActive_ = false;
      return false;
    }
    if (!wasActive_) {
      wasActive_ = true;
      phaseStart_ = nowMs;
    }
    const uint32_t elapsed = nowMs - phaseStart_;
    const uint32_t cycle = onMs_ + offMs_;
    const uint32_t pos = elapsed % cycle;
    return pos < onMs_;
  }

 private:
  const uint32_t onMs_;
  const uint32_t offMs_;
  uint32_t phaseStart_ = 0;
  bool wasActive_ = false;
};

}  // namespace thermocore
