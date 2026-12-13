# Automação residencial com ESP32 e FreeRTOS

**Universidade Federal de Ouro Preto · BCC722 — Programação de Sistemas de Tempo Real · Grupo 3**

O protótipo controla a abertura de uma janela e a iluminação de uma maquete. Um LDR mede a luminosidade, um potenciômetro representa o nível de gás e dois botões simulam chuva e obstáculo. A ESP32 toma as decisões localmente e oferece uma interface web para comandar o servo e registrar ensaios.

| [Montagem](hardware/pinagem.md) | [Firmware](firmware/JanelaESP32/JanelaESP32.ino) | [Controle e tarefas](documentacao/controle.md) | [Dados brutos](experimentos/dados_brutos/janela_esp32.csv) | [Análise](experimentos/analisar.py) |
|---|---|---|---|---|

<table>
<tr>
<td width="45%" rowspan="2"><img src="hardware/fotos/montagem.jpg" alt="Protoboard com o SG90 à esquerda, LEDs e entradas analógicas"><br>Montagem com servo e iluminação acionada</td>
<td><img src="hardware/fotos/potenciometro.jpg" alt="Potenciômetro do protótipo"><br>Potenciômetro que representa o gás</td>
</tr>
<tr><td><img src="hardware/fotos/ldr.jpg" alt="LDR conectado na protoboard"><br>LDR do circuito de iluminação</td></tr>
</table>

**Professor** — Racyus Delano Garcia Pacífico

**Integrantes**

- Arthur Greco de Oliveira
- Helen Borges de Lima Souza
- Ivan Pinto de Araujo
- Pedro Augusto de Cassia Muniz Patrono
- Warlisson Junior de Senna

## Arquitetura

![Entradas, tarefas da ESP32, interface e saídas](hardware/diagramas/arquitetura.svg)

O firmware usa seis tarefas no núcleo 1. A aquisição envia uma cópia de cada ciclo pelas filas de controle. Somente a tarefa Janela arbitra e aciona as saídas. O servidor atende o navegador no loop do Arduino. O controle continua funcionando com o celular desconectado.

| Tarefa | Prioridade | Ativação | Pilha | Função |
|---|---:|---|---:|---|
| Sensores | 5 | Consulta a cada 5 ms | 4.096 B | Estabiliza contatos por 20 ms e publica a cada 100 ms ou por mudança ou pedido |
| Gas | 4 | QGAS | 3.072 B | Verifica o limiar e a validade do ADC |
| Antiesmaga | 3 | QANTI | 3.072 B | Identifica o obstáculo |
| Luz | 2 | QLUZ | 3.072 B | Decide a iluminação |
| Janela | 2 | QJANELA | 4.096 B | Resolve conflitos e escreve GPIO e PWM |
| Registro | 1 | QLOG durante ensaio | 3.072 B | Armazena eventos em RAM |

As cinco últimas tarefas aguardam mensagens. O orçamento de **20 ms** se aplica ao ciclo instrumentado. O código não define prazos individuais para as tarefas.

## Montagem e regras

| GPIO | Componente | Ligação |
|---:|---|---|
| 34 | LDR | Ponto médio do divisor de 10 kΩ |
| 32 | Potenciômetro | Cursor entre 3,3 V e GND |
| 26 | Botão de obstáculo | Contato ao GND e pull-up de 10 kΩ a 3,3 V |
| 27 | Botão de chuva | Mesmo circuito, com resistor próprio |
| 18, 21, 23 | LEDs amarelo, azul e vermelho | Um resistor de 330 Ω por LED, cátodos ao GND |
| 19 | Servo SG90 | Sinal PWM, fonte externa de 5 V e GND comum |

Cada canal analógico usa a média de 16 conversões de 12 bits. O circuito assume que o valor do LDR diminui no escuro. Confira as [ligações completas](hardware/pinagem.md) antes de energizar.

1. **Gás e obstáculo** solicitam abertura e impedem o fechamento. Gás acima de 2048 acende o vermelho. Falha do ADC de gás também força abertura. O botão de obstáculo é ativo em LOW.
2. **Chuva** fecha a janela se as proteções permitirem. Manter o botão pressionado representa chuva contínua. Se surgir obstáculo, a janela abre e só volta a fechar se ainda chover quando o obstáculo desaparecer.
3. **Comandos manuais** são atendidos quando compatíveis com as regras anteriores. Um pedido bloqueado não é repetido. Sem evento novo, conserva-se o último alvo. A posição inicial sem proteção é fechada.
4. **Iluminação** é independente. O amarelo acende abaixo de 1800 no LDR. O azul representa o comando de abertura.

## Compilar, gravar e executar

