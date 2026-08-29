# Especificação: Sistema de Monitoramento e Controle Térmico (ESP8266)

- **Status**: Rascunho normativo (recriado a partir de decisões já aprovadas em sessões anteriores; código-fonte não está presente neste estado do repositório e precisa ser (re)implementado).
- **Fonte primária**: [docs/descricao.txt](../../../docs/descricao.txt)
- **Fonte secundária (decisões aprovadas)**: memória de repositório `spec-controle-termico.md` e `sensor-onwire.md`.

## 1. Objetivo e fora de escopo

**Objetivo**: especificar o firmware e o dashboard web de um sistema autônomo de monitoramento e controle térmico sobre NodeMCU v2 (ESP8266), com leitura de um sensor DS18B20, acionamento de uma resistência via PWM e alarme sonoro, operando como Access Point Wi-Fi próprio e servindo uma interface web responsiva.

**Fora de escopo**:
- Persistência de dados (sem EEPROM/SPIFFS/LittleFS).
- Autenticação/criptografia da rede Wi-Fi (AP aberto é decisão intencional, ver NFR-SEC-001).
- Controle PID ou algoritmos de controle além de liga/desliga por PWM fixo (mencionado apenas como evolução futura possível).
- OTA (atualização de firmware remota).

## 2. Contexto e fatos observados

| Item | Valor | Origem |
|---|---|---|
| MCU / placa | ESP8266, NodeMCU v2 | descricao.txt |
| Framework / toolchain | PlatformIO + Arduino | descricao.txt |
| Clock da CPU | 160 MHz (`board_build.f_cpu = 160000000L`) | Decisão aprovada (resolve B-001; HIL confirmou boot e `/json` normais) |
| Estado do código-fonte | `src/`, `lib/thermocore/`, `test/` presentes na árvore mas **vazios** neste checkout | Observado nesta sessão |
| Implementação anterior | Há registro de build/testes/HIL bem-sucedidos em sessão anterior (não reproduzíveis neste estado) | Memória de repositório |

Qualquer item não listado aqui e não presente em `docs/descricao.txt` deve ser tratado como `A CONFIRMAR` antes da implementação (ex.: revisão exata de silício, alimentação da resistência, especificação elétrica do buzzer).

## 3. Atores, estados e eventos

**Atores**: operador humano (via dashboard), firmware (loop de controle), sensor DS18B20, resistência de aquecimento, buzzer, cliente Wi-Fi (navegador).

**Estados do sistema (máquina de segurança)**:
- `BOOT_SCAN`: varredura OneWire em andamento; carga bloqueada.
- `IDLE_SAFE`: sensor detectado, temperatura abaixo do limiar, carga permitida (ligada ou desligada por comando).
- `LOAD_ON`: carga energizada por PWM, sensor saudável, temperatura abaixo do limiar.
- `ALARM_THERMAL`: temperatura ≥ 80 °C — carga forçada a 0, buzzer em ciclo térmico.
- `FAIL_SENSOR`: falha de comunicação/leitura confirmada por debounce — carga forçada a 0, buzzer em ciclo de falha, alerta crítico no dashboard.

**Eventos**: leitura periódica de temperatura, comando ON/OFF via `/control`, falha de leitura, recuperação de leitura, cruzamento do limiar de 80 °C, requisição HTTP `/json`.

## 4. Tabelas de interface de hardware

| Campo | Sensor DS18B20 | Buzzer | Resistência (PWM) |
|---|---|---|---|
| Pino físico / GPIO | D2 / GPIO04 | D0 / GPIO16 | D1 / GPIO05 |
| Nível lógico | 3,3 V | 3,3 V | 3,3 V |
| Protocolo / modo | OneWire, 1 dispositivo esperado | Saída digital (HIGH/LOW) | PWM 10 bits, 0–1023 |
| Faixa / resolução | -55 a 125 °C (uso: 20–90 °C), resolução padrão 12 bits | Binário | 0–1023 (0 = desligado, 1023 = 100%) |
| Taxa / temporização | Amostragem a cada 1500 ms (ver NFR-TIM-001) | Ciclo térmico 150 ms ON / 2000 ms OFF; ciclo de falha 300 ms ON / 5000 ms OFF | Atualizado a cada ciclo de controle não bloqueante |
| ISR / DMA | Nenhum (proibido) | Nenhum | Nenhum |
| Falha / fora da faixa | 3 leituras consecutivas inválidas (~4,5 s) → `FAIL_SENSOR` | N/A | Forçar 0 em `ALARM_THERMAL` ou `FAIL_SENSOR` |

