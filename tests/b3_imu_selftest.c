/* Host fault injection for the real IMU sampling state machine. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define B3_CONFIG_H
#define B3_IMU_ADDR 0x68U
#define B3_IMU_HZ 200U
#define B3_GYRO_LPF_CFG 3U
#define B3_ACCEL_LPF_CFG 3U
#define B3_ACCEL_LSB_PER_G 16384.0f
#define B3_GYRO_LSB_PER_DPS 16.4f
#define B3_I2C_IMU ((void *)0)
#define I2C_MEMADD_SIZE_8BIT 1
#define I2C_FLAG_BUSY 1
#define RESET 0
#define HAL_OK 0
#define HAL_BUSY 2
#define I2C1_EV_IRQn 1
#define I2C1_ER_IRQn 2
#define __HAL_RCC_I2C1_FORCE_RESET() ((void)0)
#define __HAL_RCC_I2C1_RELEASE_RESET() ((void)0)
static uint32_t tick;
uint32_t SystemCoreClock=16000000;
static int calls, recoveries, bus_busy, init_result;
static uint16_t address;
#define __HAL_I2C_GET_FLAG(h, f) (bus_busy)
uint32_t HAL_GetTick(void) { return tick; }
void HAL_Delay(uint32_t n) { tick+=n; }
void HAL_NVIC_DisableIRQ(int n) { (void)n; }
void HAL_NVIC_EnableIRQ(int n) { (void)n; }
void HAL_NVIC_ClearPendingIRQ(int n) { (void)n; }
int HAL_I2C_Init(void *h) { (void)h; recoveries++; return init_result; }
int HAL_I2C_DeInit(void *h) { (void)h; return HAL_OK; }
int HAL_I2C_Mem_Write(void *h, uint16_t a, uint8_t r, int m,
                      uint8_t *p, uint16_t n, uint32_t t) {
    (void)h;(void)a;(void)r;(void)m;(void)p;(void)n;(void)t; return HAL_OK;
}
int HAL_I2C_Mem_Read(void *h, uint16_t a, uint8_t r, int m,
                     uint8_t *p, uint16_t n, uint32_t t) {
    (void)h;(void)m;(void)t;
    if(a!=(0x69U<<1)) return HAL_BUSY;
    while(n--) p[n]=0;
    if(r==0x75) p[0]=0x70;
    return HAL_OK;
}
int HAL_I2C_Mem_Read_IT(void *h, uint16_t a, uint8_t r, int m,
                        uint8_t *p, uint16_t n) {
    (void)h;(void)r;(void)m;(void)p;(void)n;
    calls++; address=a; return HAL_OK;
}
#include "../Core/Src/b3_imu.c"
int main(void) {
    int before;
    b3_imu_init();
    assert(b3_imu_stat()->online && b3_imu_stat()->addr==0x69);
    b3_imu_on_timer();
    assert(calls==0); /* No I2C calls inside the timer ISR. */
    b3_imu_poll();
    assert(calls==1 && address==(0x69U<<1));
    b3_imu_on_timer(); b3_imu_poll(); assert(calls==1);
    tick+=200; b3_imu_poll(); assert(recoveries==1 && !s_busy);
    b3_imu_on_timer(); b3_imu_poll(); assert(calls==2);
    b3_imu_on_rx_done();
    bus_busy=1; before=calls;
    b3_imu_on_timer(); b3_imu_poll();
    assert(calls==before); /* Skip HAL's BUSY polling loop entirely. */
    tick+=200; b3_imu_poll();
    before=recoveries;
    for(int i=0;i<100;i++) { b3_imu_on_timer(); b3_imu_poll(); }
    assert(recoveries==before); /* Recovery is rate limited. */
    bus_busy=0; tick+=200; b3_imu_poll();
    b3_imu_on_timer(); b3_imu_poll(); b3_imu_on_rx_done();
    s_hz_cnt=0; s_hz_tick=tick;
    for(int i=0;i<50;i++) { tick+=5; b3_imu_on_rx_done(); }
    assert(b3_imu_stat()->sample_hz==200);
    puts("b3_imu: all regression checks passed");
    return 0;
}
