# Gigantes de MDF · Arduino Uno R3

Firmware do robô do trabalho **Programação de Hardware 2026 – Gigantes de MDF**.
O robô é um carrinho de laser tag controlado pelo celular (app **RoboRemo**
pelo Bluetooth HC-05). Ele atira com um laser vermelho e tem um receptor
de luz (LDR) que conta os acertos do adversário em 3 LEDs de vida.

O código está em C puro para o **ATmega328P**, só com registradores do AVR
(avr-libc), sem bibliotecas do Arduino nem shields.

## O que o firmware faz (requisitos do edital)

| Requisito do edital | Como foi feito |
| --- | --- |
| Motores controlados pelo periférico PWM | Timer0 em Fast PWM nos enables do L293D (D5 = OC0B, D6 = OC0A) |
| Laser controlado por timer, 1 s ligado e 1 s desligado | Timer1 em modo CTC alterna o pino OC1A (D9) por hardware a cada 1 s. O laser fica sempre ativo, sem botão. Apaga no giro, nos 5 s e sem vidas, e o reinício o religa |
| 3 LEDs de vida, cada um em um GPIO, começando acesos | A1, A2 e A3. Cada acerto apaga um. Os 3 apagados indicam eliminação |
| Botão para reiniciar as vidas (de preferência por interrupção) | Botão em D2 pela interrupção externa INT0 |
| Ao detectar o laser: desativar motores e receptor e reativar após 5 s | Os motores param para comandos e o ADC deixa de ler o LDR por 5 s |
| A cada acerto: apagar um LED e girar 180° no próprio eixo | Logo após o acerto o robô apaga um LED e gira 180°. Depois fica parado até completar os 5 s |
| Sem bibliotecas prontas | Só `avr/io.h` e `avr/interrupt.h` (avr-libc, fornecida pela Microchip) |
| Documentação com Doxygen | `doxygen Doxyfile` gera `docs/html` |

### Sequência de um acerto

```
acerto ─► apaga 1 LED ─► gira 180° (CFG_GIRO_MS) ─► parado ─► 5 s após o acerto: motores e receptor reativados
          receptor e TODOS os comandos do Bluetooth desativados durante todo o intervalo
```

Durante o giro e a espera, o firmware descarta tudo o que chega pelo Bluetooth,
inclusive `S`. Assim nenhum botão do app interrompe ou altera o giro, e
nenhum comando fica guardado para executar depois. O laser também fica apagado
no giro e nos 5 s e volta a piscar quando o robô é reativado.

Com 0 vidas, o robô fica **eliminado** e inativo: o laser apaga e os motores,
o receptor e os comandos ficam desativados até alguém apertar o
botão de reinício, que também religa o laser.

## Mapa de periféricos

| Periférico | Uso |
| --- | --- |
| Timer0 | PWM dos motores (~977 Hz) e relógio de milissegundos pelo estouro |
| Timer1 | Laser em D9 (OC1A), alternando por hardware a cada 1 s |
| Timer2 | UART em software para receber do HC-05 em D10 (9600 8N1) |
| ADC0 | LDR em A0 |
| INT0 | Botão de reinício das vidas em D2 |
| PCINT2 | Detecta o início de cada byte do Bluetooth em D10 |

O HC-05 está em D10/D11 na placa, e não nos pinos da UART de hardware (D0/D1).
Por isso, a recepção foi feita em software. Assim, a USB fica livre para gravar
sem desconectar o módulo.

## Guia de instalação (placa nova, tudo em bornes)

O projeto da placa está em [`hardware/`](hardware/) (KiCad: `robo_face_unica.kicad_pro`).

Todos os bornes são de 2 vias. O **pino 1** é o que tem o pad quadrado na placa.