## 5. Requisitos funcionais

**Rede e infraestrutura**
- `FR-NET-001`: o sistema deve subir um Access Point Wi-Fi sem criptografia com SSID derivado do endereço MAC do chip (ex.: `ESP8266_<6hex>`).
- `FR-NET-002`: o AP deve usar IP fixo `192.168.4.1`, gateway `192.168.4.1`, máscara `255.255.255.0`, com servidor DHCP ativo.
- `FR-NET-003`: um servidor HTTP deve escutar na porta 80, servindo o dashboard estático e os endpoints `GET /json` e `POST /control`.

**Sensor e amostragem**
- `FR-SNS-001`: no boot, o firmware deve varrer o barramento OneWire para localizar o endereço do DS18B20; enquanto o sensor não for identificado, o acionamento da carga deve permanecer bloqueado (`BOOT_SCAN`).
- `FR-SNS-002`: a leitura de temperatura deve ocorrer em ciclo não bloqueante baseado em `millis()`, sem uso de `delay()`, interrupções de hardware ou Timers.
- `FR-SNS-003`: falhas de leitura devem ser confirmadas por debounce de 3 leituras consecutivas inválidas antes de transicionar para `FAIL_SENSOR` (decisão D-010, evita falso positivo por glitch único do barramento).
- `FR-SNS-004`: ao voltar a obter leituras válidas após `FAIL_SENSOR`, o sistema deve sair do estado de falha e retomar operação normal imediatamente, assim que a primeira leitura válida for obtida (decisão D-012, sem hold-off adicional).

**Controle de carga**
- `FR-CTL-001`: a resistência só pode ser energizada (PWM > 0) quando o sensor estiver saudável e a temperatura abaixo de 80 °C.
- `FR-CTL-002`: o comando manual ON aplica PWM fixo em 1023 (100%); o comando OFF aplica PWM 0 (decisão do usuário — não há modulação intermediária nesta versão).
- `FR-CTL-003`: o endpoint `POST /control?on=1|0` deve responder com `{"accepted": bool, "on": bool}`, refletindo se o comando foi aceito (bloqueado em `ALARM_THERMAL`/`FAIL_SENSOR`) ou aplicado.

**Segurança térmica**
- `FR-SAF-001`: se a temperatura lida for ≥ 80 °C, o firmware deve forçar PWM = 0 imediatamente, entrando em `ALARM_THERMAL`.
- `FR-SAF-002`: se o estado for `FAIL_SENSOR` (após debounce), o firmware deve forçar PWM = 0 imediatamente e manter a carga bloqueada até leitura válida ser restabelecida.
- `FR-SAF-003`: nenhum comando `/control` pode reverter o desligamento de segurança enquanto a condição de risco persistir.

**Alarme sonoro**
- `FR-ALM-001`: em `ALARM_THERMAL`, o buzzer deve operar em ciclo 150 ms ON / 2000 ms OFF, somente enquanto a condição persistir.
- `FR-ALM-002`: em `FAIL_SENSOR`, o buzzer deve operar em ciclo distinto de 300 ms ON / 5000 ms OFF (decisão do usuário, para diferenciar auditivamente falha de sensor de superaquecimento).
- `FR-ALM-003`: o buzzer deve parar imediatamente ao sair da condição de risco, sem necessidade de reset manual (não latching).

**Diagnóstico e API**
- `FR-ERR-001`: o alerta crítico de falha de sensor no dashboard só deve ser exibido após a confirmação do estado `FAIL_SENSOR` pelo debounce de 3 leituras (decisão D-013); leituras inválidas isoladas não geram alerta, mantendo o alerta sincronizado com a transição de estado.
- `FR-API-001`: `GET /json` deve retornar, no mínimo: `temp`, `state`, `pwm`, `load`, `alarm`, `buzzer`, `idle`, `heapFree`, `flashUsedPct`, `uptime`, `trend` (série para o gráfico de tendência).

