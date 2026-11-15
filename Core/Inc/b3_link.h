/* ==========================================================================
 * b3_link.h  --  遥测组帧 + UART DMA 发送 (HC-04)
 *
 * 帧: AA 55 | type | seq | len(2) | payload | crc16(2)
 *   0x01 POSE   10Hz, 航向角 + 一圈点云
 *   0x02 STATS  1Hz, 各项实测指标(HT/TC 计数、采样率、错误计数)
 * ========================================================================== */
#ifndef B3_LINK_H
#define B3_LINK_H

#include <stdint.h>
#include "b3_config.h"
#include "b3_lidar.h"

#define B3_FRAME_MAX   (16U + 4U * B3_POINTS_PER_FRAME)

void b3_link_init(void);

/* 主循环调用: 到点就组帧并排队; 同时尝试启动 DMA 发送 */
void b3_link_on_tick(uint32_t now_ms);
void b3_link_poll(void);

/* HAL 回调 */
void b3_link_on_tx_done(void);
void b3_link_on_error(void);

/* 调试字符串帧 (type 0x03), PC 端会打印成 [stm32] ... */
void b3_link_send_text(const char *s);

uint16_t b3_link_tx_bytes_per_s(void);
uint16_t b3_link_pps(void);              /* 实测点率, 每秒更新一次 */
uint16_t b3_link_tx_fail(void);          /* HAL 拒绝启动发送的次数 */
uint16_t b3_link_tx_done(void);          /* DMA 传输完成次数 */
uint8_t  b3_link_dropped(void);

#endif /* B3_LINK_H */
