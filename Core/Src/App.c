/*
 * Copyright (c) 2021, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "Board.h"
#include <stdint.h>
#include "Encoder.h"
#include "Oled.h"
#include <stdio.h>

/* Block 3 Coding Day: 自检页接管屏幕 (B3_ENABLE=0 时下面两行等于不存在) */
#include "b3_config.h"
#if B3_ENABLE
#include "b3_oled.h"
#endif

#define BUTTON_DEBOUNCE_MS 25U
#define OLED_TRACK_REFRESH_PERIOD_MS 200U
#define OLED_RETRY_PERIOD_MS 1000U
#define SWV_TX_BUFFER_SIZE 256U
#define SWV_TX_BUFFER_MASK (SWV_TX_BUFFER_SIZE - 1U)

static EncoderHandle g_encoder_handle;
static uint8_t g_oled_initialized;
static uint32_t g_last_oled_refresh_tick;
static uint32_t g_last_oled_retry_tick;
static volatile uint8_t g_button_events;
static volatile uint8_t g_task_next_event;
static uint8_t g_selected_task;
static volatile uint16_t g_adc_value;
static volatile uint32_t g_capture_overflows;
static volatile uint32_t g_capture_period_us;
static volatile uint32_t g_capture_high_us;
static volatile uint8_t g_capture_edge_state;
static volatile uint32_t g_capture_last_rise;
static volatile uint8_t g_capture_has_rise;
static volatile uint32_t g_capture_last_edge_tick;
static uint8_t g_motor_direction;
static volatile uint8_t g_swv_tx_buffer[SWV_TX_BUFFER_SIZE];
static volatile uint16_t g_swv_tx_head;
static volatile uint16_t g_swv_tx_tail;

void App_StartADCConversion(void);

static void App_InitSwv(void)
{
    g_swv_tx_head = 0U;
    g_swv_tx_tail = 0U;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    ITM->TCR |= ITM_TCR_ITMENA_Msk | ITM_TCR_SWOENA_Msk;
    ITM->TER |= 1UL;
}

int __io_putchar(int character)
{
    if (((CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk) != 0U) &&
        ((ITM->TCR & ITM_TCR_ITMENA_Msk) != 0U) &&
        ((ITM->TER & 1UL) != 0U)) {
        uint16_t next_head = (uint16_t)((g_swv_tx_head + 1U) & SWV_TX_BUFFER_MASK);
        if (next_head != g_swv_tx_tail) {
            g_swv_tx_buffer[g_swv_tx_head] = (uint8_t)character;
            g_swv_tx_head = next_head;
        }
    }
    return character;
}

static void App_ServiceSwv(void)
{
    uint8_t budget = 8U;

    while ((budget-- > 0U) && (g_swv_tx_tail != g_swv_tx_head) &&
        ((ITM->PORT[0].u32 & 1UL) != 0U)) {
        ITM->PORT[0].u8 = g_swv_tx_buffer[g_swv_tx_tail];
        g_swv_tx_tail = (uint16_t)((g_swv_tx_tail + 1U) & SWV_TX_BUFFER_MASK);
    }
}

static uint32_t App_GetTickMs(void)
{
    return HAL_GetTick();
}

static void App_DelayMs(uint32_t duration_ms)
{
    HAL_Delay(duration_ms);
}

static void App_FormatSignedValue(int32_t value, uint8_t digits, char *text)
{
    uint32_t magnitude;
    uint32_t limit = 1U;
    uint8_t index;

    for (index = 0U; index < digits; index++) {
        limit *= 10U;
    }
    limit -= 1U;
    if (value < 0) {
        magnitude = (uint32_t)(-(value + 1)) + 1U;
        text[0] = '-';
    } else {
        magnitude = (uint32_t)value;
        text[0] = '+';
    }
    if (magnitude > limit) {
        magnitude = limit;
    }
    for (index = digits; index > 0U; index--) {
        text[index] = (char)('0' + (magnitude % 10U));
        magnitude /= 10U;
    }
    text[digits + 1U] = '\0';
}

