# Design: Controle Térmico ESP8266

Referência: [spec.md](./spec.md) (FR-###/NFR-### e CA-### citados abaixo).

## Módulos

```text
lib/thermocore/            # lógica pura, sem dependência do Arduino core -> testável em HOST
  include/thermocore/
    safety_fsm.h            # máquina de estados de segurança
    buzzer_pattern.h         # gerador de ciclo ON/OFF por padrão
  src/
    safety_fsm.cpp
    buzzer_pattern.cpp

include/
  config.h                  # pinos, thresholds, timings (compartilhado só pelo firmware Arduino)

src/
  main.cpp                  # setup()/loop(): WiFi AP, DallasTemperature, HTTP server, orquestra thermocore
  web/
    dashboard_html.h         # HTML/CSS/JS do dashboard embutido como PROGMEM (R"HTML(...)HTML")

test/test_thermocore/
  test_main.cpp              # testes Unity (env native) para safety_fsm e buzzer_pattern
```

## Fluxo de dados (loop principal, não bloqueante)

```mermaid
flowchart TD
    A[loop] --> B{millis - lastSample >= 1500ms?}
    B -- não --> H[server.handleClient]
    B -- sim --> C[DallasTemperature.requestTemperatures + getTempC]
    C --> D[SafetyController::update Inputs]
    D --> E[Aplica PWM na resist. + atualiza estado]
    E --> F[BuzzerPattern::update conforme estado]
    F --> G[Atualiza buffer de tendência 120 pontos]
    G --> H
    H --> A
```

## Máquina de estados (SafetyController)

```mermaid
stateDiagram-v2
    [*] --> BOOT_SCAN
    BOOT_SCAN --> IDLE_SAFE: sensor detectado
    IDLE_SAFE --> LOAD_ON: comando ON aceito
    LOAD_ON --> IDLE_SAFE: comando OFF
    IDLE_SAFE --> ALARM_THERMAL: temp >= 80C
    LOAD_ON --> ALARM_THERMAL: temp >= 80C
    IDLE_SAFE --> FAIL_SENSOR: 3 leituras inválidas
    LOAD_ON --> FAIL_SENSOR: 3 leituras inválidas
    ALARM_THERMAL --> IDLE_SAFE: temp < 80C
    FAIL_SENSOR --> IDLE_SAFE: 1 leitura válida (D-012)
```

## Contratos de interface (thermocore, hardware-agnóstico)

`SafetyController::update(Inputs) -> Outputs` é chamado uma vez por ciclo de amostragem (1500 ms), nunca por ISR/timer (FR-SNS-002/NFR-TIM-002). Sem estado compartilhado com nenhum contexto de interrupção — todo o firmware roda no loop principal do Arduino, portanto não há necessidade de `volatile`/seção crítica (não há ISR/DMA neste recurso).

```cpp
struct Inputs {
  bool sensorFoundAtBoot;
  bool readingValid;
  float temperatureC;
  bool controlOnRequested;
  bool controlOffRequested;
};
struct Outputs {
  SystemState state;   // BOOT_SCAN | IDLE_SAFE | LOAD_ON | ALARM_THERMAL | FAIL_SENSOR
  int pwm;              // 0 ou 1023 (FR-CTL-002)
  bool thermalAlarmActive;
  bool sensorFailActive; // dispara FR-ERR-001 / alerta crítico
};
```

`BuzzerPattern::update(nowMs, activate)` guarda apenas a fase do ciclo (uint32_t), sem heap; uma instância para o padrão térmico (150/2000 ms) e outra para falha de sensor (300/5000 ms), mutuamente exclusivas por estado (FR-ALM-001/002).

## Orçamento de memória e tempo

- Flash meta ≈1,5 MB / limite 4 MB (NFR-MEM-001); sem EEPROM/SPIFFS (NFR-MEM-002/003) — HTML embutido via `PROGMEM`.
- Heap livre alvo ≥10 KB em runtime (NFR-MEM-002/CA-MEM-001); buffer de tendência = 120 × `float` (480 bytes) alocado estático (não heap dinâmico).
- Loop não bloqueante: `ESP8266WebServer::handleClient()` chamado a cada iteração; leitura do sensor e lógica de controle só executam quando `millis() - lastSample >= 1500`.

## Reset/boot (ADR-001)

**ADR-001**: sem persistência, todo reset/brownout reinicia em `BOOT_SCAN` com PWM=0 e contadores zerados; não há tentativa de retomar o último estado. *Consequência*: simplicidade e segurança máxima, ao custo de a carga não retomar automaticamente após queda de energia (aceitável — requer novo comando do operador).

## Retomada de carga pós-alarme (ADR-002)

**ADR-002**: ao sair de `ALARM_THERMAL` ou `FAIL_SENSOR` (recuperação, CA-SNS-003), o `SafetyController` transita para `IDLE_SAFE` e **não** retoma `LOAD_ON` automaticamente, mesmo que um comando ON estivesse ativo antes do incidente — a carga só volta a ligar com um novo `POST /control?on=1` explícito. *Contexto*: `docs/descricao.txt` e `spec.md` não definem esse comportamento explicitamente. *Consequência*: evita reaquecimento automático sem supervisão logo após uma condição de risco; custo é exigir intervenção manual do operador. Registrar como premissa a confirmar com o usuário se o comportamento desejado for diferente.

## Alternativas rejeitadas

- Gerar `dashboard.h` via script de build (`tools/gen_dashboard.py`, usado em sessão anterior): rejeitado por simplicidade — HTML embutido diretamente como literal `PROGMEM` evita complexidade de build script e problemas de `__file__` em `extra_scripts` SCons relatados anteriormente.
- Uso de `ArduinoJson` para montar `/json`: rejeitado nesta versão — resposta montada com `snprintf`/`String` manual para reduzir dependências e footprint, dado o conjunto pequeno e fixo de campos.