**Dashboard (UI/UX)**
- `FR-UI-001`: layout responsivo, tema claro, sem necessidade de rolagem em resoluções desktop.
- `FR-UI-002`: exibição da temperatura simultaneamente via gauge gráfico e valor numérico textual em destaque.
- `FR-UI-003`: gráfico de tendência com escala fixa (não auto-ajustável) de 20 °C a 90 °C, grade de fundo em cinza claro, janela deslizante de 120 pontos (decisão do usuário).
- `FR-UI-004`: botão ON/OFF para a resistência com indicação de estado por cor (verde = ativo, vermelho = desligado).
- `FR-UI-005`: cabeçalho com métricas de saúde do sistema: carga idle (%), uso de RAM, ocupação de Flash.
- `FR-UI-006`: tooltips de ajuda rápida em todos os elementos de controle e visualização.
- `FR-UI-007`: textos da interface em português do Brasil (pt-BR).
- `FR-UI-008` — **direção estética obrigatória**: o dashboard deve adotar um tema visual coeso de "painel de instrumentação industrial" (não um dashboard genérico), aplicando as *Frontend Aesthetics Guidelines*:
  - **Tipografia**: usar um par de fontes com caráter técnico/industrial (ex.: uma fonte de exibição condensada ou monoespaçada para números/leituras + uma fonte de suporte legível para rótulos); evitar Arial, Inter, Roboto e fontes padrão do sistema.
  - **Cor e tema**: tema claro consistente via variáveis CSS, com paleta neutra dominante (cinzas/metais) e um acento saturado único reservado para estados de alerta/alarme — evitar gradientes roxos ou paletas genéricas de IA.
  - **Movimento**: animações funcionais e discretas, preferencialmente CSS puro — ponteiro do gauge com transição suave, revelação escalonada (`animation-delay`) dos painéis no carregamento; nada de micro-interações dispersas sem propósito.
  - **Composição espacial**: layout tipo "painel de controle" de viewport único, sem rolagem, com agrupamento claro por função (leitura, controle, saúde do sistema, tendência).
  - **Fundo e detalhes visuais**: textura/grade sutil evocando painel industrial (não fundo sólido genérico), sombras discretas para profundidade dos cartões/painéis.

## 6. Requisitos não funcionais

- `NFR-TIM-001`: período de amostragem de temperatura = 1500 ms (ajustado por decisão D-011 a partir do valor original de 1000 ms ± 150 ms do `docs/descricao.txt` — registrar como `SPEC_DEVIATION` aprovada).
- `NFR-TIM-002`: proibido uso de `delay()`, interrupções de hardware e Timers para a tarefa de amostragem/controle; toda a lógica deve ser não bloqueante no loop principal.
- `NFR-TIM-003`: o servidor HTTP deve permanecer responsivo durante o processamento da lógica de alarme/monitoramento, sem impedir o watchdog do Wi-Fi de operar (evitar resets inesperados).
- `NFR-MEM-001`: footprint de Flash ≤ 4 MB, com meta de ocupação ≈ 1,5 MB.
- `NFR-MEM-002`: heap livre ≥ 10 KB durante operação normal.
- `NFR-MEM-003`: proibido uso de EEPROM/SPIFFS/LittleFS (sem persistência).
- `NFR-SEC-001`: o AP opera intencionalmente sem criptografia; risco de confidencialidade/integridade é aceito em favor de disponibilidade e simplicidade de reconexão em campo (decisão registrada, não é falha).
- `NFR-COMPAT-001`: ambiente de build PlatformIO com framework Arduino, alvo `nodemcuv2`.

## 7. Critérios de aceitação (DADO / QUANDO / ENTÃO)

