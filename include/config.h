#pragma once

// Pinagem confirmada (spec.md Seção 4 / memória de repositório).
static const int PIN_SENSOR_TEMP = 4;   // D2 / GPIO04 - OneWire (DS18B20)
static const int PIN_BUZZER = 16;       // D0 / GPIO16 - saída digital
static const int PIN_LOAD_PWM = 5;      // D1 / GPIO05 - PWM 0-1023

static const unsigned long SAMPLE_INTERVAL_MS = 1500;  // NFR-TIM-001 (D-011)
static const float THERMAL_THRESHOLD_C = 80.0f;         // FR-SAF-001
static const uint8_t FAIL_DEBOUNCE_COUNT = 3;            // D-010
static const int PWM_ON = 1023;                          // FR-CTL-002

static const uint32_t BUZZER_THERMAL_ON_MS = 150;   // FR-ALM-001
static const uint32_t BUZZER_THERMAL_OFF_MS = 2000;
static const uint32_t BUZZER_FAIL_ON_MS = 300;      // FR-ALM-002
static const uint32_t BUZZER_FAIL_OFF_MS = 5000;

static const size_t TREND_CAPACITY = 120;  // FR-UI-003
static const uint16_t HTTP_PORT = 80;

// Boot scan (setup(), não é a tarefa periódica — retry limitado é aceitável
// aqui, ver lição de sensor-onwire.md: begin() não revarre sem retry).
static const uint8_t BOOT_SCAN_MAX_ATTEMPTS = 10;
static const unsigned long BOOT_SCAN_RETRY_DELAY_MS = 100;
