#include "Board.h"

static void Board_ConfigOutput(GPIO_TypeDef *port, uint16_t pins, uint32_t pull)
{
    GPIO_InitTypeDef gpio = {0};
    HAL_GPIO_WritePin(port, pins, GPIO_PIN_RESET);
    gpio.Pin = pins;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = pull;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &gpio);
}

void Board_MotorAllOff(void)
{
    if ((RCC->APB1ENR & RCC_APB1ENR_TIM4EN) != 0U) {
        TIM4->CCR1 = 0U;
        TIM4->CCR2 = 0U;
    }
}

void Board_SetMotorPwm(uint8_t channel, uint16_t duty)
{
    if (duty > BOARD_PWM_PERIOD) {
        duty = BOARD_PWM_PERIOD;
    }
    if (channel == 1U) TIM4->CCR1 = duty;
    else if (channel == 2U) TIM4->CCR2 = duty;
}

uint32_t Board_Micros(void)
{
    return TIM2->CNT;
}

void Board_DelayMicros(uint32_t micros)
{
    const uint32_t start = Board_Micros();
    while ((uint32_t)(Board_Micros() - start) < micros) {
        __NOP();
    }
}

uint8_t Board_ButtonK1Pressed(void)
{
    return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET) ? 1U : 0U;
}

uint8_t Board_ButtonK2Pressed(void)
{
    return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_15) == GPIO_PIN_RESET) ? 1U : 0U;
}

uint8_t Board_ButtonK3Pressed(void)
{
    return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_14) == GPIO_PIN_RESET) ? 1U : 0U;
}

uint8_t Board_ButtonK4Pressed(void)
{
    return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_13) == GPIO_PIN_RESET) ? 1U : 0U;
}

void Board_SetBuzzer(uint8_t on)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Board_SetLed(uint8_t on)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Board_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    Board_ConfigOutput(GPIOA, GPIO_PIN_5, GPIO_NOPULL);
    Board_ConfigOutput(GPIOB, GPIO_PIN_10, GPIO_NOPULL);

    /* K1/K2 motor demo and K3 presentation navigation. */
    gpio.Pin = GPIO_PIN_1 | GPIO_PIN_14 | GPIO_PIN_15;
    gpio.Mode = GPIO_MODE_IT_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &gpio);
    HAL_NVIC_SetPriority(EXTI1_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(EXTI1_IRQn);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

    /* TIM2 provides a free-running 1 MHz timestamp. */
    __HAL_RCC_TIM2_CLK_ENABLE();
    TIM2->CR1 = 0U;
    TIM2->PSC = 15U;
    TIM2->ARR = 0xFFFFFFFFUL;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CNT = 0U;
    TIM2->CR1 = TIM_CR1_CEN;

    /* TIM4_CH1/CH2 drive the two AT8236 inputs at 20 kHz. */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLDOWN;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(GPIOB, &gpio);
    __HAL_RCC_TIM4_CLK_ENABLE();
    TIM4->CR1 = 0U; TIM4->PSC = 0U; TIM4->ARR = 799U; TIM4->CCR1 = 0U; TIM4->CCR2 = 0U;
    TIM4->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE |
                  (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM4->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E; TIM4->EGR = TIM_EGR_UG;
    TIM4->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;

    /* TIM3_CH2 input capture on PA7, 1 MHz counter, overflow interrupt. */
    gpio.Pin = GPIO_PIN_7; gpio.Mode = GPIO_MODE_AF_PP; gpio.Pull = GPIO_PULLDOWN;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH; gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &gpio);
    __HAL_RCC_TIM3_CLK_ENABLE();
    TIM3->CR1 = 0U; TIM3->PSC = 15U; TIM3->ARR = 0xFFFFU;
    TIM3->CCMR1 = (1U << TIM_CCMR1_CC2S_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    TIM3->CCER = TIM_CCER_CC2E; TIM3->DIER = TIM_DIER_CC2IE | TIM_DIER_UIE;
    TIM3->EGR = TIM_EGR_UG; TIM3->SR = 0U; TIM3->CR1 = TIM_CR1_CEN;
    HAL_NVIC_SetPriority(TIM3_IRQn, 5U, 0U); HAL_NVIC_EnableIRQ(TIM3_IRQn);

    /* Hardware quadrature counters: TIM1_CH1/2 on PA8/PA9 and TIM8_CH1/2
     * on PC6/PC7. The MC520 A phase is also split to PA7 for input capture. */
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9; gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP; gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF1_TIM1; HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7; gpio.Alternate = GPIO_AF3_TIM8;
    HAL_GPIO_Init(GPIOC, &gpio);
    __HAL_RCC_TIM1_CLK_ENABLE(); __HAL_RCC_TIM8_CLK_ENABLE();
    TIM1->CR1 = 0U; TIM1->PSC = 0U; TIM1->ARR = 0xFFFFU;
    TIM1->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
                  (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E; TIM1->SMCR = 3U;
    TIM1->EGR = TIM_EGR_UG; TIM1->CNT = 0U; TIM1->CR1 = TIM_CR1_CEN;
    TIM8->CR1 = 0U; TIM8->PSC = 0U; TIM8->ARR = 0xFFFFU;
    TIM8->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
                  (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    TIM8->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E; TIM8->SMCR = 3U;
    TIM8->EGR = TIM_EGR_UG; TIM8->CNT = 0U; TIM8->CR1 = TIM_CR1_CEN;

    /* ADC1_IN0 on PA0, single conversion with EOC interrupt. */
    gpio.Pin = GPIO_PIN_0; gpio.Mode = GPIO_MODE_ANALOG; gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
    __HAL_RCC_ADC1_CLK_ENABLE();
    ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;
    ADC1->CR1 = ADC_CR1_EOCIE; ADC1->CR2 = ADC_CR2_ADON;
    ADC1->SMPR2 = (ADC1->SMPR2 & ~ADC_SMPR2_SMP0) | (7U << ADC_SMPR2_SMP0_Pos);
    ADC1->SQR1 = 0U; ADC1->SQR3 = 0U;
    HAL_NVIC_SetPriority(ADC_IRQn, 6U, 0U); HAL_NVIC_EnableIRQ(ADC_IRQn);
    /* Conversion is started at 1 kHz by App_RunOnce to bound IRQ load. */

    /* OLED private software I2C on adjacent CN8 A2/A3 pins. */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
    gpio.Pin = GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &gpio);
}
