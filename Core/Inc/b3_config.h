/* ==========================================================================
 * b3_config.h  --  Block 3 Coding Day 全部可调参数(只改这里)
 *
 * 需要改的只有:
 *   1) 四个 extern 句柄的名字 (换成你工程里的)
 *   2) B3_C1_BAUD / B3_BT_BAUD 两个波特率
 *   3) B3_ENABLE 总开关
 * ========================================================================== */
#ifndef B3_CONFIG_H
#define B3_CONFIG_H

#include "main.h"          /* 里面已经有 stm32fxxx_hal.h */

/* ---------- 总开关: 0 = 完全回到原工程行为 ---------- */
#ifndef B3_ENABLE
#define B3_ENABLE 1
#endif

/* ---------- 外设句柄: 定义在 b3_hw.c ---------- */
extern UART_HandleTypeDef b3_huart_lidar;   /* C1      USART3  PC10/PC11 */
extern UART_HandleTypeDef b3_huart_bt;      /* HC-04   USART2  PA2/PA3   */
extern I2C_HandleTypeDef  b3_hi2c_imu;      /* MPU6500 I2C1    PB8/PB9   */
extern TIM_HandleTypeDef  b3_htim_imu;      /* 采样节拍 TIM7   200Hz     */

#define B3_UART_LIDAR  (&b3_huart_lidar)
#define B3_UART_BT     (&b3_huart_bt)
#define B3_I2C_IMU     (&b3_hi2c_imu)
#define B3_TIM_IMU     (&b3_htim_imu)

/* ---------- 雷达 ---------- */
#define B3_C1_BAUD            460800U   /* C1 默认 460800; 115200 带宽不够 */
#define B3_LIDAR_HAS_SYNC     0U        /* 节点带 AA55 同步头=1 (7B/点), 不带=0 */
#define B3_LIDAR_HALF         1250U     /* 半缓冲字节数 = 数据率 * 处理周期 */
#define B3_LIDAR_DMA_SIZE     (2U * B3_LIDAR_HALF)
#define B3_LIDAR_BINS         120U      /* 每圈抽稀成几个点 -> 决定蓝牙带宽 */
#define B3_LIDAR_MAX_MM       12000U
#define B3_LIDAR_MIN_MM       30U     /* 最小有效距离 */
#define B3_POINTS_PER_FRAME   B3_LIDAR_BINS

/* 雷达装车后的朝向修正 (在固件里做, PC 端就不用带参数了)
 *   0° 对准车头: 先量出雷达 0° 相对车头差多少度
 *   B3_LIDAR_MOUNT_OFFSET = 那个差值 (正值逆时针)
 *   B3_LIDAR_MIRROR = 1 当"前后对了但左右反"时打开 */
#define B3_LIDAR_MOUNT_OFFSET 180
#define B3_LIDAR_MIRROR       1

/* ---------- IMU ---------- */
#define B3_IMU_HZ             200U      /* 定时器采样频率 */
#define B3_IMU_ADDR           0x68U     /* AD0=0; AD0=1 时程序会自动试 0x69 */
#define B3_ACCEL_LSB_PER_G    16384.0f  /* +-2g  */
#define B3_GYRO_LSB_PER_DPS   16.4f     /* +-2000dps */
#define B3_GYRO_LPF_CFG       0x03U     /* 42Hz */
#define B3_ACCEL_LPF_CFG      0x03U     /* 41Hz (仅 MPU6500 有, 0x1D) */

/* ---------- 蓝牙 ---------- */
#define B3_BT_BAUD_SWEEP      1       /* 1=波特率扫描诊断模式, 测完改回 0 */
#define B3_BT_BAUD            9600U     /* HC-04 实测为 9600 定参模块 */

/* ---------- 遥测 ---------- */
#define B3_FRAME_PERIOD_MS    500U      /* POSE 帧周期 = 2Hz (9600 带宽限制) */

#endif /* B3_CONFIG_H */
