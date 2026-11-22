# Gigantes de MDF · Arduino Uno R3

Firmware em C11 para o ATmega328P de 16 MHz. O arquivo `src/main.c`
tem o próprio `main()` e acessa diretamente os registradores do AVR.
Usa os cabeçalhos da avr-libc, sem o núcleo Arduino. Confirme com o
professor como a regra de bibliotecas do edital se aplica aos cabeçalhos
do compilador.

Esta versão usa um LED comum na frente, comandado pelo pino D13. Com o Arduino desligado, ligue D13 a um resistor de 330 Ω, o resistor ao ânodo do LED (perna longa) e o cátodo (perna curta) ao GND. O LED integrado acompanha o LED externo. Esta montagem usa iluminação de demonstração. Confirme com o professor se ela é aceita para a entrega.

## Emissor laser previsto no edital

O edital prevê um emissor laser com acionamento temporizado, com 1 segundo ligado e 1 segundo desligado. No aplicativo, o comando correspondente é **Atirar**. O ZIP implementa a temporização na saída frontal de demonstração.

## Compile e grave o Uno R3 pela USB

Em Debian ou Ubuntu, instale as ferramentas e abra um terminal na pasta
que contém o Makefile.

```sh
sudo apt install make gcc-avr avr-libc binutils-avr avrdude
make
```

O Makefile gera `build/gigantes_mdf.elf` e `build/gigantes_mdf.hex`.
O ZIP também inclui uma cópia já compilada em `gigantes_mdf.hex`.
Use o arquivo em `build/` para gravar alterações feitas no código.

Conecte o Uno por USB de dados. Feche o Monitor Serial antes de gravar.
Execute o comando a seguir, trocando `/dev/ttyACM0` pela porta do Uno.

```sh
make upload PORT=/dev/ttyACM0
```

No Windows, com o AVRDUDE no PATH, você pode gravar o HEX já compilado
pelo PowerShell. Abra a pasta extraída e troque `COM3` pela porta exibida
para o Uno no Gerenciador de Dispositivos.

```powershell
avrdude -p m328p -c arduino -P COM3 -b 115200 -D -U flash:w:gigantes_mdf.hex:i
```

A gravação usa o bootloader padrão do Uno R3. Depois dela, abra um
terminal serial em **9600 baud, 8N1**. O Monitor Serial do Arduino IDE
também pode ser usado apenas como terminal. Envie uma letra maiúscula
por vez.

## Comandos de bancada

| Comando | Ação |
| --- | --- |
| `T` | Alterna o LED frontal. Um toque inicia a sequência de 1 s aceso e 1 s apagado, em repetição. Outro toque desliga. |
| `P` | Mostra a última leitura válida do LDR em A0, de 0 a 1023. Durante o bloqueio mantém o último valor. |
| `F` / `B` | Avança / recua. |
| `L` / `R` | Gira à esquerda / direita. |
| `S` | Para o movimento atual, inclusive um giro em andamento. |

O robô inicia parado e os comandos manuais expiram após 700 ms. O teste de
movimento pode começar com as rodas suspensas. A USB do Uno continua disponível para diagnóstico e comandos. O aplicativo
pode enviar os comandos de movimento e parada pelo Bluetooth.

## Controle pelo celular

O conector `HC-5` no KiCad tem GND no pino 1, 5 V no pino 2,
sinal do Uno para o módulo no pino 3 (D11 pelo divisor R1/R2) e
sinal do módulo para o Uno no pino 4 (D10). Confira a ordem dos sinais
e a tensão de alimentação do seu módulo antes de encaixá-lo.
O firmware recebe em D10 por UART em software usando interrupção de
mudança de pino e Timer2. D11 fica em nível de repouso e o firmware
só recebe comandos pelo Bluetooth. A leitura `P` está disponível pela USB.

1. Use um aplicativo compatível com o perfil do seu módulo. Para um
   módulo HC-05 em modo de dados, use um aplicativo de terminal ou
   controle Bluetooth Classic com suporte a SPP.
2. Configure o módulo para UART em **9600 baud, 8N1** no modo de dados.
   Essa configuração é entre o módulo e o Uno. No celular, pareie e
   conecte ao módulo pelo aplicativo.
3. Configure os botões para enviar caracteres de texto maiúsculos.
   Use `F` para frente, `B` para ré, `L` para esquerda, `R` para
   direita e `S` para parar.
4. Configure o aplicativo para repetir a letra enquanto o botão
   estiver pressionado (por exemplo, a cada 200 ms) e enviar `S`
   ao soltar. Sem renovação, o Uno para o movimento manual após 700 ms.
   Aplicativos que enviam uma única letra ainda permitem testar movimentos
   curtos. Configure a repetição para movimento contínuo.

O botão **Atirar** aciona a saída frontal. Configure o botão para enviar `T` uma vez por toque. Desative a repetição nesse botão e deixe a ação ao soltar vazia.

## Análise do esquema KiCad