1. Baixe o ZIP em **Code → Download ZIP** ou clone este repositório. Mantenha o mecanismo livre durante a inicialização. O SG90 pode se mover no primeiro ciclo.
2. Na Arduino IDE 2, instale **esp32 by Espressif Systems 3.3.12** pelo gerenciador de placas e selecione **ESP32 Dev Module**. A montagem usa ESP32 clássico, flash de 4 MB, DIO a 80 MHz e partição padrão. O pacote fornece WiFi, WebServer, ADC oneshot, LEDC e o FreeRTOS. Não é preciso instalar uma biblioteca de servo.
3. Em `firmware/JanelaESP32/`, copie [credenciais.exemplo.h](firmware/JanelaESP32/credenciais.exemplo.h) para `credenciais.h`. Preencha as quatro strings entre aspas. Escolha um nome para a rede em `REDE_NOME`, senha de 8 a 63 caracteres ASCII em `REDE_SENHA` e dados exclusivos de acesso em `IHM_USUARIO` e `IHM_SENHA`. O Git ignora o arquivo local. Não envie esse arquivo ou o binário compilado para o repositório.
4. Abra `firmware/JanelaESP32/JanelaESP32.ino`, conecte a placa por USB e selecione a porta correspondente. Clique em **Verificar** e depois em **Carregar**. O monitor serial a 115200 bit/s mostra os valores da aquisição e a tentativa de atuação.
5. Conecte o celular à rede configurada e mantenha a conexão mesmo sem acesso à internet. Acesse **http://192.168.4.1** e informe o usuário e a senha definidos no cabeçalho local. Use apenas uma rede de bancada confiável. O HTTP Basic não oferece criptografia de transporte.
6. Em **Diagnóstico**, verifique os dois canais ADC e os botões. Em **Controle**, experimente abrir, pressionar o botão de obstáculo e solicitar fechamento. Confira o bloqueio e, após soltar o botão, tente fechar novamente.

A cópia pública isola as credenciais e atualiza o título da página. O controle da bancada permanece igual. A página está incorporada na constante `PAGINA`. [HTML](ihm/IHM.html), [CSS](ihm/estilo.css) e [JavaScript](ihm/interface.js) são cópias para consulta. Alterar esses arquivos isolados não atualiza o sketch.

## Ensaio e resultados

Na aba **Histórico**, selecione **Iniciar**, aplique os estímulos desejados, use **Encerrar** e depois **Baixar CSV**. O ensaio seguinte apaga a captura anterior. A RAM preserva os últimos 1.200 ciclos até reiniciar. Exporte o arquivo antes de desligar.

O [CSV original](experimentos/dados_brutos/janela_esp32.csv) cobre **1.123 ciclos consecutivos** do evento 1465 ao 2587. O intervalo entre os registros extremos foi de 111,970 s. A medição começa antes das conversões ADC e termina após a tentativa de escrita do PWM, incluindo filas e decisões.

| Grandeza | Resultado neste ensaio |
|---|---:|
| Tempo mínimo / mediana / máximo | 1.345 / 1.354 / 1.758 µs |
| Tempo médio | 1.382,23 µs |
| Ciclos acima de 20.000 µs | 0 de 1.123 |
| Registros descartados / sobrescritos | 0 / 0 |
| Pedidos manuais autorizados / bloqueados | 3 / 1 |

![Tempo por ciclo e estados de controle extraídos do CSV](experimentos/graficos/ensaio.svg)

O evento **1999** registra um pedido de fechamento bloqueado por obstáculo. O evento **2293** registra fechamento por chuva. No evento **2487**, a média do potenciômetro chegou a 2076 e o controlador comandou abertura e alarme. Consulte o [dicionário das 30 colunas](documentacao/csv.md) e as [notas do ensaio](documentacao/ensaio.md).

Para verificar o arquivo e reproduzir o gráfico, execute na raiz com Python 3.9 ou posterior, sem instalar pacotes adicionais.

```sh
python experimentos/analisar.py
```

## Limites e próximos ensaios

O botão de obstáculo e o potenciômetro são estímulos de bancada. Não há medição de concentração química ou posição do eixo. A confirmação do PWM indica que a API aceitou o comando. O tempo do deslocamento do servo, a latência do navegador e a espera anterior à aquisição ficam fora da medição. Um único ensaio sem violações observadas não garante todos os prazos possíveis.

Os próximos ensaios devem registrar chuva simultânea com gás ou obstáculo, comparar cargas de rede e medir o movimento do eixo com referência externa. O [histórico de evolução](documentacao/evolucao.md) explica a migração para a ESP32 e separa os testes anteriores.

## Artigo e vídeo

[Espaço do artigo e da demonstração](artigo/README.md). Os links públicos definitivos ainda não estão disponíveis.
