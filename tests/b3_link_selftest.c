/* Host regression test: compile with gcc -ICore/Inc tests/b3_link_selftest.c. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef struct { int unused; } UART_HandleTypeDef;
#define B3_CONFIG_H
#define B3_POINTS_PER_FRAME 120U
#define B3_FRAME_PERIOD_MS 100U
#include "../Core/Inc/b3_imu.h"
#include "../Core/Inc/b3_link.h"
#define B3_UART_BT ((void *)0)
#define HAL_OK 0
#define HAL_BUSY 2
static uint32_t tick;
static int hal_busy, aborts, starts, abort_result;
static uint8_t *dma_ptr;
static uint16_t dma_len;
uint32_t HAL_GetTick(void) { return tick; }
int HAL_UART_AbortTransmit(void *h) {
    (void)h; aborts++;
    if (abort_result == HAL_OK) hal_busy=0;
    return abort_result;
}
int HAL_UART_Transmit_DMA(void *h, uint8_t *p, uint16_t n) {
    (void)h;
    if (hal_busy) return HAL_BUSY;
    hal_busy=1; starts++; dma_ptr=p; dma_len=n; return HAL_OK;
}
static b3_lidar_stat_t lidar;
static b3_imu_stat_t imu;
const b3_lidar_stat_t *b3_lidar_stat(void) { return &lidar; }
const b3_imu_stat_t *b3_imu_stat(void) { return &imu; }
float b3_imu_heading(void) { return 0; }
int b3_lidar_take_frame(b3_point_t *p, uint16_t *n) { (void)p; (void)n; return 0; }
#include "../Core/Src/b3_link.c"
static void reset(void) {
    tick=10; hal_busy=0; aborts=0; starts=0; abort_result=HAL_OK;
    b3_link_init();
}
static void done(void) { hal_busy=0; b3_link_on_tx_done(); }
int main(void) {
    uint8_t snapshot[B3_FRAME_MAX];
    reset();
    b3_link_send_text("A"); b3_link_poll();
    b3_link_send_text("B");
    tick=200; b3_link_poll();
    assert(aborts==1 && starts==2);
    done();
    reset();
    b3_link_on_tick(1000); b3_link_poll();
    assert(dma_ptr[2]==1 && b3_link_dropped()==0);
    done(); b3_link_poll();
    assert(dma_ptr[2]==2);
    done();
    reset();
    b3_link_send_text("A"); b3_link_poll();
    memcpy(snapshot,dma_ptr,dma_len);
    b3_link_send_text("B"); b3_link_send_text("C");
    b3_link_send_text("D"); b3_link_send_text("overflow");
    assert(memcmp(snapshot,dma_ptr,dma_len)==0);
    assert(b3_link_dropped()>0);
    done();
    reset();
    b3_link_send_text("A"); b3_link_poll(); b3_link_send_text("B");
    abort_result=HAL_BUSY; tick=200; b3_link_poll();
    assert(starts==1);
    b3_link_poll(); assert(aborts==1); /* Failed abort must not spin. */
    abort_result=HAL_OK; tick=400; b3_link_poll();
    assert(starts==2);
    done();
    reset();
    b3_link_send_text("A"); b3_link_poll(); b3_link_on_error();
    b3_link_send_text("B"); b3_link_poll();
    assert(aborts==1 && starts==2);
    puts("b3_link: all regression checks passed");
    return 0;
}