- `CA-SNS-001`: DADO que o sensor não é detectado no boot, QUANDO o firmware finaliza o `BOOT_SCAN`, ENTÃO a carga permanece bloqueada (PWM = 0) até detecção bem-sucedida.
- `CA-SNS-002`: DADO 3 leituras inválidas consecutivas, QUANDO a terceira leitura falha, ENTÃO o sistema transiciona para `FAIL_SENSOR` em até 4,5 s desde a primeira falha.
- `CA-SNS-003`: DADO estado `FAIL_SENSOR`, QUANDO uma leitura válida é obtida, ENTÃO o sistema sai de `FAIL_SENSOR` e permite operação normal no mesmo ciclo (sem hold-off adicional).
- `CA-ERR-001`: DADO uma única leitura inválida (sem confirmação por debounce), QUANDO o `/json` é consultado, ENTÃO nenhum alerta crítico de falha de sensor é reportado ainda; o alerta só aparece ao entrar em `FAIL_SENSOR`.
- `CA-SAF-001`: DADO temperatura ≥ 80 °C, QUANDO a leitura é processada, ENTÃO PWM é forçado a 0 no mesmo ciclo de controle.
- `CA-SAF-002`: DADO `ALARM_THERMAL` ou `FAIL_SENSOR` ativo, QUANDO `POST /control?on=1` é recebido, ENTÃO a resposta deve indicar `accepted:false` e a carga permanece desligada.
- `CA-ALM-001`: DADO `ALARM_THERMAL` ativo, QUANDO observado por ≥ 2,15 s, ENTÃO o buzzer deve ter alternado em ciclo 150 ms ON / 2000 ms OFF.
- `CA-ALM-002`: DADO `FAIL_SENSOR` ativo, QUANDO observado por ≥ 5,3 s, ENTÃO o buzzer deve ter alternado em ciclo 300 ms ON / 5000 ms OFF.
- `CA-NET-001`: DADO o AP ativo, QUANDO um cliente se conecta, ENTÃO recebe IP via DHCP na faixa `192.168.4.0/24` e acessa o dashboard em `192.168.4.1:80`.
- `CA-API-001`: DADO o sistema em qualquer estado, QUANDO `GET /json` é chamado, ENTÃO a resposta contém todos os campos de `FR-API-001` com tipos e faixas válidos.
- `CA-UI-001`: DADO o dashboard aberto em resolução desktop (≥1280×800), QUANDO renderizado, ENTÃO não há barra de rolagem vertical.
- `CA-UI-002`: DADO o gráfico de tendência, QUANDO novos pontos chegam, ENTÃO a escala do eixo Y permanece fixa em 20–90 °C e a janela mantém no máximo 120 pontos.
- `CA-UI-003`: DADO qualquer elemento de controle/visualização, QUANDO o usuário passa o cursor (ou foco), ENTÃO um tooltip descritivo em pt-BR é exibido.
- `CA-UI-004`: DADO o tema visual aplicado, QUANDO comparado às diretrizes de estética, ENTÃO não deve usar fontes genéricas (Arial/Inter/Roboto/system-ui) nem paletas padrão de gradiente roxo.
- `CA-MEM-001`: DADO o binário compilado, QUANDO analisado pelo relatório do PlatformIO, ENTÃO Flash ocupada ≤ 4 MB (meta ~1,5 MB) e heap livre em runtime ≥ 10 KB.
- `CA-TIM-001`: DADO o loop principal em execução, QUANDO o código é revisado/instrumentado, ENTÃO nenhuma chamada a `delay()`, `attachInterrupt()` ou APIs de Timer de hardware é usada para a tarefa de amostragem.

## 8. Matriz de rastreabilidade