| Borne na placa | O que ligar | Pino 1 | Pino 2 |
| --- | --- | --- | --- |
| **Alimentação1** | Bateria (pack das pilhas) | **–** (GND) | **+** |
| **ON/OFF1** | Chave liga/desliga | um terminal da chave | outro terminal |
| **Motor1** | Motor da roda 1 | fio do motor | outro fio do motor |
| **Motor2** | Motor da roda 2 | fio do motor | outro fio do motor |
| **Laser1** | Módulo/diodo laser vermelho | **–** do laser | **+** do laser (5 V) |
| **LDR1** | LDR (receptor com difusor de 20 mm) | qualquer perna | outra perna |
| **LED1** (vida 1) | LED | **cátodo (–, perna curta)** | **ânodo (+, perna longa)** |
| **LED2** (vida 2) | LED | **ânodo (+, perna longa)** | **cátodo (–, perna curta)** |
| **LED3** (vida 3) | LED | **cátodo (–, perna curta)** | **ânodo (+, perna longa)** |
| **Reset1** | Botão de reinício das vidas (NA) | um terminal | outro terminal |

> ⚠️ **Atenção aos LEDs:** o LED2 tem a polaridade invertida em relação ao LED1
> e ao LED3 na placa. Se um LED de vida não acender, inverta os fios dele no borne.

**Conector HC-5 (módulo Bluetooth HC-05), 4 pinos:**

| Pino da placa | Pino do HC-05 | Ligação no Uno |
| --- | --- | --- |
| 1 | GND | GND |
| 2 | VCC | 5 V |
| 3 | RXD | D11 pelo divisor R1/R2 (5 V → 3,3 V) |
| 4 | TXD | D10 |

Os pinos STATE e EN do HC-05 ficam sem ligação.

**Arduino Uno:** encaixe a placa no Uno (shield próprio). A bateria entra pelo
VIN depois da chave ON/OFF e alimenta também o L293D (VCC2 dos motores).
O 5 V do Uno alimenta a lógica, o laser, o LDR, o botão e o HC-05.

**Montagem mecânica (edital):** laser no centro do robô a 100 mm de altura,
receptor (LDR com difusor de 20 mm) **à direita do laser** na mesma altura e
LEDs de vida apontados para cima, sem cobrir o LDR. As dimensões máximas são 200 × 200 × 200 mm.

### Pino a pino (para conferência)

| Função | Pino do Uno | Componente |
| --- | --- | --- |
| Motor1 PWM / sentido | D5 / D4, D3 | L293D EN1,2 / 1A, 2A |
| Motor2 PWM / sentido | D6 / D7, D8 | L293D EN3,4 / 3A, 4A |
| Laser | D9 | R8 1 kΩ → base do BC337 (R9 10 kΩ para GND) |
| LDR | A0 | R7 10 kΩ para GND e C8 100 nF |
| Vidas | A1, A2, A3 | R4, R5, R6 330 Ω para GND |
| Botão de vidas | D2 (INT0) | R3 10 kΩ para GND, o botão leva 5 V |
| HC-05 TX → Uno | D10 | — |
| Uno → HC-05 RX | D11 | divisor R1 1 kΩ / R2 2 kΩ |

## Gravar o firmware no Uno

### Windows (dois cliques)

