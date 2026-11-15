#ifndef OLED_H
#define OLED_H

#include <stdint.h>

#define OLED_I2C_ADDRESS                             0x3CU

typedef enum {
    OLED_SERVICE_IDLE = 0,
    OLED_SERVICE_IN_PROGRESS,
    OLED_SERVICE_COMPLETE,
    OLED_SERVICE_FAILED
} OledServiceResult;

uint8_t Oled_Init(void);
void Oled_DrawTestPattern(void);
void Oled_Clear(void);
void Oled_DrawText(uint8_t x, uint8_t y, const char *text);
void Oled_DrawTextMedium(uint8_t x, uint8_t y, const char *text);
void Oled_DrawTextLarge(uint8_t x, uint8_t y, const char *text);
void Oled_DrawRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height);
void Oled_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height);
void Oled_InvertRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height);

/* Drawing functions write the back buffer. This queues its latest contents. */
void Oled_RequestRefresh(void);
OledServiceResult Oled_Service(void);
uint8_t Oled_IsBusy(void);
uint8_t Oled_HasError(void);

/* Blocking compatibility function for bring-up tests only. Do not use at run time. */
uint8_t Oled_Refresh(void);

#endif
