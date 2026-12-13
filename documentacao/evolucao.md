# Evolução da arquitetura

A proposta do Grupo 3 previa automação residencial com controle central no Intel Galileo Gen 2, interface na ESP32 e expansão de entradas. Os primeiros protótipos exploraram o FreeRTOS 9 no Galileo, a inicialização por cartão e diferentes divisões de aquisição e atuação entre as placas.

## O que motivou a mudança

A equipe observou leituras saturadas em uma das entradas analógicas usadas anteriormente. Também houve períodos sem resposta na UART e sem retorno válido do sensor ultrassônico. Os registros dessas etapas não isolam uma causa elétrica ou de software. Por isso, essas tentativas permanecem como contexto histórico.

O sensor ultrassônico deu lugar a um botão de bancada para representar obstáculo. O potenciômetro passou ao GPIO32. A equipe concentrou controle, aquisição, atuação e servidor na ESP32 para que a decisão não dependesse de uma troca de mensagens entre placas. Com essa migração, a observação pela IHM e a decisão passaram a compartilhar o mesmo estado local. O botão de chuva foi acrescentado depois.

## Escopo publicado

A versão publicada usa seis tarefas no FreeRTOS integrado ao Arduino-ESP32 3.3.12, com ESP-IDF 5.5.5 e base de kernel V10.5.1. Não requer Eclipse nem cartão. Os resultados do repositório referem-se exclusivamente ao CSV da ESP32 com os dois botões. Tempos históricos de recepção e emissão em UART mediam outro intervalo, portanto não sustentam uma afirmação de ganho de velocidade.

A cópia pública contém duas mudanças de apresentação e configuração. O título da página identifica o tema de automação residencial e as credenciais saíram do código para um cabeçalho local. O arquivo de bancada foi preservado separadamente.

## Correção do servo (dez/2026)

O grupo observou que o servo não se movimentava. Transferiu o sinal do GPIO19 para o GPIO25, trocou 600/2400 µs por 1000/2000 µs, habilitou novas tentativas de configuração e reescrita do duty a cada evento. O obstáculo passou a impedir apenas o fechamento. O fim do alarme de gás passou a restaurar o alvo salvo.

O grupo relatou movimento após o conjunto de ajustes e realizou [novo ensaio](ensaio.md). Não foi isolada a contribuição de cada mudança. Os registros do controlador não medem deslocamento.
