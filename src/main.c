/** @file main.c
 *  @brief Firmware do Gigante de MDF para ATmega328P (Arduino Uno R3, 16 MHz).
 *
 *  Escrito só com registradores do AVR (avr-libc), sem bibliotecas do Arduino.
 *
 *  | Periférico | Uso |
 *  | --- | --- |
 *  | Timer0 | PWM dos motores em D5 (OC0B) e D6 (OC0A) e relógio em ms pelo estouro |
 *  | Timer1 | Laser em D9 (OC1A): alterna sozinho a cada 1 s (modo CTC) |
 *  | Timer2 | Amostragem da UART em software do Bluetooth (RX em D10) |
 *  | ADC0   | Receptor de luz (LDR em A0) |
 *  | INT0   | Botão de reinício das vidas em D2 |
 *  | PORTC  | LEDs de vida em A1, A2 e A3 |
 */
#include "config.h"
#include <stdbool.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000UL
#error "Selecione Arduino Uno (ATmega328P, 16 MHz)."
#endif

/** @brief Situação do robô na prova. */
typedef enum {
  PRONTO,     ///< Aceita comandos e lê o receptor.
  GIRANDO,    ///< Atingido: girando 180°. Receptor desativado.
  BLOQUEADO,  ///< Atingido: parado até completar 5 s. Receptor desativado.
  ELIMINADO   ///< Sem vidas: motores, laser, receptor e comandos desativados até o botão.
} Estado;

/** @brief Sentido de movimento dos motores. */
typedef enum { PARAR, FRENTE, RE, ESQUERDA, DIREITA } Movimento;

/* ---- Relógio em milissegundos (estouro do Timer0 a cada 1,024 ms) ---- */
static volatile uint32_t relogioMs = 0;
static volatile uint8_t fracaoMs = 0;  ///< Em unidades de 8 µs (0 a 124).

/* ---- Recepção Bluetooth (UART em software, 9600 8N1) ---- */
static volatile uint8_t filaBt[8];
static volatile uint8_t entradaBt = 0;
static volatile uint8_t saidaBt = 0;
static uint8_t byteBt = 0;
static uint8_t bitBt = 0;

/* ---- Estado do jogo ---- */
static volatile bool pediuReinicio = false;
static Estado estado = PRONTO;
static uint8_t vidas = 3;
static bool laserLigado = false;
static uint8_t leiturasAltas = 0;
static bool sensorArmado = false;
static bool botaoEmDebounce = false;
static uint32_t inicioDebounce = 0;
static uint32_t instanteAcerto = 0;
static uint32_t ultimaLeitura = 0;

/** @brief Lê o relógio sem ser interrompido no meio da cópia. */
static uint32_t tempoMs(void) {
  const uint8_t sreg = SREG;
  cli();
  const uint32_t instante = relogioMs;
  SREG = sreg;
  return instante;
}

/** @brief Diz se já se passaram @p prazo ms desde @p desde. */
static bool passou(uint32_t agora, uint32_t desde, uint16_t prazo) {
  return (uint32_t)(agora - desde) >= prazo;
}

/** @brief Acende em A1, A2 e A3 um LED por vida restante. */
static void mostrarVidas(void) {
  const uint8_t mascara = _BV(PC1) | _BV(PC2) | _BV(PC3);
  const uint8_t ligados = (uint8_t)(((1U << vidas) - 1U) << PC1);
  PORTC = (PORTC & ~mascara) | ligados;
}

/** @brief Aplica um movimento pelo L293D com o PWM indicado.
 *
 *  Os enables (D5 e D6) são desligados antes de trocar o sentido.
 *  Motor1: D4 (1A) e D3 (2A). Motor2: D7 (3A) e D8 (4A).
 */
static void aplicarMovimento(Movimento novo, uint8_t pwm) {
  TCCR0A &= ~(_BV(COM0A1) | _BV(COM0B1));
  PORTD &= ~(_BV(PD3) | _BV(PD4) | _BV(PD5) | _BV(PD6) | _BV(PD7));
  PORTB &= ~_BV(PB0);
  if (novo == PARAR) {
    return;
  }
  const bool frente1 = novo == FRENTE || novo == DIREITA;
  const bool frente2 = novo == FRENTE || novo == ESQUERDA;
  PORTD |= (frente1 != CFG_INVERTER_MOTOR1) ? _BV(PD4) : _BV(PD3);
  if (frente2 != CFG_INVERTER_MOTOR2) {
    PORTD |= _BV(PD7);
  } else {
    PORTB |= _BV(PB0);
  }
  OCR0B = pwm;  // D5, Motor1
  OCR0A = pwm;  // D6, Motor2
  TCCR0A |= _BV(COM0A1) | _BV(COM0B1);
}

/** @brief Liga ou desliga a sequência do laser (1 s aceso, 1 s apagado).
 *
 *  O Timer1 em CTC alterna o pino OC1A (D9) por hardware a cada
 *  CFG_LASER_MS. O software só inicia e para o timer.
 */