static void App_FormatUnsignedValue(uint32_t value, uint8_t digits, char *text)
{
    uint8_t index;
    for (index = digits; index > 0U; index--) {
        text[index - 1U] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    text[digits] = '\0';
}

static void App_DrawEncoderStatus(void)
{
#if B3_ENABLE
    /* Block 3 页开着时, 把整个屏幕让给它; 按 K4 可切回原来的 MEMBER 页 */
    if (b3_oled_active() != 0U) {
        b3_oled_draw();
        return;
    }
#endif
    static const char *const titles[4] = {
        "APP LEAD", "BUTTON INT", "PWM TIMER", "ADC SAMPLE"
    };
    static const char *const line_a[4] = {
        "FULL APP DATA", "K1 FWD K2 REV", "TIM4 CH1 PB6", "ADC1 IN0 PA0"
    };
    static const char *const line_b[4] = {
        "MOTOR MONITOR", "PB1 PB15 IRQ", "20KHZ 50US", "ADC INT PWM"
    };
    /* Official member numbers stay 1, 2, 3, 5: Member 4 and 6 were withdrawn. */
    static const uint8_t member_number[4] = { 1U, 2U, 3U, 5U };
    char value[9];
    uint8_t task = g_selected_task;

    Oled_Clear();
    Oled_DrawRect(1U, 1U, 126U, 62U);
    Oled_DrawTextMedium(6U, 2U, "MEMBER");
    App_FormatUnsignedValue((uint32_t)member_number[task], 1U, value);
    Oled_DrawTextMedium(91U, 2U, value);
    Oled_FillRect(8U, 17U, 112U, 1U);
    Oled_DrawText(5U, 19U, titles[task]);
    Oled_DrawText(5U, 29U, line_a[task]);
    Oled_DrawText(5U, 39U, line_b[task]);

    if (task == 0U) {
        uint32_t pwm_percent = ((uint32_t)g_adc_value * 100U) / 4095U;
        App_FormatUnsignedValue(pwm_percent, 3U, value);
        Oled_DrawText(5U, 49U, "PWM PCT"); Oled_DrawText(60U, 49U, value);
    } else if (task == 1U) {
        uint32_t ccr = (g_motor_direction == 1U) ? TIM4->CCR1 :
            ((g_motor_direction == 2U) ? TIM4->CCR2 : 0U);
        Oled_DrawText(5U, 49U, "DIR");
        Oled_DrawText(41U, 49U, (g_motor_direction == 1U) ? "FWD" :
            ((g_motor_direction == 2U) ? "REV" : "STOP"));
        App_FormatUnsignedValue(ccr, 3U, value);
        Oled_DrawText(5U, 57U, "CCR"); Oled_DrawText(65U, 57U, value);
    } else if (task == 2U) {
        uint32_t pwm_percent = ((uint32_t)g_adc_value * 100U) / 4095U;
        uint32_t ccr = (g_motor_direction == 1U) ? TIM4->CCR1 :
            ((g_motor_direction == 2U) ? TIM4->CCR2 : 0U);
        App_FormatUnsignedValue(pwm_percent, 3U, value);
        Oled_DrawText(5U, 49U, "PWM PCT"); Oled_DrawText(60U, 49U, value);
        App_FormatUnsignedValue(ccr, 3U, value);
        Oled_DrawText(5U, 57U, "CCR"); Oled_DrawText(60U, 57U, value);
    } else {
        App_FormatUnsignedValue(g_adc_value, 4U, value);
        Oled_DrawText(5U, 49U, "ADC RAW"); Oled_DrawText(60U, 49U, value);
    }
    Oled_RequestRefresh();
}

void App_Init(void)
{
    Board_SetLed(1U);

    /* The module's onboard reset circuit needs time after power-up. */
    App_DelayMs(100U);
    g_oled_initialized = Oled_Init();
    g_last_oled_retry_tick = App_GetTickMs();

    Encoder_Init(&g_encoder_handle);
    Encoder_Start(&g_encoder_handle);
    g_button_events = 0U;
    g_task_next_event = 0U;
    g_selected_task = 0U;
    g_adc_value = 0U;
    g_capture_overflows = 0U;
    g_capture_period_us = 0U;
    g_capture_high_us = 0U;
    g_capture_edge_state = 0U;
    g_capture_has_rise = 0U;
    g_motor_direction = 0U;
    App_InitSwv();
    g_capture_last_edge_tick = HAL_GetTick();
    g_last_oled_refresh_tick = App_GetTickMs();

    if (g_oled_initialized != 0U) {
        App_DrawEncoderStatus();
    }
}

void App_RunOnce(void)
{
    static uint32_t last_tick;
    static uint32_t last_button_tick;
    static uint32_t last_adc_tick;
    static uint32_t last_task_nav_tick;
    uint32_t now = App_GetTickMs();
    uint8_t buttons = g_button_events;
    uint8_t task_next = g_task_next_event;

    if ((uint32_t)(now - last_adc_tick) >= 1U) {
        last_adc_tick = now;
        App_StartADCConversion();
    }

    if ((buttons != 0U) && ((uint32_t)(now - last_button_tick) >= BUTTON_DEBOUNCE_MS)) {
        last_button_tick = now;
        g_button_events = 0U;
        if ((buttons & 1U) != 0U) g_motor_direction = 1U;
        if ((buttons & 2U) != 0U) g_motor_direction = 2U;
    }
    if ((task_next != 0U) &&
        ((uint32_t)(now - last_task_nav_tick) >= BUTTON_DEBOUNCE_MS)) {
        last_task_nav_tick = now;
        g_task_next_event = 0U;
        g_selected_task = (uint8_t)((g_selected_task + 1U) % 4U);
        App_DrawEncoderStatus();
    }
    /* One bridge input receives PWM at a time, selected by direction buttons. */
    {
        uint32_t pwm = ((uint32_t)g_adc_value * (BOARD_PWM_PERIOD + 1U)) / 4095U;
        /* Keep a measurable PWM on PB6/PB7 while the motor is driven: CCR = 0
         * gives a constant low and CCR > ARR gives a constant high, so the
         * logic analyser would see no edge and could not measure 20 kHz. */
        if (g_motor_direction != 0U) {
            if (pwm == 0U) pwm = 1U;
            else if (pwm > BOARD_PWM_PERIOD) pwm = BOARD_PWM_PERIOD;
        }
        TIM4->CCR1 = 0U;
        TIM4->CCR2 = 0U;
        if (g_motor_direction == 1U) TIM4->CCR1 = pwm;
        else if (g_motor_direction == 2U) TIM4->CCR2 = pwm;
    }

    if ((uint32_t)(now - last_tick) >= ENCODER_NOMINAL_SAMPLE_PERIOD_MS) {
        uint32_t elapsed = now - last_tick;
        last_tick = now;
        Encoder_Update(&g_encoder_handle, elapsed);
    }
    {
        static uint32_t last_swv_tick;
        if ((uint32_t)(now - last_swv_tick) >= 200U) {
            uint32_t period = g_capture_period_us;
            uint32_t frequency_hz = (period != 0U) ? (1000000U / period) : 0U;
            uint32_t duty = (period != 0U) ?
                (uint32_t)(((uint64_t)g_capture_high_us * 100U) / period) : 0U;
            uint32_t rpm = (frequency_hz * 60U) / 330U;
            uint32_t min_rpm = 1U;
            uint32_t pwm = ((uint32_t)g_adc_value * (BOARD_PWM_PERIOD + 1U)) / 4095U;
            last_swv_tick = now;
            printf("ENC,L=%ld,R=%ld,PERIOD_US=%lu,FREQ_HZ=%lu,DUTY_PCT=%lu,RPM=%lu,MIN_RPM=%lu,ADC=%u,PWM=%lu\r\n",
                (long)Encoder_GetLeftCount(&g_encoder_handle),
                (long)Encoder_GetRightCount(&g_encoder_handle),
                (unsigned long)period, (unsigned long)frequency_hz,
                (unsigned long)duty, (unsigned long)rpm,
                (unsigned long)min_rpm,
                (unsigned int)g_adc_value, (unsigned long)pwm);
        }
    }
    if (g_oled_initialized != 0U &&
        (uint32_t)(now - g_last_oled_refresh_tick) >= OLED_TRACK_REFRESH_PERIOD_MS) {
        g_last_oled_refresh_tick = now;
        App_DrawEncoderStatus();
    }
    App_ServiceSwv();
    if ((g_oled_initialized == 0U) &&
        ((uint32_t)(now - g_last_oled_retry_tick) >= OLED_RETRY_PERIOD_MS)) {
        g_last_oled_retry_tick = now;
        g_oled_initialized = Oled_Init();
        if (g_oled_initialized != 0U) {
            g_last_oled_refresh_tick = now;
            App_DrawEncoderStatus();
        }
    }
    if (g_oled_initialized != 0U) {
        OledServiceResult result = Oled_Service();
        if (result == OLED_SERVICE_FAILED) {
            g_oled_initialized = 0U;
            g_last_oled_retry_tick = now;
        }
    }
    if ((uint32_t)(now - g_capture_last_edge_tick) > 1000U) {
        uint32_t interrupt_state = __get_PRIMASK();
        __disable_irq();
        /* Clear the stale display, but keep the rising-edge epoch and polarity
         * state so periods longer than one second remain measurable. */
        g_capture_period_us = 0U;
        g_capture_high_us = 0U;
        __set_PRIMASK(interrupt_state);
    }
}

void App_ButtonExti(uint16_t gpio_pin)
{
    if (gpio_pin == GPIO_PIN_1) g_button_events |= 1U;
    if (gpio_pin == GPIO_PIN_15) g_button_events |= 2U;
    if (gpio_pin == GPIO_PIN_14) g_task_next_event = 1U;
}

void App_ADCCompleteIRQ(uint16_t value)
{
    g_adc_value = value;
}

void App_StartADCConversion(void)
{
    if ((ADC1->SR & ADC_SR_EOC) == 0U) {
        ADC1->CR2 |= ADC_CR2_SWSTART;
    }
}

void App_TIM3CaptureIRQ(void)
{
    uint32_t status = TIM3->SR;
    uint8_t update_pending = ((status & TIM_SR_UIF) != 0U) ? 1U : 0U;
    if ((status & TIM_SR_CC2IF) != 0U) {
        uint32_t capture = TIM3->CCR2;
        uint32_t epoch = g_capture_overflows;
        if ((update_pending != 0U) && (capture < 0x8000U)) epoch++;
        uint32_t timestamp = epoch * 65536UL + capture;
        g_capture_last_edge_tick = HAL_GetTick();
        TIM3->SR &= ~TIM_SR_CC2IF;
        if (g_capture_edge_state == 0U) {
            if (g_capture_has_rise != 0U) g_capture_period_us = timestamp - g_capture_last_rise;
            g_capture_last_rise = timestamp;
            g_capture_has_rise = 1U;
            TIM3->CCER |= TIM_CCER_CC2P;
            g_capture_edge_state = 1U;
        } else {
            g_capture_high_us = timestamp - g_capture_last_rise;
            TIM3->CCER &= ~TIM_CCER_CC2P;
            g_capture_edge_state = 0U;
        }
    }
    if (update_pending != 0U) {
        TIM3->SR &= ~TIM_SR_UIF;
        g_capture_overflows++;
    }
}
