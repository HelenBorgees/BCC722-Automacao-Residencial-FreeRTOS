# FreeRTOS e fluxo de execução

### Tarefas declaradas no sketch

A tabela usa os nomes passados a xTaskCreatePinnedToCore em setup. Pilha em **bytes** conforme a API do ESP-IDF. É a reserva solicitada, sem medida da ocupação. Todas as seis tarefas foram fixadas no núcleo 1.

| Tarefa e função | Trabalho | Prioridade | Ativação nominal | Prazo individual | Pilha | Núcleo |
|---|---|---:|---|---|---:|---:|
| Sensores · aquisicao | Botões, pedido e dois canais ADC | 5 | vTaskDelayUntil a cada 5 ms. Publica ao estabilizar as entradas, por mudança, por pedido ou ao atingir 100 ms desde a publicação anterior | Não definido | 4.096 | 1 |
| Gas · gas | Classifica alarme e falha do ADC | 4 | Um item de QGAS | Não definido | 3.072 | 1 |
| Antiesmaga · antiesmagamento | Adiciona a condição de obstáculo | 3 | Um item de QANTI | Não definido | 3.072 | 1 |
| Luz · iluminacao | Calcula luz e falha do LDR | 2 | Um item de QLUZ | Não definido | 3.072 | 1 |
| Janela · janela | Decide, atualiza LEDs e servo e publica o resultado | 2 | Um item de QJANELA | Não definido | 4.096 | 1 |
| Registro · registro | Guarda eventos de ensaio na RAM | 1 | Um item de QLOG quando o ensaio está ativo | Não definido | 3.072 | 1 |

A soma das reservas solicitadas é 20.480 bytes, sem estruturas de controle, filas e tarefas internas. A tarefa loopTask do Arduino executa setup e loop, no núcleo 1, prioridade 1 e pilha padrão de 8.192 bytes. Ela atende HTTP, imprime diagnóstico aproximadamente a cada 500 ms e chama delay(2). Isso não estabelece período fixo de 2 ms. O sistema também mantém tarefas de rede, idle e outros serviços. Não houve coleta de uma lista de tarefas em execução.

### Escalonamento e sincronização

A política é preemptiva por prioridade fixa. Entre as tarefas prontas que podem executar no núcleo, uma de maior prioridade pode interromper outra de menor prioridade. O compartilhamento de tempo está ativo entre tarefas aptas de mesma prioridade. A ordem de processamento de um ciclo é imposta pelas filas. As tarefas não consultam simultaneamente o mesmo sensor. Uma tarefa de prioridade alta pode ficar bloqueada esperando espaço ou dados. A prioridade numérica de Gás não substitui a precedência explícita do árbitro.

| Fila | Produtor → consumidor | Capacidade | Comportamento |
|---|---|---:|---|
| QGAS | Sensores → Gas | 2 | Envio com portMAX_DELAY |
| QANTI | Gas → Antiesmaga | 2 | Envio com portMAX_DELAY |
| QLUZ | Antiesmaga → Luz | 2 | Envio com portMAX_DELAY |
| QJANELA | Luz → Janela | 2 | Envio com portMAX_DELAY |
| QLOG | Janela → Registro | 12 | Envio sem espera. Uma falha soma descarte se o mesmo ensaio continuar ativo. |

Todas copiam uma estrutura Evento por item. Os consumidores usam xQueueReceive com portMAX_DELAY. A fila de registro não segura a atuação quando cheia. Já as quatro filas de controle podem propagar atrasos até a aquisição. O intervalo de 100 ms é nominal.

A estrutura global dados contém a última amostra publicada, pedido pendente, estado do pedido, identificador do ensaio e contadores. O vetor historico contém até 1.200 eventos. O portMUX_TYPE chamado trava protege cópias e atualizações curtas por portENTER_CRITICAL e portEXIT_CRITICAL. É um bloqueio de seção crítica do ESP-IDF. Não há mutex FreeRTOS explícito, semáforo, grupo de eventos, notificação direta ou ISR de aplicação para os botões. A leitura é por consulta periódica. Bibliotecas e kernel podem usar outros mecanismos internamente. Janela é a única escritora das saídas de controle após a inicialização.

