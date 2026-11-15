/* ==========================================================================
 * b3_imu.h  --  MPU6500: 定时器触发 + I2C 中断读取 + 零偏补偿 + 航向角
 * ========================================================================== */
#ifndef B3_IMU_H
#define B3_IMU_H

#include <stdint.h>
#include "b3_config.h"

typedef struct {
    float ax, ay, az;          /* g   */
    float gx, gy, gz;          /* dps */
    float temp_c;
} b3_imu_sample_t;

typedef struct {
    uint16_t sample_hz;        /* 实测采样率 */
    uint16_t ok_cnt;           /* 成功读取次数 (低 16 位) */
    uint16_t err_cnt;          /* I2C 错误次数 */
    uint16_t bias_dps_x10;     /* 陀螺 Z 零偏, 0.1dps */
    uint8_t  who_am_i;
    uint8_t  online;
    uint8_t  addr;             /* 实际使用的 I2C 地址 (0x68 / 0x69) */
} b3_imu_stat_t;

void  b3_imu_init(void);                    /* 初始化 + 静止零偏标定 (会阻塞约 0.5s) */
void  b3_imu_on_timer(void);                /* HAL_TIM_PeriodElapsedCallback 里调用 */
void  b3_imu_on_rx_done(void);              /* HAL_I2C_MemRxCpltCallback 里调用 */
void  b3_imu_on_error(void);                /* I2C 错误回调 */
void  b3_imu_poll(void);                   /* 主循环: 需要时复位总线 */                /* HAL_I2C_ErrorCallback 里调用 */

float b3_imu_heading(void);                 /* 相对航向角, 度, 逆时针为正 */
void  b3_imu_zero_heading(void);
void  b3_imu_get_sample(b3_imu_sample_t *out);
const b3_imu_stat_t *b3_imu_stat(void);

#endif /* B3_IMU_H */
