# Ensaio da ESP32 com chuva e obstáculo

[Dados brutos](../experimentos/dados_brutos/janela_esp32.csv) · [Código de análise](../experimentos/analisar.py) · [Dicionário](csv.md)

O arquivo exportado pelo navegador recebeu o nome padronizado `janela_esp32.csv` no repositório. Todos os bytes, inclusive o cabeçalho e os finais de linha, foram preservados.

SHA-256 do CSV

```
eab4fa9f8e2ad92fac719dbe87727fcbd473df62c1163f7bc877310e9c28c45e
```

## Método

Ensaio 1, 1.123 registros entre 146.444 e 258.414 ms desde a partida. Cada linha registra uma publicação. A aquisição também publica ao receber pedidos ou aceitar mudanças nos botões. Por isso o intervalo entre linhas não mede diretamente o jitter do despertar periódico da tarefa.

O tempo total corresponde a `inicio_decisao_us + decisao_saida_us`. A contagem inicia antes das conversões ADC e termina após a tentativa de escrever o PWM. Inclui a espera nas filas de controle. Exclui a espera pelo próximo ciclo, o debounce anterior, a comunicação HTTP e a movimentação mecânica. O script verifica a soma das parcelas e o indicador de violação para cada ciclo. No gráfico, o primeiro instante é a origem e cada estado é mantido até o próximo registro.

| Observação | Evidência no CSV |
|---|---|
| Iluminação | O evento 1625 desligou a luz e o 1644 a religou. |
| Obstáculo | Detecção em 1901, fechamento bloqueado em 1999 e liberação em 2019. |
| Comandos | Aberturas autorizadas em 1749 e 2211. Fechamento autorizado em 2185. |
| Chuva | O comando mudou de aberta para fechada em 2293. A chuva terminou em 2361. |
| Gás | O evento 2487 apresenta ADC 2076, alarme ativo e abertura comandada. |

O motivo dominante foi obstáculo em 118 ciclos, gás em 101, chuva em 68 e nenhum em 836. Esses valores contam ciclos, não episódios. O CSV não contém sobreposição entre gás acima do limiar, chuva e obstáculo. A precedência simultânea está descrita no firmware e requer ensaio específico. Os 1.123 registros têm máscara de validade 15 e PWM aceito. Não há realimentação da posição.

A média até a decisão foi 1.360,39 µs e a parcela média seguinte foi 21,83 µs. O maior tempo total observado, 1.758 µs, foi inferior ao orçamento de 20.000 µs. Esse máximo amostral não é um limite de pior caso. Os contadores finais de descarte e sobrescrita são lidos uma vez.

Para analisar outro ensaio do mesmo formato, use `python experimentos/analisar.py outro.csv --saida experimentos/graficos_locais`. O script usa apenas a biblioteca padrão.
