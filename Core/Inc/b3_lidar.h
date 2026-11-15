/* ==========================================================================
 * b3_lidar.h  --  RPLIDAR C1: UART + 循环 DMA + HT/TC + Standard Scan 解码
 * ========================================================================== */
#ifndef B3_LIDAR_H
#define B3_LIDAR_H

#include <stdint.h>
#include "b3_config.h"

typedef struct {
    uint16_t angle_cdeg;      /* 0..35999 */
    uint16_t dist_mm;
} b3_point_t;

typedef struct {
    uint16_t ht_cnt;          /* 半传输中断次数 */
    uint16_t tc_cnt;          /* 传输完成中断次数 */
    uint16_t proc_us;         /* 最近一次解析耗时 (us) */
    uint16_t pts_per_rev;     /* 上一圈有效点数 */
    uint16_t overflow;        /* 处理不及时(缓冲被覆盖)计数 */
    uint32_t err_cnt;         /* UART 错误计数 */
    uint32_t bytes;           /* 累计收到字节 */
    uint32_t pts_total;       /* 累计有效点数 */
    uint32_t bps;             /* 实测接收字节率, 每秒更新 */
    uint8_t  mode;            /* 0=同步头模式(7B/点) 1=定长模式(5B/点, 自动回退) */
} b3_lidar_stat_t;

/* 初始化: 打开 DWT 计时, 发 SCAN 命令, 启动循环 DMA */
void b3_lidar_init(void);

/* 主循环反复调用: 处理已就绪的半缓冲 */
void b3_lidar_poll(void);

/* 取一整圈抽稀后的点(会有则返回 1) */
int b3_lidar_take_frame(b3_point_t *out, uint16_t *n);

/* 以下三个在对应 HAL 回调里调用 */
void b3_lidar_on_half(UART_HandleTypeDef *huart);       /* HAL_UART_RxHalfCpltCallback */
void b3_lidar_on_complete(UART_HandleTypeDef *huart);   /* HAL_UART_RxCpltCallback   */
void b3_lidar_on_error(UART_HandleTypeDef *huart);      /* HAL_UART_ErrorCallback    */

const b3_lidar_stat_t *b3_lidar_stat(void);

#endif /* B3_LIDAR_H */
