# Ligações da bancada

As conexões abaixo combinam a configuração do código com a montagem informada. Valores de resistores, polaridade efetiva do LDR, alimentação e curso não foram medidos nesta documentação.

| GPIO | Componente | Ligação e interpretação |
|---:|---|---|
| 34 | LDR, ADC1 canal 6 | Ponto médio do divisor com 10 kΩ. A lógica assume leitura menor no escuro, compatível com LDR ao 3,3 V e resistor ao GND. Confirmar a orientação real. |
| 32 | Potenciômetro de gás, ADC1 canal 4 | Cursor no GPIO, extremos em 3,3 V e GND. A entrada representa concentração relativa de forma manual, sem calibração química. |
| 26 | Botão de obstáculo | Contato normalmente aberto ao GND, pull-up externo de 10 kΩ para 3,3 V e INPUT_PULLUP interno. LOW significa obstáculo. |
| 27 | Botão de chuva | Mesma ligação e polaridade, com resistor próprio de 10 kΩ. LOW indica chuva. O evento 2293 do ensaio registra o início da chuva. |
| 18 | LED amarelo | GPIO → resistor de 330 Ω → ânodo. Cátodo ao GND. HIGH indica iluminação solicitada. |
| 21 | LED azul | Mesma ligação, resistor individual. HIGH representa janela comandada aberta. |
| 23 | LED vermelho | Mesma ligação, resistor individual. HIGH representa gás acima do limiar. |
| 25 | SG90 | PWM de 50 Hz com 1000 µs para fechar e 2000 µs para abrir, alimentação externa de 5 V informada, GND da fonte comum ao da placa. O software não lê ângulo, torque ou fim de curso. |

GPIO16 e 17 deixaram de transportar comandos. GPIO19 e 35 não são usados pela aplicação. A comunicação USB a 115200 serve ao monitor. O protótipo usa botões para representar eventos físicos. Um contato aberto ou desconectado pode parecer passagem livre ou ausência de chuva.

[Diagrama de blocos](diagramas/arquitetura.svg) · [Fotos](fotos/)
