/** @file main.c
 *  @brief Firmware de bancada com acesso direto aos periféricos AVR.
 */
#include "config.h"
#include <stdbool.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000UL
#error "Selecione Arduino Uno (ATmega328P, 16 MHz)."
#endif

typedef enum { PRONTO, BLOQUEADO, GIRANDO, ELIMINADO } Estado;
typedef enum { PARAR, FRENTE, RE, ESQUERDA, DIREITA } Movimento;

static volatile uint32_t relogioMs = 0;
static volatile uint8_t pediuReset = 0;
static volatile uint16_t faseLed = 0;
static volatile bool demonstracao = false;
static volatile uint8_t filaBt[8];
static volatile uint8_t entradaBt = 0;
static volatile uint8_t saidaBt = 0;
static uint8_t byteBt = 0;
static uint8_t bitBt = 0;

static Estado estado = PRONTO;
static Movimento movimento = PARAR;
static uint8_t vidas = 3;
static uint8_t leiturasAltas = 0;
static bool sensorArmado = false;
static bool botaoEmDebounce = false;
static uint32_t inicioDebounce = 0;
static uint32_t inicioEstado = 0;
static uint32_t ultimoComando = 0;
static uint32_t ultimaLeitura = 0;
static uint16_t valorAdc = 0;

static uint32_t tempoMs(void) {
  const uint8_t sreg = SREG;
  cli();
  const uint32_t instante = relogioMs;
  SREG = sreg;
  return instante;
}

static bool passou(uint32_t agora, uint32_t desde, uint16_t prazo) {
  return (uint32_t)(agora - desde) >= prazo;
}

/** @brief Mostra as vidas em A1, A2 e A3, com nível alto para acender. */
static void mostrarVidas(void) {
  const uint8_t mascara = _BV(PC1) | _BV(PC2) | _BV(PC3);
  const uint8_t ligados = ((1U << vidas) - 1U) << PC1;
  PORTC = (PORTC & ~mascara) | ligados;
}

/** @brief Controla D13 e reinicia a contagem de cada demonstração. */
static void demonstrarLed(bool ligado) {
  const uint8_t sreg = SREG;
  cli();
  faseLed = 0;
  demonstracao = ligado;
  if (ligado) {
    PORTB |= _BV(PB5);
  } else {
    PORTB &= ~_BV(PB5);
  }
  SREG = sreg;
}

/** @brief Desliga os enables antes de mudar o sentido das rodas. */
static void aplicarMovimento(Movimento novo, uint8_t pwm) {
  TCCR0A &= ~(_BV(COM0A1) | _BV(COM0B1));
  PORTD &= ~(_BV(PD3) | _BV(PD4) | _BV(PD5) | _BV(PD6) | _BV(PD7));
  PORTB &= ~_BV(PB0);
  movimento = novo;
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
  OCR0B = pwm;  // D5, motor 1
  OCR0A = pwm;  // D6, motor 2
  TCCR0A |= _BV(COM0A1) | _BV(COM0B1);
}

static uint16_t lerAdc(void) {
  ADCSRA |= _BV(ADSC);
  while (ADCSRA & _BV(ADSC)) {}
  return ADC;
}

static void enviar(char caractere) {
  while (!(UCSR0A & _BV(UDRE0))) {}
  UDR0 = caractere;
}

static void mostrarAdc(void) {
  uint16_t resto = valorAdc;
  for (uint16_t divisor = 1000; divisor != 0; divisor /= 10) {
    enviar('0' + resto / divisor);
    resto %= divisor;
  }
  enviar('\r');
  enviar('\n');
}

static void restaurarVidas(void) {
  aplicarMovimento(PARAR, 0);
  demonstrarLed(false);
  estado = PRONTO;
  vidas = 3;
  mostrarVidas();
  sensorArmado = false;
  leiturasAltas = 0;
}

static void atualizarBotao(uint32_t agora) {
  if (pediuReset) {
    pediuReset = 0;
    if (!botaoEmDebounce) {
      botaoEmDebounce = true;
      inicioDebounce = agora;
    }
  }
  if (botaoEmDebounce && passou(agora, inicioDebounce, CFG_DEBOUNCE_MS)) {
    botaoEmDebounce = false;
    if (PIND & _BV(PD2)) {
      restaurarVidas();
    }
  }
}

static void atualizarMovimento(uint32_t agora) {
  if (estado == BLOQUEADO &&
      passou(agora, inicioEstado, CFG_BLOQUEIO_MS)) {
    estado = GIRANDO;
    inicioEstado = agora;
    aplicarMovimento(DIREITA, CFG_PWM_GIRO);
  } else if (estado == GIRANDO &&
             passou(agora, inicioEstado, CFG_GIRO_MS)) {
    aplicarMovimento(PARAR, 0);
    estado = vidas ? PRONTO : ELIMINADO;
  } else if (estado == PRONTO && movimento != PARAR &&
             passou(agora, ultimoComando, CFG_COMANDO_MS)) {
    aplicarMovimento(PARAR, 0);
  }
}