| Requisito | Critério de aceite | Teste/Evidência planejada | Status |
|---|---|---|---|
| FR-SNS-001 | CA-SNS-001 | HIL: boot sem sensor conectado | PENDENTE (boot **com** sensor validado em HIL 2026-08-29; sem sensor não testado) |
| FR-SNS-002/003 | CA-SNS-002 | Teste HOST (mock de leituras) + HIL (glitch real) | PASS (HOST: `pio test -e native` 11/11); HIL de glitch real PENDENTE |
| FR-SNS-004 | CA-SNS-003 | HIL: reconexão do sensor | PASS (HOST); HIL de desconexão real PENDENTE |
| FR-SAF-001/003 | CA-SAF-001, CA-SAF-002 | Teste HOST (FSM pura) + HIL | PASS (HOST); HIL de aquecimento real até 80°C PENDENTE |
| FR-ALM-001/002/003 | CA-ALM-001, CA-ALM-002 | Teste HOST (temporização) + HIL (áudio) | PASS (HOST); HIL (áudio real) PENDENTE |
| FR-NET-001/002/003 | CA-NET-001 | HIL: conexão de cliente Wi-Fi | PASS (HIL 2026-08-29: AP `ESP8266_101026`, DHCP 192.168.4.100, dashboard/API acessíveis) |
| FR-API-001, FR-CTL-003 | CA-API-001 | Teste HOST (parser JSON) + HIL | PASS (HIL 2026-08-29: `/json` com todos os campos; `/control` on/off validado) |
| FR-UI-001..008 | CA-UI-001..004 | Validação visual em navegador (mock) + revisão manual das diretrizes estéticas | PENDENTE (dashboard implementado; validação visual em navegador real não realizada nesta rodada) |
| NFR-MEM-001/002/003 | CA-MEM-001 | Build PlatformIO (relatório de memória) | PASS (Flash 30,4% de 1044464 bytes / RAM 38,6% de 81920 bytes; heap livre ~43-45KB em runtime HIL) |
| NFR-TIM-001/002 | CA-TIM-001 | Revisão estática de código + HIL (cronometragem) | PASS (revisão estática: sem `delay()`/ISR/Timer no loop periódico; `delay()` usado apenas no boot scan, fora do loop) |

> Atualização 2026-08-29: firmware implementado e gravado no NodeMCU real (`/dev/ttyUSB0`, MAC `80:7d:3a:10:10:26`). Testes HOST 11/11 PASS (`pio test -e native`). Build do alvo OK (`pio run -e nodemcuv2`). HIL parcial confirmou boot com sensor, AP/DHCP, dashboard, `/json` e `/control` (ON/OFF). Cenários de `ALARM_THERMAL` (aquecimento real) e `FAIL_SENSOR` (desconexão física do sensor) não foram exercitados — exigem manipulação física do hardware, registrados como pendência em `HANDSOFF.md`.

## 9. Premissas e decisões já aprovadas

- D-010: debounce de falha do sensor = 3 leituras consecutivas (~4,5 s).
- D-011: amostragem ajustada para 1500 ms (desvio aprovado do valor original de 1000 ms do `docs/descricao.txt`).
- PWM de acionamento manual fixo em 1023 (100%), sem modulação intermediária.
- Padrões de buzzer diferenciados: térmico 150 ms/2 s; falha de sensor 300 ms/5 s.
- Gráfico de tendência com janela de 120 pontos.
- Dashboard em pt-BR, tema "painel de instrumentação industrial".
- Clock da CPU em 160 MHz.
- Pinagem confirmada por varredura multi-pino: sensor em GPIO4/D2 (ROM `28FFE203B41605C2` em teste anterior — endereço real varia por unidade física).
- D-012: recuperação de `FAIL_SENSOR` é imediata (1ª leitura válida já libera a carga), sem hold-off.
- D-013: alerta crítico de falha de sensor só é reportado após a transição confirmada para `FAIL_SENSOR` (não na 1ª leitura inválida isolada).
- D-014: para este marco, evidência HOST (testes unitários) + build para o alvo são suficientes; validação HIL fica registrada como pendência/risco residual, não bloqueante.

## 10. Riscos

- Contato instável do DS18B20 relatado em validação anterior (recomenda-se pull-up 4,7 kΩ e revisão de fiação) — pode gerar falsos `FAIL_SENSOR` mesmo com debounce.
- AP sem criptografia expõe os endpoints `/json` e `/control` a qualquer dispositivo no alcance do Wi-Fi (risco aceito, ver `NFR-SEC-001`).
- Ausência de persistência implica perda de estado (última condição de carga) a cada reset/queda de energia — comportamento esperado, mas deve ser comunicado ao operador.

## 11. Perguntas bloqueadoras

Todas as perguntas bloqueadoras identificadas nesta rodada foram respondidas pelo usuário e incorporadas como decisões D-012, D-013 e D-014 (Seção 9). Nenhum bloqueio pendente no momento; novas ambiguidades que surgirem durante `design.md`/`tasks.md` devem ser registradas aqui.
