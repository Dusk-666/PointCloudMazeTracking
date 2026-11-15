/* ==========================================================================
 * b3_app.c  --  把所有模块接起来 + 集中放 HAL 回调
 *
 * 接进 CubeIDE 工程只需三步:
 *   1) 把 b3_*.c/h 拷到 Core/Src 与 Core/Inc
 *   2) main() 里: b3_app_init();  然后 while(1) { b3_app_loop(); }
 *   3) 如果工程里已经有同名 HAL 回调, 把这里的函数体搬进去即可
 * ========================================================================== */
#include "b3_app.h"

#include <stdio.h>

#include "b3_imu.h"
#include "b3_lidar.h"
#include "b3_link.h"
#include "b3_oled.h"

#if (B3_BT_BAUD_SWEEP != 0)
/* ---------------- 临时诊断: 波特率扫描 ----------------
 * 每 2 秒换一档, 发 (i+1) 个 0x55 ('U')。
 * PC 端数收到几个连续的 'U', 就知道第几档匹配:
 *   1 个 = 4800, 2 个 = 7200, 3 个 = 9600, 4 个 = 14400,
 *   5 个 = 19200, 6 个 = 38400, 7 个 = 57600, 8 个 = 115200
 * 测完把 B3_BT_BAUD_SWEEP 改回 0。 */
static const uint32_t s_baud_list[] = {
    4800U, 7200U, 9600U, 14400U, 19200U, 38400U, 57600U, 115200U
};
static uint8_t  s_baud_i  = 0U;
static uint32_t s_baud_ms = 0U;

static void b3_baud_sweep(uint32_t now)
{
    if ((uint32_t)(now - s_baud_ms) < 2000U) {
        return;
    }
    s_baud_ms = now;
    s_baud_i  = (uint8_t)((s_baud_i + 1U) % (sizeof(s_baud_list) / sizeof(s_baud_list[0])));
    {
        uint32_t b = s_baud_list[s_baud_i];
        uint8_t  buf[10];
        uint8_t  k;

        /* 直接改 BRR: 16 倍过采样下 BRR = fCK / baud */
        USART2->BRR = (uint32_t)((16000000UL + (b / 2U)) / b);
        for (k = 0U; k <= s_baud_i; k++) {
            buf[k] = 0x55U;
        }
        (void)HAL_UART_Transmit(B3_UART_BT, buf, (uint16_t)(s_baud_i + 1U), 100U);
    }
}
#endif

void b3_app_init(void)
{
    char msg[96];

    b3_link_init();
    b3_lidar_init();                       /* 发扫描命令 + 启动循环 DMA */
    b3_imu_init();                         /* 含约 0.5s 静止零偏标定 */
    b3_oled_init();                        /* K4(PB13) 切页, 默认显示 B3 页 */
    (void)HAL_TIM_Base_Start_IT(B3_TIM_IMU);

    /* 开机自检信息直接发到 PC: 没有调试器也能确认传感器状态 */
    (void)snprintf(msg, sizeof msg,
                   "B3 ready | who=0x%02X addr=0x%02X online=%u | sync=%u bins=%u half=%u | imu=%uHz",
                   b3_imu_stat()->who_am_i, b3_imu_stat()->addr, b3_imu_stat()->online,
                   (unsigned)B3_LIDAR_HAS_SYNC, (unsigned)B3_LIDAR_BINS,
                   (unsigned)B3_LIDAR_HALF, (unsigned)B3_IMU_HZ);
    b3_link_send_text(msg);
}

void b3_app_loop(void)
{
    static uint8_t reported_mode = 0xFFU;
    const b3_lidar_stat_t *ls;
    uint32_t now = HAL_GetTick();

    b3_lidar_poll();                       /* 处理就绪的半缓冲 */
    b3_imu_poll();                         /* 需要时复位 I2C 总线 */
    b3_oled_poll(now);                     /* K4 切页 */

    /* 解码模式变了就通知 PC, 免得猜"为什么没点" */
    ls = b3_lidar_stat();
    if (ls->mode != reported_mode) {
        reported_mode = ls->mode;
        b3_link_send_text(ls->mode ? "lidar: fallback to 5-byte stride (no AA55 seen)"
                                   : "lidar: synced on AA55 (7-byte node)");
    }

#if (B3_BT_BAUD_SWEEP != 0)
    b3_baud_sweep(now);                    /* 诊断模式: 不发正常遥测 */
#else
    b3_link_on_tick(now);                  /* 到 100ms 就组帧 */
    b3_link_poll();                        /* 启动下一笔 DMA 发送 */
#endif
}

/* ---------------- HAL 回调 ---------------- */
void HAL_UART_RxHalfCpltCallback(UART_HandleTypeDef *huart)
{
    b3_lidar_on_half(huart);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    b3_lidar_on_complete(huart);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == B3_UART_BT) {
        b3_link_on_tx_done();
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == B3_UART_LIDAR) {
        b3_lidar_on_error(huart);
    } else if (huart == B3_UART_BT) {
        b3_link_on_error();
    }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == B3_TIM_IMU) {
        b3_imu_on_timer();                 /* 只置标志, I2C 由主循环启动 */
    }
}

void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == B3_I2C_IMU) {
        b3_imu_on_rx_done();
    }
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == B3_I2C_IMU) {
        b3_imu_on_error();
    }
}
