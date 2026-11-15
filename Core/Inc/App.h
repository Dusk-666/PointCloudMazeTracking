#ifndef APP_H
#define APP_H

#include <stdint.h>

void App_Init(void);
void App_RunOnce(void);
void App_ButtonExti(uint16_t gpio_pin);
void App_TIM3CaptureIRQ(void);
void App_ADCCompleteIRQ(uint16_t value);
void App_StartADCConversion(void);

#endif
