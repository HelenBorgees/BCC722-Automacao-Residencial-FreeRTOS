# Ensaio de 13 de dezembro de 2026

O grupo iniciou o histórico pela IHM, aplicou estímulos físicos e pedidos manuais, encerrou a coleta e exportou o [CSV](../experimentos/dados_brutos/janela_esp32.csv). O arquivo tem 30 colunas e SHA-256 `41de3e2fcab262340d9ed9a08112dd3f6d0cf416f36de3a3ee1cff46dcd3c3f8`. O [ensaio anterior](../experimentos/dados_brutos/anterior/janela_esp32_2026-12-12.csv) foi arquivado separadamente. A [evolução da montagem](evolucao.md) descreve as mudanças no servo.

O ensaio 1 gravou 1.312 ciclos. O buffer sobrescreveu os 112 primeiros e a fila não registrou descarte. Restaram 1.200 eventos consecutivos de 513 a 1712, entre 51.129 e 170.129 ms da placa. Os tempos relativos usam o primeiro registro preservado como origem. Os resultados abaixo abrangem apenas os 119,000 s preservados.

## Observações

- Aberturas autorizadas nos eventos 539, 609 e 1023. Fechamentos autorizados em 552, 726 e 853. No último já havia chuva e alvo fechado.
- O obstáculo impediu fechar em 671, 695 e 1349. A chuva impediu abrir em 933.
- Em 1337, a releitura em LOW impediu fechar sob chuva. Em 1338, o obstáculo foi confirmado. Em 1355, a janela recebeu comando de fechamento após a liberação. A chuva terminou em 1356.
- O gás provocou abertura e alarme em 1519. O alvo voltou a fechado em 1546. O LDR cruzou o limiar 12 vezes, seis em cada sentido.

## Processamento

Execute `python experimentos/analisar.py` na raiz. O script verifica o hash, a soma das parcelas e o indicador de prazo. A duração é `inicio_saida_us` dividida por 1000 para obter ms. O mínimo foi 1,346 ms, a mediana 1,352 ms, a média 1,460 ms e o máximo 30,197 ms.

| Evento | Tempo relativo (s) | Até decisão (ms) | Decisão até saída (ms) | Total (ms) | Contexto |
|---|---:|---:|---:|---:|---|
| 826 | 30,910 | 1,335 | 18,816 | 20,151 | Início de chuva |
| 853 | 33,525 | 1,405 | 23,750 | 25,155 | Fechar durante chuva |
| 1338 | 81,680 | 1,336 | 28,861 | 30,197 | Obstáculo confirmado com chuva |

Três eventos excederam 20 ms (0,25%). A segunda parcela concentrou os atrasos. O CSV não identifica a causa nem separa o custo da impressão serial e da atuação. Todos os ciclos retidos mostram entradas válidas e pulso correspondente ao alvo lógico. O tempo de deslocamento físico não foi medido.
