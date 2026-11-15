#ifndef BOARD_H
#define BOARD_H

#include "stm32f4xx_hal.h"

/* Coding Day single motor: PB6/PB7 are TIM4_CH1/CH2.
 * Quadrature: TIM1 PA8/PA9 and TIM8 PC6/PC7. */
#define BOARD_MOTOR_AIN1_CHANNEL 1U
#define BOARD_MOTOR_AIN2_CHANNEL 2U
/* Compatibility aliases for the retained, unused legacy Motor.c module. */
#define BOARD_MOTOR_BIN1_CHANNEL BOARD_MOTOR_AIN1_CHANNEL
#define BOARD_MOTOR_BIN2_CHANNEL BOARD_MOTOR_AIN2_CHANNEL
#define BOARD_PWM_PERIOD         799U /* 16 MHz / 800 = 20 kHz */

void Board_Init(void);
void Board_MotorAllOff(void);
void Board_SetMotorPwm(uint8_t channel, uint16_t duty);
uint32_t Board_Micros(void);
void Board_DelayMicros(uint32_t micros);
uint8_t Board_ButtonK1Pressed(void); /* PB1, active low */
uint8_t Board_ButtonK2Pressed(void); /* PB15, active low */
void Board_SetLed(uint8_t on);       /* Nucleo LD2 PA5, active high */

#endif