/** @brief Detecta uma transição de escuro para claro, com histerese. */
static void atualizarSensor(uint32_t agora) {
  if (estado == BLOQUEADO || vidas == 0 ||
      !passou(agora, ultimaLeitura, CFG_LEITURA_MS)) {
    return;
  }
  ultimaLeitura = agora;
  valorAdc = lerAdc();
  if (valorAdc <= CFG_LIMIAR_ESCURO) {
    sensorArmado = true;
  }
  if (!sensorArmado || valorAdc < CFG_LIMIAR_LUZ) {
    leiturasAltas = 0;
    return;
  }
  if (++leiturasAltas < CFG_AMOSTRAS) {
    return;
  }

  aplicarMovimento(PARAR, 0);
  demonstrarLed(false);
  sensorArmado = false;
  leiturasAltas = 0;
  --vidas;
  mostrarVidas();
  inicioEstado = agora;
  estado = BLOQUEADO;
}

static void interpretarComando(char comando, uint32_t agora) {
  if (comando == 'P') {
    mostrarAdc();
    return;
  }
  if (comando == 'S') {
    aplicarMovimento(PARAR, 0);
    if (estado == GIRANDO) {
      estado = vidas ? PRONTO : ELIMINADO;
    }
    return;
  }
  if (estado != PRONTO) {
    return;
  }
  Movimento novo;
  switch (comando) {
    case 'F': novo = FRENTE; break;
    case 'B': novo = RE; break;
    case 'L': novo = ESQUERDA; break;
    case 'R': novo = DIREITA; break;
    case 'T': demonstrarLed(!demonstracao); return;
    default: return;
  }
  ultimoComando = agora;
  if (novo != movimento) {
    aplicarMovimento(novo, CFG_PWM_MOVIMENTO);
  }
}

/** @brief Detecta a borda inicial do sinal UART recebido em D10. */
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

/** @brief Valida início e parada, amostra oito bits e enfileira o byte. */
ISR(TIMER2_COMPA_vect) {
  const bool alto = (PINB & _BV(PB2)) != 0;
  if (bitBt == 0 && !alto) {
    OCR2A = 207;  // Um bit por comparação após validar o início.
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

ISR(TIMER1_COMPA_vect) {
  ++relogioMs;
  if (demonstracao && ++faseLed == CFG_FASE_LED_MS) {
    PINB = _BV(PB5);  // Escrever 1 em PINB alterna o latch de D13.
    faseLed = 0;
  }
}

ISR(INT0_vect) {
  pediuReset = 1;
}

static void iniciarRobo(void) {
  cli();

  // Limpa as saídas antes de habilitar os GPIO. D9 fica em nível baixo.
  PORTB &= ~(_BV(PB0) | _BV(PB1) | _BV(PB5));
  DDRB |= _BV(PB0) | _BV(PB1) | _BV(PB5);
  PORTD &= ~(_BV(PD2) | _BV(PD3) | _BV(PD4) | _BV(PD5) |
             _BV(PD6) | _BV(PD7));
  DDRD &= ~_BV(PD2);
  DDRD |= _BV(PD3) | _BV(PD4) | _BV(PD5) | _BV(PD6) | _BV(PD7);
  DDRC &= ~_BV(PC0);
  PORTC &= ~_BV(PC0);
  DDRC |= _BV(PC1) | _BV(PC2) | _BV(PC3);
  mostrarVidas();

  // Timer0 em Fast PWM, divisor 64, frequência de 976,56 Hz.
  TCCR0B = 0;
  TIMSK0 = 0;  // O firmware usa Timer1 como relógio.
  TCCR0A = _BV(WGM00) | _BV(WGM01);
  TCNT0 = 0;
  OCR0A = 0;
  OCR0B = 0;
  TCCR0B = _BV(CS01) | _BV(CS00);

  // Timer1 em CTC. 16 MHz / 64 / (249 + 1) = 1000 Hz.
  TCCR1B = 0;
  TCCR1A = 0;
  TCNT1 = 0;
  OCR1A = 249;
  TIFR1 = _BV(OCF1A);
  TIMSK1 = _BV(OCIE1A);
  TCCR1B = _BV(WGM12) | _BV(CS11) | _BV(CS10);

  ADMUX = _BV(REFS0);  // Referência AVcc e canal ADC0.
  ADCSRB = 0;
  DIDR0 |= _BV(ADC0D);
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);

  UCSR0A = 0;
  UBRR0 = 103;  // 9600 bit/s, 16 MHz, modo normal.
  UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);  // 8N1.
  UCSR0B = _BV(RXEN0) | _BV(TXEN0);

  // UART Bluetooth somente RX em PB2/D10. D11 permanece em repouso alto.
  DDRB &= ~_BV(PB2);
  PORTB |= _BV(PB2) | _BV(PB3);
  DDRB |= _BV(PB3);
  TCCR2B = 0;
  TCCR2A = _BV(WGM21);
  TIMSK2 = _BV(OCIE2A);
  PCIFR = _BV(PCIF0);
  PCMSK0 = _BV(PCINT2);
  PCICR = _BV(PCIE0);

  EICRA = _BV(ISC01) | _BV(ISC00);  // INT0 na borda de subida.
  EIFR = _BV(INTF0);
  EIMSK = _BV(INT0);
  sei();
}

static void executarRobo(void) {
  const uint32_t agora = tempoMs();
  atualizarBotao(agora);
  atualizarSensor(agora);
  atualizarMovimento(agora);
  if (UCSR0A & _BV(RXC0)) {
    interpretarComando(UDR0, agora);
  }
  if (saidaBt != entradaBt) {
    const char comando = (char)filaBt[saidaBt];
    saidaBt = (saidaBt + 1U) & 7U;
    if (comando != 'P') {
      interpretarComando(comando, agora);
    }
  }
}

int main(void) {
  iniciarRobo();
  for (;;) {
    executarRobo();
  }
}
