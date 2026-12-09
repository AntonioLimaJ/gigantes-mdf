/** @file config.h
 *  @brief Parâmetros de calibração do Gigante de MDF.
 *
 *  Altere apenas estes valores para ajustar o robô ao chassi, às baterias
 *  e à luz do local da prova. Depois, compile e grave de novo.
 */
#pragma once
#include <stdint.h>

/** @name Motores (PWM do Timer0, escala de 0 a 255) */
///@{
#define CFG_PWM_MOVIMENTO 155  ///< Velocidade nos comandos F, B, L e R.
#define CFG_PWM_GIRO 150       ///< Velocidade do giro de 180° após um acerto.
#define CFG_INVERTER_MOTOR1 0  ///< Use 1 se o Motor1 girar ao contrário em F.
#define CFG_INVERTER_MOTOR2 1  ///< Use 1 se o Motor2 girar ao contrário em F.
///@}

/** @name Tempos */
///@{
#define CFG_GIRO_MS 650        ///< Duração do giro de 180°. Medir no piso.
#define CFG_BLOQUEIO_MS 5000   ///< Motores e receptor desativados após um acerto.
#define CFG_LASER_MS 1000      ///< Laser: 1 s ligado e 1 s desligado.
#define CFG_LEITURA_MS 10      ///< Intervalo entre leituras do LDR.
#define CFG_DEBOUNCE_MS 35     ///< Filtro do botão de reinício das vidas.
///@}

/** @name Receptor (LDR em A0, ADC de 0 a 1023) */
///@{
#define CFG_LIMIAR_LUZ 750     ///< Acima disto conta como laser.
#define CFG_LIMIAR_ESCURO 650  ///< Abaixo disto o receptor rearma.
#define CFG_AMOSTRAS 3         ///< Leituras altas seguidas para contar um acerto.
///@}

_Static_assert(CFG_LIMIAR_ESCURO < CFG_LIMIAR_LUZ && CFG_LIMIAR_LUZ <= 1023,
               "Confira os limiares do ADC.");
_Static_assert(CFG_GIRO_MS < CFG_BLOQUEIO_MS,
               "O giro precisa terminar dentro dos 5 s de bloqueio.");
_Static_assert(CFG_LASER_MS >= 1 && CFG_LASER_MS <= 4194,
               "O Timer1 com divisor 1024 conta no máximo 4,19 s.");
