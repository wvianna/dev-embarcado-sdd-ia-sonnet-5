# Sistema de Monitoramento e Controle Térmico (ESP8266)

Firmware PlatformIO/Arduino para NodeMCU v2 (ESP8266): lê um sensor DS18B20,
controla uma resistência via PWM com lógica de segurança térmica, sinaliza
alarmes por buzzer e expõe um dashboard web servido pelo próprio AP Wi-Fi.

Especificação completa: [.specs/features/controle-termico/spec.md](.specs/features/controle-termico/spec.md)
(requisitos `FR-###`/`NFR-###`, critérios `CA-###`) e
[design.md](.specs/features/controle-termico/design.md) (arquitetura, FSM, ADRs).

> **Nota sobre uso de IA**: a especificação e a implementação deste projeto
> foram conduzidas com o GitHub Copilot usando o modelo **Claude Sonnet 5**,
> seguindo um fluxo de desenvolvimento orientado a especificações (SDD).

## Arquitetura

```text
lib/thermocore/     lógica pura (FSM de segurança + padrão de buzzer), testável em HOST
src/main.cpp         integração de hardware: WiFi AP, HTTP server, sensor, PWM, buzzer
src/web/             dashboard HTML/CSS/JS embutido como PROGMEM
include/config.h      pinos e constantes de timing
test/test_thermocore/ testes Unity (env native)
```

```mermaid
stateDiagram-v2
    [*] --> BOOT_SCAN
    BOOT_SCAN --> IDLE_SAFE: sensor detectado
    IDLE_SAFE --> LOAD_ON: comando ON
    LOAD_ON --> IDLE_SAFE: comando OFF
    IDLE_SAFE --> ALARM_THERMAL: temp >= 80°C
    LOAD_ON --> ALARM_THERMAL: temp >= 80°C
    IDLE_SAFE --> FAIL_SENSOR: 3 leituras inválidas
    LOAD_ON --> FAIL_SENSOR: 3 leituras inválidas
    ALARM_THERMAL --> IDLE_SAFE: temp < 80°C
    FAIL_SENSOR --> IDLE_SAFE: 1 leitura válida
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

## Dashboard

![Dashboard do painel térmico](imagens/dashboard.png)

## Pinagem (NodeMCU v2)

| Componente | Pino | GPIO |
|---|---|---|
| Sensor DS18B20 (OneWire) | D2 | GPIO04 |
| Buzzer | D0 | GPIO16 |
| Resistência (PWM 0–1023) | D1 | GPIO05 |

## Build

```bash
pio run -e nodemcuv2       # compila o firmware para o alvo
pio test -e native         # roda os testes Unity da lógica pura (HOST)
```

## Gravação e monitoramento

```bash
pio run -e nodemcuv2 -t upload --upload-port /dev/ttyUSB0
pio device monitor -p /dev/ttyUSB0 -b 115200
```

## Validação física (HIL)

1. Após o boot, o ESP8266 sobe um Access Point aberto `ESP8266_<6hex da MAC>`
   com IP fixo `192.168.4.1/24` e servidor DHCP.
2. Conecte-se ao AP (sem senha) e acesse `http://192.168.4.1/` para o dashboard,
   ou consulte a API diretamente:

```bash
curl http://192.168.4.1/json
curl -X POST 'http://192.168.4.1/control?on=1'
curl -X POST 'http://192.168.4.1/control?on=0'
```

3. Resultado observado (2026-08-29, NodeMCU real em `/dev/ttyUSB0`, MAC
   `80:7d:3a:10:10:26`, AP `ESP8266_101026`): boot detectou o sensor
   (leituras ~29–31 °C), AP/DHCP funcionaram, `/json` retornou todos os campos
   esperados com `trend` de até 120 pontos, e `/control` ligou/desligou a
   carga corretamente (`LOAD_ON` ⇄ `IDLE_SAFE`, PWM 1023/0). Cenários de
   `ALARM_THERMAL` (aquecer até 80 °C) e `FAIL_SENSOR` (desconectar o sensor)
   **não foram exercitados fisicamente** nesta rodada — requerem manipulação
   física do hardware e ficam como pendência (ver `HANDSOFF.md`).

## Licença

Apache License 2.0 — Copyright 2026 sdd-embarcado-estudo-caso-V3 contributors.

Licenciado sob a Apache License, Versão 2.0 ("Licença"); você não pode usar
este arquivo exceto em conformidade com a Licença. Você pode obter uma cópia
da Licença em http://www.apache.org/licenses/LICENSE-2.0. Salvo exigência
legal ou acordo por escrito, o software distribuído sob a Licença é
distribuído "COMO ESTÁ", sem garantias ou condições de qualquer tipo,
expressas ou implícitas.