static void controlarLaser(bool ligar) {
  TCCR1B = _BV(WGM12);  // Para o contador e mantém o modo CTC.
  TCNT1 = 0;
  if (ligar) {
    TCCR1A = _BV(COM1A0);              // Alterna OC1A a cada comparação.
    TCCR1C = _BV(FOC1A);               // Força a primeira troca: acende já.
    TCCR1B = _BV(WGM12) | _BV(CS12) | _BV(CS10);  // Divisor 1024.
  } else {
    TCCR1A = _BV(COM1A1);              // Limpa OC1A na comparação.
    TCCR1C = _BV(FOC1A);               // Força o laser a apagar.
    TCCR1A = 0;                        // Devolve D9 ao PORTB (nível baixo).
  }
  laserLigado = ligar;
}

/** @brief Faz uma conversão do ADC0 (LDR). */
static uint16_t lerAdc(void) {
  ADCSRA |= _BV(ADSC);
  while (ADCSRA & _BV(ADSC)) {}
  return ADC;
}

/** @brief Volta às 3 vidas e libera o robô. */
static void reiniciarVidas(void) {
  aplicarMovimento(PARAR, 0);
  vidas = 3;
  mostrarVidas();
  controlarLaser(true);  // O reinício também religa o laser.
  estado = PRONTO;
  sensorArmado = false;
  leiturasAltas = 0;
}

/** @brief Confirma o toque no botão (INT0) depois do debounce. */
static void atualizarBotao(uint32_t agora) {
  if (pediuReinicio) {
    pediuReinicio = false;
    if (!botaoEmDebounce) {
      botaoEmDebounce = true;
      inicioDebounce = agora;
    }
  }
  if (botaoEmDebounce && passou(agora, inicioDebounce, CFG_DEBOUNCE_MS)) {
    botaoEmDebounce = false;
    if (PIND & _BV(PD2)) {
      reiniciarVidas();
    }
  }
}

/** @brief Conduz a sequência após um acerto: giro de 180° e espera de 5 s. */
static void atualizarAcerto(uint32_t agora) {
  if (estado == GIRANDO && passou(agora, instanteAcerto, CFG_GIRO_MS)) {
    aplicarMovimento(PARAR, 0);
    estado = BLOQUEADO;
  } else if (estado == BLOQUEADO &&
             passou(agora, instanteAcerto, CFG_BLOQUEIO_MS)) {
    estado = vidas ? PRONTO : ELIMINADO;  // Reativa motores, receptor e comandos.
    if (vidas) {
      controlarLaser(true);  // Laser volta junto, depois dos 5 s.
    }
  }
}

/** @brief Lê o LDR e registra um acerto na passagem de escuro para claro. */
static void atualizarReceptor(uint32_t agora) {
  if (estado != PRONTO || !passou(agora, ultimaLeitura, CFG_LEITURA_MS)) {
    return;
  }
  ultimaLeitura = agora;
  const uint16_t valor = lerAdc();
  if (valor <= CFG_LIMIAR_ESCURO) {
    sensorArmado = true;
  }
  if (!sensorArmado || valor < CFG_LIMIAR_LUZ) {
    leiturasAltas = 0;
    return;
  }
  if (++leiturasAltas < CFG_AMOSTRAS) {
    return;
  }

  // Acerto: apaga uma vida, desativa receptor e motores e gira 180°.
  sensorArmado = false;
  leiturasAltas = 0;
  --vidas;
  mostrarVidas();
  controlarLaser(false);  // Sem laser no giro e nos 5 s; sem vidas, fica apagado.
  instanteAcerto = agora;
  estado = GIRANDO;
  aplicarMovimento(DIREITA, CFG_PWM_GIRO);
}

/** @brief Executa um comando recebido do RoboRemo.
 *
 *  Só aceita comandos no estado PRONTO. Durante o giro, a espera de 5 s e a
 *  eliminação, todo byte recebido é descartado. Assim nada interrompe a
 *  sequência e nada fica guardado para executar quando ela terminar.
 */
static void interpretarComando(char comando) {
  if (estado != PRONTO) {
    return;
  }
  switch (comando) {
    case 'F': aplicarMovimento(FRENTE, CFG_PWM_MOVIMENTO); break;
    case 'B': aplicarMovimento(RE, CFG_PWM_MOVIMENTO); break;
    case 'L': aplicarMovimento(ESQUERDA, CFG_PWM_MOVIMENTO); break;
    case 'R': aplicarMovimento(DIREITA, CFG_PWM_MOVIMENTO); break;
    case 'S': aplicarMovimento(PARAR, 0); break;
    default: break;  // Ignora quebras de linha e outros caracteres.
  }
}

/** @brief Relógio: 16 MHz / 64 / 256 = estouro a cada 1,024 ms. */
ISR(TIMER0_OVF_vect) {
  uint32_t ms = relogioMs + 1;
  uint8_t fracao = fracaoMs + 3;  // 0,024 ms = 3 unidades de 8 µs.
  if (fracao >= 125) {
    fracao -= 125;
    ++ms;
  }
  fracaoMs = fracao;
  relogioMs = ms;
}

