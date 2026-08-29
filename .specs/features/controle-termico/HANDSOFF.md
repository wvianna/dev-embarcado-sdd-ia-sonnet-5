# Handsoff: Controle Térmico ESP8266

## Estado atual
Firmware completo implementado, testado em HOST (11/11) e compilado para o
alvo (`nodemcuv2`). Gravado e parcialmente validado em HIL no NodeMCU real
(`/dev/ttyUSB0`, MAC `80:7d:3a:10:10:26`, AP `ESP8266_101026`) em 2026-08-29.
Ao final da sessão, a carga foi deixada desligada (`IDLE_SAFE`, PWM 0).

## Objetivo restante
1. Validar `ALARM_THERMAL` com temperatura real ≥80 °C (fonte de calor
   controlada aplicada ao DS18B20) e confirmar PWM=0 + buzzer 150ms/2s.
2. Validar `FAIL_SENSOR` desconectando fisicamente o DS18B20 e confirmar
   transição após 3 leituras inválidas (~4,5s) + buzzer 300ms/5s + PWM=0.
3. Abrir o dashboard (`http://192.168.4.1/`) em um navegador real conectado ao
   AP e validar: sem rolagem em desktop, tooltips, gauge, gráfico de
   tendência, botão ON/OFF, direção estética industrial (`FR-UI-001..008`).
4. Investigar a anomalia registrada em `SUMMARY.md` (estado `LOAD_ON`
   inesperado na primeira consulta) se ela se repetir — verificar se algum
   cliente de rede (ex.: connectivity-check do SO) está enviando requisições
   HTTP automáticas ao AP.

## Arquivos relevantes
- Lógica: `lib/thermocore/include/thermocore/{safety_fsm,buzzer_pattern}.h`, `lib/thermocore/src/*.cpp`
- Firmware: `src/main.cpp`, `include/config.h`, `src/web/dashboard_html.h`
- Testes: `test/test_thermocore/test_main.cpp`
- Especificação: `.specs/features/controle-termico/{spec,design,tasks,SUMMARY}.md`

## Comandos já executados (com resultado)
- `pio test -e native` → 11/11 PASS.
- `pio run -e nodemcuv2` → SUCCESS (Flash 30,4%, RAM 38,6%).
- `pio run -e nodemcuv2 -t upload --upload-port /dev/ttyUSB0` → SUCCESS.
- `curl http://192.168.4.1/json` → campos completos, sensor lendo ~29-31°C.
- `curl -X POST 'http://192.168.4.1/control?on=1'` / `on=0` → aceito, PWM e estado corretos.

## Bloqueios de hardware/ambiente
- Não há forma segura de elevar a temperatura do sensor a 80°C nem de
  desconectá-lo remotamente a partir desta sessão (ações físicas exigem
  presença do operador junto ao NodeMCU).
- `esptool.py` standalone não está no PATH (`pio run -t upload` funciona via
  o esptool empacotado do PlatformIO; não usar `esptool.py` diretamente).

## Critério para considerar o trabalho concluído
Todos os `CA-###` da Seção 8 de `spec.md` com status `PASS` ou `PENDENTE`
justificado (nenhum `FAIL` sem correção). Pendências físicas (itens 1-3 acima)
resolvidas ou re-registradas como risco aceito pelo usuário.
