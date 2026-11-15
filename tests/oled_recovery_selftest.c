/* Host model of SSD1306 ACKs, a disconnected panel and a stuck SCL line. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define BOARD_H
#define GPIOA ((void *)1)
#define GPIOB ((void *)2)
#define GPIO_PIN_0 1U
#define GPIO_PIN_4 16U
#define GPIO_PIN_SET 1
#define GPIO_PIN_RESET 0
static uint32_t micros;
static int scl=1, sda=1, clocks, connected=1, stuck_scl;
uint32_t Board_Micros(void) { return micros++; }
void Board_DelayMicros(uint32_t n) { micros+=n; }
void HAL_GPIO_WritePin(void *port, uint16_t pin, int high) {
    (void)pin;
    if(port==GPIOA) {
        if(high && !scl) clocks++;
        scl=high;
    } else {
        if(scl && sda && !high) clocks=0; /* START */
        sda=high;
    }
}
int HAL_GPIO_ReadPin(void *port, uint16_t pin) {
    (void)pin;
    if(port==GPIOA) return stuck_scl ? 0 : scl;
    if(!sda) return 0;
    return connected && clocks>0 && clocks%9==0 ? 0 : 1;
}
#include "../Core/Src/Oled.c"
static void finish_frame(void) {
    for(int i=0;i<1000 && Oled_IsBusy();i++) {
        assert(Oled_Service()!=OLED_SERVICE_FAILED);
    }
    assert(!Oled_IsBusy());
}
int main(void) {
    uint32_t start;
    assert(Oled_Init());
    Oled_Clear(); Oled_RequestRefresh(); finish_frame();
    connected=0; Oled_RequestRefresh();
    assert(Oled_Service()==OLED_SERVICE_FAILED && Oled_HasError());
    assert(!Oled_Init());
    connected=1;
    assert(Oled_Init() && !Oled_HasError());
    Oled_RequestRefresh(); finish_frame();
    stuck_scl=1; Oled_RequestRefresh(); start=micros;
    assert(Oled_Service()==OLED_SERVICE_FAILED);
    assert(micros-start<1000); /* Stuck clock must return, not hang the loop. */
    stuck_scl=0;
    assert(Oled_Init()); Oled_RequestRefresh(); finish_frame();
    puts("oled: disconnect, timeout and reinitialization checks passed");
    return 0;
}
