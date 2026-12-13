# Dicionário do CSV de bancada

Esquema extraído de csv(). O separador é ponto e vírgula, o terminador é CRLF, a primeira linha é o cabeçalho e cada linha seguinte representa um ciclo retido. Campos numéricos são decimais. Esta lista descreve o contrato do firmware.

| Nº | Coluna | Definição |
|---:|---|---|
| 1 | ensaio | Identificador local não nulo incrementado ao iniciar, sem persistência após reinício. |
| 2 | evento | ID de publicação da aquisição desde a partida, inclusive fora dos ensaios. Não é contador exclusivo de transições. |
| 3 | esp_ms | Instante local da consulta das entradas em milissegundos. |
| 4 | ldr_adc | Média inteira de 16 conversões do GPIO34, 0–4095. Vazio se inválida. |
| 5 | gas_adc | Média inteira de 16 conversões do GPIO32, 0–4095. Vazio se inválida. |
| 6 | botao_pressionado | 1 quando o obstáculo está ativo após debounce, 0 solto. |
| 7 | evento_obstaculo | DETECCAO ao passar de 0 para 1 ou LIBERACAO no sentido inverso, conforme bit 8 dos estados. Vazio sem transição ou sem estado anterior. |
| 8 | validos | Soma de 1 para LDR válido, 2 para gás válido, 4 e 8 para os dois contatos inicializados. O firmware parte de 12 após estabilização e soma os canais ADC válidos. 15 indica todos presentes no ciclo, sem teste de continuidade elétrica. |
| 9 | tarefa | Gas para proteção de gás ou falha do respectivo ADC. Antiesmagamento se o obstáculo ou o nível LOW impedir o fechamento. Iluminacao se apenas o bit de luz mudou sem pedido, chuva ou proteção. Janela nos demais casos. Uma só causa é rotulada por ciclo. |
| 10 | prioridade | Prioridade da tarefa rotulada, 4 para Gas, 3 para Antiesmagamento ou 2 para Iluminacao e Janela. A atuação é sempre executada por Janela. |
| 11 | antes | Máscara do ciclo anterior. O valor interno inicial 255 é impresso como campo vazio. |
| 12 | depois | Máscara nova. Somar 1 aberta, 2 luz ligada, 4 alarme de gás, 8 obstáculo, 16 chuva, 32 erro do gás e 64 erro do LDR. Bit 1 ausente indica alvo fechado. |
| 13 | pedido | nenhum, abrir ou fechar. O pedido é consumido em uma publicação. |
| 14 | resultado | automatico quando não havia pedido, autorizado quando o pedido coincide com o alvo, bloqueado quando diverge. Não depende da resposta do servo. |
| 15 | protecao | Motivo dominante entre nenhum, gas, ADC_gas_invalido, obstaculo, botao_em_transicao e chuva. Os motivos obstaculo e botao_em_transicao indicam veto efetivo ao fechamento. Chuva ou gás podem acompanhar um pedido autorizado. |
| 16 | posicao_comandada | aberta ou fechada, derivada do bit de abertura. |
| 17 | pwm_aplicado | 1 quando o pulso aplicado pelo software coincide com o alvo. Falha de configuração ou escrita zera o pulso aplicado e resulta em 0. Não há medição da posição física. |
| 18 | inicio_decisao_us | Tempo desde o início instrumentado do evento até a saída do árbitro, em µs. |
| 19 | decisao_saida_us | Tempo da decisão até a conclusão da tentativa de atuação, em µs. Diferença entre as colunas 20 e 18. |
| 20 | inicio_saida_us | Tempo total do trecho instrumentado, em µs. É o campo us no monitor. |
| 21 | prazo_us | Referência fixa de 20.000 µs por ciclo instrumentado. |
| 22 | violou | 1 se a coluna 20 excedeu a 21. Igualdade gera 0. |
| 23 | descartados | Total de falhas de envio imediato a QLOG contabilizadas no ensaio ativo. Valor final repetido nas linhas, sem somar. |
| 24 | sobrescritos | Máximo entre zero e total gravado menos 1.200. Total final repetido. |
| 25 | ldr_min | Menor conversão do bloco do LDR, vazio se inválida. |
| 26 | ldr_max | Maior conversão do bloco do LDR, vazio se inválida. |
| 27 | gas_min | Menor conversão do bloco de gás, vazio se inválida. |
| 28 | gas_max | Maior conversão do bloco de gás, vazio se inválida. |
| 29 | chuva_ativa | 1 se o bit 16 está ativo, 0 se o botão está solto. |
| 30 | evento_chuva | INICIO quando o bit 16 é ativado, FIM quando desativado. Vazio sem transição ou sem estado anterior. |
