#ifndef B3_HW_H
#define B3_HW_H

#include "b3_config.h"

/* 外设句柄 (定义在 b3_hw.c, 由 b3_config.h 以 extern 引用) */
extern UART_HandleTypeDef b3_huart_lidar;
extern UART_HandleTypeDef b3_huart_bt;
extern I2C_HandleTypeDef  b3_hi2c_imu;
extern TIM_HandleTypeDef  b3_htim_imu;
extern DMA_HandleTypeDef  b3_hdma_lidar_rx;
extern DMA_HandleTypeDef  b3_hdma_bt_tx;

void b3_hw_init(void);

#endif /* B3_HW_H */
