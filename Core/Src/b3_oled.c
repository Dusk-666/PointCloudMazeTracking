/* ==========================================================================
 * b3_oled.c  --  Block 3 自检页
 *
 * 8 行 x 21 字符, 一屏把这套系统的"体检报告"全放出来:
 *
 *   BLOCK3 SELF-TEST      <- 看到这一行就说明新固件在跑
 *   HT 1024  TC 1024      <- DMA 双缓冲在轮转 (两者应接近)
 *   proc 3.2/50ms         <- 解析耗时 / 半缓冲预算
 *   pts 118  drop 0       <- 每圈点数 / 覆盖次数
 *   lidar 5000/s          <- 雷达点率
 *   imu 200Hz             <- IMU 实测采样率
 *   tx 4960 e0/0          <- 蓝牙字节率 / UART 错误 / I2C 错误
 *   HDG  -92.4 deg        <- 航向角
 * ========================================================================== */
#include "b3_oled.h"

#include <stdio.h>

#include "b3_imu.h"
#include "b3_lidar.h"
#include "b3_link.h"
#include "Oled.h"

#define B3_K4_PORT   GPIOB
#define B3_K4_PIN    GPIO_PIN_13

static uint8_t  s_active = 1U;        /* 默认开机就显示 Block 3 页 */
static uint8_t  s_last_key;
static uint32_t s_last_toggle_ms;

void b3_oled_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    /* K4: 只做输入上拉, 不进 EXTI —— 不碰 Board.c 的中断配置 */
    gpio.Pin  = B3_K4_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(B3_K4_PORT, &gpio);

    s_active = 1U;
    s_last_key = 0U;
    s_last_toggle_ms = 0U;
}

void b3_oled_poll(uint32_t now_ms)
{
    uint8_t pressed = (HAL_GPIO_ReadPin(B3_K4_PORT, B3_K4_PIN) == GPIO_PIN_RESET) ? 1U : 0U;

    /* 上升沿 + 250ms 锁定, 够用的消抖 */
    if ((pressed != 0U) && (s_last_key == 0U) &&
        ((uint32_t)(now_ms - s_last_toggle_ms) > 250U)) {
        s_last_toggle_ms = now_ms;
        s_active = (s_active != 0U) ? 0U : 1U;
    }
    s_last_key = pressed;
}

uint8_t b3_oled_active(void)
{
    return s_active;
}

void b3_oled_draw(void)
{
    char line[24];
    const b3_lidar_stat_t *ls = b3_lidar_stat();
    const b3_imu_stat_t   *im = b3_imu_stat();
    int32_t hdg10 = (int32_t)(b3_imu_heading() * 10.0f);
    int32_t hdg_i = hdg10 / 10;
    int32_t hdg_f = hdg10 % 10;

    if (hdg_f < 0) {
        hdg_f = -hdg_f;
    }

    Oled_Clear();

    (void)snprintf(line, sizeof line, "BLOCK3 SELF-TEST");
    Oled_DrawText(2U, 0U, line);

    (void)snprintf(line, sizeof line, "HT %u  TC %u",
                   (unsigned)ls->ht_cnt, (unsigned)ls->tc_cnt);
    Oled_DrawText(2U, 8U, line);

    (void)snprintf(line, sizeof line, "PROC %lu.%lu/50MS",
                   (unsigned long)(ls->proc_us / 1000U),
                   (unsigned long)((ls->proc_us % 1000U) / 100U));
    Oled_DrawText(2U, 16U, line);

    (void)snprintf(line, sizeof line, "PTS %u  MODE %u",
                   (unsigned)ls->pts_per_rev, (unsigned)ls->mode);
    Oled_DrawText(2U, 24U, line);

    (void)snprintf(line, sizeof line, "RX %lu B/S", (unsigned long)ls->bps);
    Oled_DrawText(2U, 32U, line);

    (void)snprintf(line, sizeof line, "IMU %u HZ", (unsigned)im->sample_hz);
    Oled_DrawText(2U, 40U, line);

    (void)snprintf(line, sizeof line, "TX %u E%u D%u",
                   (unsigned)b3_link_tx_bytes_per_s(),
                   (unsigned)ls->err_cnt,
                   (unsigned)ls->overflow);
    Oled_DrawText(2U, 48U, line);

    (void)snprintf(line, sizeof line, "HDG %ld.%ld DEG",
                   (long)hdg_i, (long)hdg_f);
    Oled_DrawText(2U, 56U, line);

    Oled_RequestRefresh();
}