### Caminho de um ciclo

1. setup configura Serial, botões, LEDs apagados e filas. Cria consumidores antes do produtor. Falha de criação leva a falha(), com diagnóstico e espera. O ponto de acesso e servidor são iniciados em seguida.
2. Sensores aguarda que os dois contatos tenham estado inicial estável, recolhe o pedido e o identificador do ensaio em seção crítica e decide se há uma publicação. Mudança ou pedido adianta o próximo ciclo. O relógio dos 100 ms recomeça a cada publicação.
3. O evento recebe ID, instante local e estado dos contatos. Após as conversões, passa por Gas, Antiesmaga e Luz. Cada etapa acrescenta os próprios bits à cópia recebida.
4. Janela relê o contato de obstáculo, arbitra, mede a primeira parcela, comanda três LEDs e tenta escrever PWM. Mede a duração total e atualiza o estado compartilhado.
5. Quando o ciclo pertence a um ensaio, Janela tenta enfileirá-lo. Registro confirma a identidade do ensaio antes de gravar. O servidor consulta cópias do estado e não participa das decisões.

## Algoritmos e interface

### Aquisição

- **Contatos.** Cada botão tem candidato, estado estável, instante de mudança e indicador de inicialização próprios. A cada 5 ms o programa lê LOW como ativo. Uma mudança reinicia a contagem do respectivo contato. O candidato deve permanecer por pelo menos 20 ms para ser aceito. Pressionar e soltar produzem estados diferentes. Não há alternância por cliques. Eventos mais curtos podem não ser reconhecidos.
- **ADC.** ADC1 em modo oneshot, 12 bits e ADC_ATTEN_DB_12. São feitas 16 conversões consecutivas do LDR e depois 16 do potenciômetro. A média inteira arredondada é (soma + 8) dividida por 16 com truncamento. Mínimo e máximo pertencem ao mesmo bloco. Erro do driver, inicialização/configuração inválida ou valor fora de 0–4095 invalida o canal. Uma entrada eletricamente saturada em 4095 ainda pode ser válida para a API. Os canais não são amostrados exatamente no mesmo instante.
- **Iluminação.** ESCURO_BAIXO está ativo. Média do LDR inferior a 1800 liga o amarelo. Em 1800 ou mais ele apaga. Falha do LDR deixa a luz desligada e marca indisponibilidade. Não há medição de lux ou regra de presença.
- **Gás.** A média do potenciômetro acima de 2048 liga o vermelho e solicita abertura. Entre 0 e 2048 inclusive não há alarme por nível. A simulação é física pelo potenciômetro. Não há geração numérica aleatória, calibração em ppm ou comprovação de detecção real de gás. Uma falha do ADC de gás força abertura e indica indisponibilidade, sem ligar o bit de alarme por concentração. Ambos os limiares são simples, sem histerese.

### Arbitragem e atuação

A função decidir, aplica a primeira condição dominante. Outros bits de estado permanecem disponíveis mesmo quando não determinam o motivo.

| Precedência | Condição | Posição comandada e interpretação |
|---:|---|---|
| 1 | Alarme de gás ou erro do canal de gás | Aberta. Fechar fica bloqueado, mesmo com chuva. |
| 2 | Obstáculo estável | Aberta. Fechar fica bloqueado. |
| 3 | GPIO26 em LOW na releitura, havendo chuva, pedido de fechar ou primeira decisão sem pedido de abrir | Aberta. A releitura pode antecipar a proteção antes da confirmação pelo debounce. O motivo pode ser botao_em_transicao com o bit de obstáculo ainda apagado. |
| 4 | Chuva sem proteção superior | Fechada. Bloqueia abrir manualmente. Se uma proteção desaparecer enquanto continua chovendo, volta a fechar. |
| 5 | Pedido manual sem conflito | Abre ou fecha conforme solicitado. |
| 6 | Nenhuma condição anterior | Conserva o alvo anterior. No primeiro ciclo, sem proteção, chuva ou pedido, parte fechada. |