1. Instale o **Arduino IDE** ([arduino.cc/en/software](https://www.arduino.cc/en/software)),
   abra-o uma vez e selecione a placa **Arduino Uno**. O script usa o compilador
   e o avrdude que vêm com ele.
2. Baixe este repositório (**Code → Download ZIP**) e extraia.
3. Ligue o Uno na USB com um cabo **de dados**.
4. Dê dois cliques em **`gravar.bat`**.

O script acha a porta do Uno sozinho (Arduino original, CH340, FTDI ou CP210x)
e ignora as portas Bluetooth. Depois compila o `src/` e grava. Se houver mais
de uma porta possível, ele mostra uma lista para você escolher.

| Comando | Para quê |
| --- | --- |
| `gravar.bat` | Compila e grava |
| `gravar.bat -Portas` | Só mostra as portas COM e qual parece ser o Uno |
| `gravar.bat -Porta COM5` | Grava numa porta específica |

Sem o compilador, o script grava o `gigantes_mdf.hex` que já vem compilado no repositório.

### Linux / macOS

```sh
sudo apt install make gcc-avr avr-libc binutils-avr avrdude   # Debian/Ubuntu
make upload                 # acha /dev/ttyACM*, /dev/ttyUSB* ou /dev/cu.usb*
make upload PORT=/dev/ttyACM1   # para escolher a porta
```

## Configurar o RoboRemo (celular)

1. **Parear o HC-05:** ligue o robô (o LED do HC-05 pisca rápido). No Android,
   vá em *Configurações → Bluetooth*, pareie com **HC-05** e use o PIN **1234**
   (ou **0000**). O módulo já vem de fábrica em 9600 baud, que é o valor que o firmware usa.
2. **Conectar:** no RoboRemo, toque em **menu → connect → Bluetooth (RFCOMM)**
   e escolha o HC-05. O LED do módulo passa a piscar devagar.
3. **Montar a tela:** toque em **menu → edit ui**. Toque em um espaço vazio,
   escolha **button** e crie os botões da tabela. Em cada botão, toque nele e use
   **set press action** e **set release action**.

   | Botão | press action | release action |
   | --- | --- | --- |
   | Frente | `F` | `S` |
   | Ré | `B` | `S` |
   | Esquerda | `L` | `S` |
   | Direita | `R` | `S` |
   | Parar | `S` | *(vazio)* |

4. Saia com **menu → don't edit ui**. Para guardar a tela, use **menu → interface → save**.

O robô anda enquanto o botão está pressionado e para ao soltar. O laser
não tem botão: pisca 1 s aceso e 1 s apagado desde que o robô é ligado, apaga durante
o giro e os 5 s depois de um acerto e também quando as vidas acabam. O botão de reinício o religa.
O RoboRemo manda uma quebra de linha depois de cada comando, e o firmware a ignora.

## Teste e calibração

Todos os ajustes ficam em [`src/config.h`](src/config.h). Depois de mudar um valor, rode `gravar.bat` de novo.

1. **Vidas:** ao ligar, os 3 LEDs acendem. O botão Reset1 restaura as 3 vidas a qualquer momento.
2. **Sentido das rodas:** com as rodas suspensas, segure **Frente**. Se uma roda
   girar ao contrário, troque `CFG_INVERTER_MOTOR1` ou `CFG_INVERTER_MOTOR2`.
   Outra opção é inverter os fios do motor no borne.
3. **Laser:** ligue o robô. O laser deve piscar 1 s aceso e 1 s apagado, sem precisar de botão.
4. **Receptor:** acerte o LDR com o laser. Um LED de vida apaga, o robô gira e
   fica parado até completar 5 s. Se ele não detectar o laser, abaixe
   `CFG_LIMIAR_LUZ`. Se disparar sozinho com a luz ambiente, aumente o limiar.
   `CFG_LIMIAR_ESCURO` precisa ficar abaixo de `CFG_LIMIAR_LUZ`.
5. **Giro de 180°:** marque a posição no chão, provoque um acerto e ajuste
   `CFG_GIRO_MS` até o giro chegar a meia volta. Sem encoders, o giro é
   medido por tempo e muda com a bateria e o piso.

## Estrutura do repositório

| Caminho | Conteúdo |
| --- | --- |
| `src/main.c` | Firmware |
| `src/config.h` | Ajustes de calibração |
| `gravar.bat`, `gravar.ps1` | Compilar e gravar no Windows com detecção de porta |
| `Makefile` | Compilar e gravar no Linux/macOS |
| `gigantes_mdf.hex` | Firmware já compilado |
| `hardware/` | Projeto KiCad da placa nova (esquema, PCB, Gerbers e G-code da fresadora) |
| `Doxyfile`, `docs/html/` | Documentação Doxygen (abra `docs/html/index.html`) |

Para regerar a documentação: `doxygen Doxyfile`.
