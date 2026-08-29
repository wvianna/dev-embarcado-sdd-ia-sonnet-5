# Summary: Controle Térmico ESP8266 (2026-08-29)

## Escopo executado
Implementação completa do recurso "Controle Térmico" a partir de
[spec.md](.specs/features/controle-termico/spec.md) e
[design.md](.specs/features/controle-termico/design.md) (escopo **Grande**).

## Entregáveis
- `platformio.ini` (envs `nodemcuv2` e `native`)
- `lib/thermocore/` — `SafetyController` (FSM) e `BuzzerPattern`, lógica pura testável em HOST
- `include/config.h` — pinos e constantes de timing
- `src/main.cpp` — integração de hardware (WiFi AP, HTTP, DS18B20, PWM, buzzer)
- `src/web/dashboard_html.h` — dashboard embutido (tema "painel de instrumentação industrial")
- `test/test_thermocore/test_main.cpp` — 11 testes Unity
- `README.md`, `.specs/features/controle-termico/{spec,design,tasks}.md` atualizados

## Requisitos e critérios atendidos
Ver Seção 8 (matriz de rastreabilidade) de `spec.md` para o detalhamento por ID.
Resumo: todos os `FR-###`/`NFR-###` têm implementação; a maioria dos `CA-###`
tem evidência `HOST` (11/11 PASS) e vários também têm evidência `HIL` real
(rede, API, controle). `CA` ligados a `ALARM_THERMAL`/`FAIL_SENSOR` físicos e
à validação visual do dashboard em navegador ficam `PENDENTE`.

## Build e testes
- `pio test -e native` → **11/11 PASS**.
- `pio run -e nodemcuv2` → **SUCCESS**. Flash 30,4% (317063/1044464 bytes), RAM 38,6% (31584/81920 bytes).
- `pio run -e nodemcuv2 -t upload --upload-port /dev/ttyUSB0` → **SUCCESS** (NodeMCU real, MAC `80:7d:3a:10:10:26`).

## Validação HIL realizada (parcial)
- Boot detectou o DS18B20 (leituras 29–31 °C).
- AP `ESP8266_101026` subiu aberto, DHCP atribuiu IP `192.168.4.100/24` ao cliente.
- `GET /json` retornou todos os campos esperados (`temp`, `state`, `pwm`, `load`,
  `alarm`, `buzzer`, `idle`, `heapFree`, `flashUsedPct`, `uptime`, `trend`).
- `POST /control?on=1|0` ligou/desligou a carga corretamente (`LOAD_ON` ⇄ `IDLE_SAFE`, PWM 1023/0).
- Ao final do teste, a carga foi deixada desligada (`IDLE_SAFE`, PWM 0) por segurança.

## Desvios de especificação (`SPEC_DEVIATION`)
- Nenhum desvio não aprovado. Desvios já aprovados e documentados na spec:
  amostragem 1500 ms (D-011, original era 1000 ms), retomada de carga
  pós-alarme não automática (ADR-002, não especificado originalmente).

## Riscos e pendências residuais
- `ALARM_THERMAL` (temperatura real ≥80 °C) e `FAIL_SENSOR` (desconexão física
  do sensor) não foram exercitados em HIL — requerem manipulação física do
  hardware (fonte de calor controlada / desconectar o DS18B20).
- Validação visual do dashboard em navegador real (estética, tooltips, sem
  rolagem) não foi realizada nesta rodada — o HTML/CSS/JS foi revisado
  manualmente mas não renderizado em navegador.
- Métrica de "idle" é uma aproximação self-calibrada (loops/s relativos a uma
  janela de calibração no boot), não um percentual de OS real — documentado em
  `main.cpp`.
- Uma anomalia pontual foi observada: na primeira consulta a `/json` após
  religar o AP, o estado já aparecia como `LOAD_ON` sem um comando `/control`
  explícito ter sido enviado nesta sessão. Testes subsequentes de ON/OFF
  comportaram-se de forma determinística e correta; não foi possível
  reproduzir a causa raiz. Recomenda-se observar em uso prolongado.