/** @brief Detecta o bit de início do byte que chega em D10. */
ISR(PCINT0_vect) {
  if (!(PINB & _BV(PB2))) {
    PCMSK0 = 0;
    bitBt = 0;
    byteBt = 0;
    TCNT2 = 0;
    OCR2A = 103;  // Meio bit a 9600 baud, com Timer2 a 2 MHz.
    TIFR2 = _BV(OCF2A);
    TCCR2B = _BV(CS21);
  }
}

/** @brief Amostra os 8 bits no meio de cada bit e guarda o byte na fila. */
ISR(TIMER2_COMPA_vect) {
  const bool alto = (PINB & _BV(PB2)) != 0;
  if (bitBt == 0 && !alto) {
    OCR2A = 207;  // Um bit inteiro por comparação.
    ++bitBt;
    return;
  }
  if (bitBt >= 1 && bitBt <= 8) {
    if (alto) {
      byteBt |= (uint8_t)(1U << (bitBt - 1));
    }
    ++bitBt;
    return;
  }
  if (bitBt == 9 && alto) {
    const uint8_t proximo = (entradaBt + 1U) & 7U;
    if (proximo != saidaBt) {
      filaBt[entradaBt] = byteBt;
      entradaBt = proximo;
    }
  }
  TCCR2B = 0;
  PCIFR = _BV(PCIF0);
  PCMSK0 = _BV(PCINT2);
}

/** @brief Botão de reinício das vidas (borda de subida em D2). */
ISR(INT0_vect) {
  pediuReinicio = true;
}

/** @brief Configura GPIO, timers, ADC e interrupções. */
static void iniciarRobo(void) {
  cli();

  // Saídas em nível baixo antes de virarem saídas.
  PORTB &= ~(_BV(PB0) | _BV(PB1));
  DDRB |= _BV(PB0) | _BV(PB1);                       // D8 (4A), D9 (laser)
  PORTD &= ~(_BV(PD2) | _BV(PD3) | _BV(PD4) | _BV(PD5) |
             _BV(PD6) | _BV(PD7));
  DDRD &= ~_BV(PD2);                                 // D2 entrada (R3 pull-down)
  DDRD |= _BV(PD3) | _BV(PD4) | _BV(PD5) | _BV(PD6) | _BV(PD7);
  DDRC &= ~_BV(PC0);                                 // A0 entrada analógica
  PORTC &= ~_BV(PC0);
  DDRC |= _BV(PC1) | _BV(PC2) | _BV(PC3);            // LEDs de vida
  mostrarVidas();

  // Timer0: Fast PWM, divisor 64 (976,56 Hz) e estouro como relógio.
  TCCR0B = 0;
  TCCR0A = _BV(WGM00) | _BV(WGM01);
  TCNT0 = 0;
  OCR0A = 0;
  OCR0B = 0;
  TIFR0 = _BV(TOV0);
  TIMSK0 = _BV(TOIE0);
  TCCR0B = _BV(CS01) | _BV(CS00);

  // Timer1: CTC com divisor 1024. 16 MHz / 1024 = 15 625 contagens por segundo.
  TCCR1A = 0;
  TCCR1B = _BV(WGM12);
  TIMSK1 = 0;
  OCR1A = (uint16_t)(15625UL * CFG_LASER_MS / 1000UL - 1UL);
  controlarLaser(true);  // Laser sempre ativo: 1 s aceso, 1 s apagado.

  // ADC: referência AVcc, canal ADC0, divisor 128 (125 kHz).
  ADMUX = _BV(REFS0);
  ADCSRB = 0;
  DIDR0 |= _BV(ADC0D);
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);

  // Bluetooth: RX em D10 (PCINT2). D11 fica em repouso alto (sem transmissão).
  DDRB &= ~_BV(PB2);
  PORTB |= _BV(PB2) | _BV(PB3);
  DDRB |= _BV(PB3);
  TCCR2B = 0;
  TCCR2A = _BV(WGM21);
  TIMSK2 = _BV(OCIE2A);
  PCIFR = _BV(PCIF0);
  PCMSK0 = _BV(PCINT2);
  PCICR = _BV(PCIE0);

  // INT0 na borda de subida: o botão aplica 5 V em D2.
  EICRA = _BV(ISC01) | _BV(ISC00);
  EIFR = _BV(INTF0);
  EIMSK = _BV(INT0);
  sei();
}

/** @brief Ponto de entrada: inicializa e roda o laço principal. */
int main(void) {
  iniciarRobo();
  for (;;) {
    const uint32_t agora = tempoMs();
    atualizarBotao(agora);
    atualizarReceptor(agora);
    atualizarAcerto(agora);
    if (saidaBt != entradaBt) {
      const char comando = (char)filaBt[saidaBt];
      saidaBt = (saidaBt + 1U) & 7U;
      interpretarComando(comando);
    }
  }
}
