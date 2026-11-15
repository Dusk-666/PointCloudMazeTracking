/* ==========================================================================
 * b3_oled.h  --  Block 3 自检页 (OCM12864, 128x64, 6x8 字符)
 *
 * 设计原则:
 *   - 不碰原来的 4 个 MEMBER 页; 只是"接管屏幕"这一件事
 *   - App.c 里只加一个 6 行的分支:  active() 为真就画 B3 页并 return
 *   - 用 K4 (PB13) 切换: 默认开 (开机就显示 B3), 按一下回到原来的 MEMBER 页
 * ========================================================================== */
#ifndef B3_OLED_H
#define B3_OLED_H

#include <stdint.h>
#include "b3_config.h"

void    b3_oled_init(void);              /* 配置 PB13 为输入 (不动 EXTI) */
void    b3_oled_poll(uint32_t now_ms);   /* 主循环调用: 按键消抖 + 切页 */
uint8_t b3_oled_active(void);            /* 1 = 现在由 Block 3 画屏 */
void    b3_oled_draw(void);              /* 画一帧 */

#endif /* B3_OLED_H */
