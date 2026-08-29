# Tasks: Controle Térmico ESP8266

Referências: [spec.md](./spec.md), [design.md](./design.md).

```text
Tarefa: T-001 Criar platformio.ini (envs nodemcuv2 + native)
Requisitos: NFR-COMPAT-001, NFR-MEM-001
Onde: platformio.ini
Depende de: nenhum
Reutiliza: nenhum
Feito quando: `pio run -e nodemcuv2` e `pio test -e native` reconhecem o projeto
Testes: build
Gate: pio run -e nodemcuv2 --list-targets (sanity)
```

```text
Tarefa: T-002 Implementar SafetyController (FSM pura)
Requisitos: FR-SNS-001/003/004, FR-CTL-001/002/003, FR-SAF-001/002/003
Onde: lib/thermocore/include/thermocore/safety_fsm.h, lib/thermocore/src/safety_fsm.cpp
Depende de: T-001
Reutiliza: nenhum
Feito quando: transições BOOT_SCAN/IDLE_SAFE/LOAD_ON/ALARM_THERMAL/FAIL_SENSOR corretas para todos os casos de CA-SNS-*/CA-SAF-*
Testes: HOST (Unity)
Gate: pio test -e native
```

```text
Tarefa: T-003 Implementar BuzzerPattern
Requisitos: FR-ALM-001/002/003
Onde: lib/thermocore/include/thermocore/buzzer_pattern.h, lib/thermocore/src/buzzer_pattern.cpp
Depende de: T-001
Reutiliza: nenhum
Feito quando: ciclos 150/2000ms e 300/5000ms corretos e reinício de fase ao ativar
Testes: HOST (Unity)
Gate: pio test -e native
```

```text
Tarefa: T-004 Testes Unity para thermocore
Requisitos: CA-SNS-001..003, CA-SAF-001/002, CA-ALM-001/002, CA-ERR-001
Onde: test/test_thermocore/test_main.cpp
Depende de: T-002, T-003
Reutiliza: nenhum
Feito quando: 100% dos casos de aceite testáveis em host cobertos
Testes: HOST (Unity)
Gate: pio test -e native (todos PASS)
```

```text
Tarefa: T-005 Implementar dashboard HTML/CSS/JS embutido
Requisitos: FR-UI-001..008
Onde: src/web/dashboard_html.h
Depende de: nenhum
Reutiliza: nenhum
Feito quando: gauge, gráfico 20-90°C/120 pontos, botão ON/OFF, header de saúde, tooltips, estética industrial (sem Arial/Inter/Roboto, sem gradiente roxo)
Testes: revisão visual (mock local), inspeção manual das diretrizes estéticas
Gate: abrir dashboard_html.h renderizado em navegador com dados mockados
```

```text
Tarefa: T-006 Implementar src/main.cpp (integração de hardware)
Requisitos: FR-NET-001..003, FR-SNS-002, FR-API-001, FR-CTL-003, NFR-TIM-001..003, NFR-MEM-001..003
Onde: include/config.h, src/main.cpp
Depende de: T-002, T-003, T-005
Reutiliza: SafetyController, BuzzerPattern, dashboard_html.h
Feito quando: AP sobe, /json e /control respondem, loop não bloqueante, sem delay()/ISR/timer
Testes: build do alvo; HIL pendente (D-014)
Gate: pio run -e nodemcuv2
```

```text
Tarefa: T-007 Atualizar spec.md (matriz de rastreabilidade) e README.md
Requisitos: todos
Onde: .specs/features/controle-termico/spec.md, README.md
Depende de: T-001..T-006
Reutiliza: nenhum
Feito quando: status PASS/PENDENTE refletem evidência real; README cobre build/teste/gravação/licença
Testes: nenhum (documentação)
Gate: revisão manual
```

## Entregáveis e aceite

- Arquivos de código: `platformio.ini`, `lib/thermocore/**`, `include/config.h`, `src/main.cpp`, `src/web/dashboard_html.h`.
- Testes: `test/test_thermocore/test_main.cpp`.
- Documentação: `README.md`, `spec.md` (rastreabilidade atualizada), `SUMMARY.md`, `HANDSOFF.md`.
- Comando de build: `pio run -e nodemcuv2` (alvo `nodemcuv2`, framework Arduino).
- Comando de teste: `pio test -e native` (nível `HOST`).
- Critérios de aceite rastreados por ID: ver spec.md Seção 8 (matriz de rastreabilidade), atualizada ao final desta execução.
- Pendências: validação `HIL` (hardware real) não realizada nesta execução — aceito por decisão D-014; responsável pela validação física fica como próximo passo do usuário/operador com acesso ao NodeMCU.
