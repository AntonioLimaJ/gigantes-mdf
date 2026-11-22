/** @file config.h
 *  @brief Parâmetros de calibração do chassi e do sensor.
 */
#pragma once
#include <stdint.h>

#define CFG_PWM_MOVIMENTO 155  ///< Escala de 0 a 255.
#define CFG_PWM_GIRO 150       ///< Escala de 0 a 255.
#define CFG_INVERTER_MOTOR1 0
#define CFG_INVERTER_MOTOR2 1
#define CFG_GIRO_MS 650       ///< Estimativa inicial. Medir no piso.
#define CFG_COMANDO_MS 700    ///< Prazo para renovar um comando manual.
#define CFG_BLOQUEIO_MS 5000
#define CFG_FASE_LED_MS 1000
#define CFG_LEITURA_MS 10
#define CFG_LIMIAR_LUZ 750   ///< ADC de 0 a 1023 para detectar luz.
#define CFG_LIMIAR_ESCURO 650 ///< ADC para rearmar o sensor.
#define CFG_AMOSTRAS 3       ///< Leituras altas seguidas para detectar.
#define CFG_DEBOUNCE_MS 35

_Static_assert(CFG_LIMIAR_ESCURO < CFG_LIMIAR_LUZ && CFG_LIMIAR_LUZ <= 1023,
              "Confira os limiares do ADC.");