O resultado de um pedido é autorizado se coincidir com o alvo decidido. Abrir durante alarme pode ser autorizado e fechar durante chuva também. Um pedido bloqueado não é repetido posteriormente. Liberar o botão de obstáculo ou normalizar o gás, sem chuva, não fecha por si só a janela. A chuva é indicada pelo botão mantido pressionado.

A função janela configura GPIO19 uma vez com ledcAttach a 50 Hz e resolução de 16 bits. Em cada ciclo seleciona 600 µs para fechado ou 2.400 µs para aberto. O valor inteiro de duty é (pulso_us × 65536 + 10000) dividido por 20000, com truncamento. Os resultados são 1966 e 7864. O curso pretendido de 0° a 180° depende de calibração mecânica. O retorno registrado exige sucesso na configuração e na chamada ledcWrite. Não há medida do pulso no pino, corrente, ângulo, força ou fim de curso. O azul segue o comando inclusive se falhar o PWM. O botão de obstáculo representa um cenário de teste, sem garantia de proteção física.

### IHM e ensaios

O ponto de acesso local usa SSID definido em REDE_NOME, IP 192.168.4.1 e máscara 255.255.255.0. WebServer escuta na porta 80. As rotas usam autenticação HTTP Basic e Cache-Control no-store. Não há TLS, token de sessão, lista de endereços permitidos ou assinatura de comandos no sketch final. As credenciais são definidas localmente em credenciais.h, fora do Git. Uma falha de criação do AP é comunicada ao terminal e não constitui condição de parada do controle.

| Rota | Comportamento |
|---|---|
| GET / | Serve a página com abas Controle, Diagnóstico e Histórico. |
| GET /dados | Devolve JSON com o último ciclo, níveis das entradas, valores ADC, extremos, pedido, PWM, contadores e até oito registros recentes. |
| POST /acao?a=abrir ou fechar | Verifica atualidade e reserva um pedido em dados. Um pedido em andamento impede outro. O retorno HTTP 200 confirma recebimento pelo servidor. O resultado aparece depois. |
| POST /acao?a=inicio ou fim | Iniciar exige ciclo atual e ensaio parado. Zera contadores e altera o identificador. Fim invalida o identificador ativo e permite a exportação. |
| GET /csv | Com o ensaio parado, transmite janela_esp32.csv com ponto e vírgula. Durante o ensaio responde 409. |

O JavaScript usa fetch, cancela uma consulta pendente após 900 ms e agenda nova atualização 300 ms depois da conclusão da anterior. O intervalo visual é variável. A API considera atual uma amostra publicada com idade menor que 400 ms. O estado online representa frescor do controle na própria placa. Um pedido retirado pela aquisição com mais de 300 ms é descartado e marcado sem confirmação. O tempo é verificado ao retirar o pedido. O firmware não impõe esse limite à execução inteira. O valor acaoManual representa 0 sem pedido, 1 aguardando, 2 bloqueado, 3 autorizado com PWM aceito, 4 autorizado com falha de PWM e 5 sem confirmação.

A cada ciclo do ensaio o registro circular guarda uma imagem do evento, não apenas mudanças. A capacidade de 1.200 entradas equivale a cerca de 120 s a dez ciclos por segundo, menos quando há publicações adicionais. A exportação preserva a ordem cronológica dos registros retidos. A RAM perde o histórico ao desligar ou reiniciar. Um evento ainda em trânsito quando se encerra o ensaio pode não ser gravado por divergência de identificador, sem incrementar o contador de fila cheia. O primeiro estado anterior de um ensaio pode pertencer a um ciclo anterior ao início desse ensaio.