| Função | Pinos do Uno | Evidência no esquema |
| --- | --- | --- |
| Motor 1 | D5 PWM, D4 e D3 direção | L293D, EN1,2 e entradas 1A/2A |
| Motor 2 | D6 PWM, D7 e D8 direção | L293D, EN3,4 e entradas 3A/4A |
| Vidas | A1, A2, A3 | Saídas ativas em nível alto, com R4–R6 de 330 Ω no retorno ao GND |
| Botão de vidas | D2 / INT0 | R3 de 10 kΩ para GND. O botão aplica 5 V ao pressionar |
| LDR | A0 / ADC0 | LDR entre 5 V e A0. R7 de 10 kΩ para GND e C8 de 100 nF em A0. Mais luz eleva a leitura |
| Luz frontal | D13 | LED comum com resistor de 330 Ω em série |
| USB serial | D0 e D1 | Sem ligação a periféricos da PCB |
| Bluetooth | D10 (recepção), D11 (repouso) | Conector HC-5, pinos 4 e 3 |

O L293D tem alimentação lógica de 5 V do Uno e alimentação dos motores na
mesma rede VIN que entra no Uno. Confira a tensão e a corrente dos motores
com os componentes que o grupo montou. O esquema tem os enables dos motores
em nível baixo por resistores de 10 kΩ durante o reset.

A checagem do KiCad indicou zero pads sem conexão e zero divergências entre
PCB e esquemático. Também listou três pontas de trilha pendentes, sete
sobreposições de serigrafia e 37 avisos de bibliotecas de footprints
indisponíveis neste ambiente. Essas verificações são do projeto digital.
A montagem física e as dimensões mecânicas exigem conferência no protótipo.

## Teste e calibração

Calibre com o LED frontal desligado. No Monitor Serial pelo USB, envie P para medir a maior leitura com luz ambiente e a menor leitura estável com uma lanterna LED. Em src/config.h, coloque CFG_LIMIAR_LUZ entre essas leituras e CFG_LIMIAR_ESCURO entre a maior leitura ambiente e o limiar alto. Recompile e grave o HEX novo se mudar os limiares. Durante o bloqueio de 5 s, P mantém a última leitura.

1. Ao iniciar, verifique os três LEDs de vidas. Pressione o botão em D2 para
   restaurá-los e parar os motores.
2. Envie `T` para verificar o LED frontal. O Timer1 gera interrupções a
   cada 1 ms e troca o nível do LED a cada 1.000 interrupções.
3. Use `P` sob a luz ambiente e depois ilumine o LDR com uma lanterna LED. O evento é disparado pela leitura física de A0. A lanterna serve como fonte de luz para o teste.
   Em `src/config.h`, ajuste `CFG_LIMIAR_LUZ` para ficar entre as duas leituras e
   `CFG_LIMIAR_ESCURO` abaixo dele, com margem em relação à luz ambiente. O
   sensor rearma depois de voltar abaixo do limiar baixo e precisa de três
   leituras altas consecutivas para contar um evento.
4. Verifique se `F` move as duas rodas para frente. Se alguma girar ao
   contrário, ajuste `CFG_INVERTER_MOTOR1` ou `CFG_INVERTER_MOTOR2` em `src/config.h`.
   Os enables D5 e D6 usam PWM de hardware do Timer0, a cerca de 977 Hz.
5. Ilumine o LDR brevemente e verifique se um LED de vida apaga e os motores
   param. O software suspende as leituras do ADC por 5 s. Em seguida,
   comanda o giro. Se ainda houver vidas, volta a ler o sensor a partir do
   início do giro. Após o giro do terceiro acerto, fica parado até a
   restauração pelo botão.
6. Para aproximar o giro de 180°, marque a orientação inicial no piso,
   provoque um evento iluminando o LDR com a lanterna e ajuste `CFG_GIRO_MS` após observar o ângulo.
   O projeto não mostra encoders. O giro é estimado pelo tempo e varia com
   bateria, piso e aderência das rodas.

O edital pede parada de 5 s e giro em cada acerto. A sequência adotada
é parar por 5 s e girar em cada acerto, inclusive no terceiro. Durante
a espera e o giro finais, o firmware bloqueia novos acertos e comandos
de movimento. O comando de parada `S` também interrompe o giro final.

## Doxygen e entrega

Execute `doxygen Doxyfile` na pasta deste README para gerar a documentação.
Abra `docs/html/index.html` no navegador. Para a entrega exigida no edital,
versionem `README.md`, `Doxyfile`, `Makefile` e `src/` no repositório GitHub do
grupo. Os arquivos desta entrega incluem o código e os comentários para
Doxygen. A publicação no GitHub fica com o grupo.

## Verificação desta versão

O código C compilou com avr-gcc 14.2 para o ATmega328P. O binário
usou 1.976 bytes de flash e 47 bytes de SRAM para dados estáticos.
O ZIP inclui a documentação HTML gerada pelo Doxygen. A gravação e
os testes físicos ainda precisam ser feitos no Uno, incluindo a recepção Bluetooth com o módulo e o aplicativo do grupo.
