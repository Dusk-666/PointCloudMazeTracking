/* ==========================================================================
 * b3_hw.c  --  Block 3 需要的外设初始化 (寄存器级 + HAL 句柄)
 *
 * 本工程原本只用寄存器级初始化(Board.c), hal_conf 里没有开 UART/I2C/TIM 模块。
 * 为了满足作业要求(必须用 HAL_xxx_DMA 和 HAL 回调), 这里补上:
 *
 *   USART3  PC10(TX)/PC11(RX) AF7   460800   C1 雷达   + DMA1_Stream1_Ch4 (Circular RX)
 *   USART2  PA2(TX)/PA3(RX)   AF7   115200   HC-04     + DMA1_Stream6_Ch4 (Normal TX)
 *   I2C1    PB8(SCL)/PB9(SDA) AF4   400kHz   MPU6500  (中断方式)
 *   TIM7    200Hz 更新中断                    IMU 采样节拍
 *
 * 注意: PA2/PA3 在 NUCLEO 上经 SB13/SB14 连到 ST-Link VCP。这里只把 PA2 当 TX 用
 *       (ST-Link 端只是监听), C1 的 RX 放在 PC11, 避开 ST-Link 的 TX 驱动冲突。
 * ========================================================================== */
#include "b3_hw.h"

UART_HandleTypeDef b3_huart_lidar;
UART_HandleTypeDef b3_huart_bt;
I2C_HandleTypeDef  b3_hi2c_imu;
TIM_HandleTypeDef  b3_htim_imu;

DMA_HandleTypeDef  b3_hdma_lidar_rx;
DMA_HandleTypeDef  b3_hdma_bt_tx;

/* ------------------------------------------------------------------ */
static void b3_gpio_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* USART3: PC10 TX, PC11 RX */
    gpio.Pin       = GPIO_PIN_10 | GPIO_PIN_11;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOC, &gpio);

    /* USART2: PA2 TX, PA3 RX */
    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* I2C1: PB8 SCL, PB9 SDA */
    gpio.Pin       = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode      = GPIO_MODE_AF_OD;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);
}

/* ------------------------------------------------------------------ */
static void b3_dma_init(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();

    /* 雷达 RX: 循环模式, 交给 HAL_UART_Receive_DMA */
    b3_hdma_lidar_rx.Instance                 = DMA1_Stream1;
    b3_hdma_lidar_rx.Init.Channel             = DMA_CHANNEL_4;
    b3_hdma_lidar_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
    b3_hdma_lidar_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
    b3_hdma_lidar_rx.Init.MemInc              = DMA_MINC_ENABLE;
    b3_hdma_lidar_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    b3_hdma_lidar_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
    b3_hdma_lidar_rx.Init.Mode                = DMA_CIRCULAR;
    b3_hdma_lidar_rx.Init.Priority            = DMA_PRIORITY_HIGH;
    b3_hdma_lidar_rx.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
    (void)HAL_DMA_Init(&b3_hdma_lidar_rx);

    /* 蓝牙 TX: 普通模式, 每帧启动一次 */
    b3_hdma_bt_tx.Instance                 = DMA1_Stream6;
    b3_hdma_bt_tx.Init.Channel             = DMA_CHANNEL_4;
    b3_hdma_bt_tx.Init.Direction           = DMA_MEMORY_TO_PERIPH;
    b3_hdma_bt_tx.Init.PeriphInc           = DMA_PINC_DISABLE;
    b3_hdma_bt_tx.Init.MemInc              = DMA_MINC_ENABLE;
    b3_hdma_bt_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    b3_hdma_bt_tx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
    b3_hdma_bt_tx.Init.Mode                = DMA_NORMAL;
    b3_hdma_bt_tx.Init.Priority            = DMA_PRIORITY_MEDIUM;
    b3_hdma_bt_tx.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
    (void)HAL_DMA_Init(&b3_hdma_bt_tx);

    __HAL_LINKDMA(&b3_huart_lidar, hdmarx, b3_hdma_lidar_rx);
    __HAL_LINKDMA(&b3_huart_bt,    hdmatx, b3_hdma_bt_tx);
}

/* ------------------------------------------------------------------ */
static void b3_uart_init(UART_HandleTypeDef *h, USART_TypeDef *inst, uint32_t baud)
{
    h->Instance          = inst;
    h->Init.BaudRate     = baud;
    h->Init.WordLength   = UART_WORDLENGTH_8B;
    h->Init.StopBits     = UART_STOPBITS_1;
    h->Init.Parity       = UART_PARITY_NONE;
    h->Init.Mode         = UART_MODE_TX_RX;
    h->Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    h->Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(h);
}

static void b3_i2c_init(void)
{
    b3_hi2c_imu.Instance             = I2C1;
    b3_hi2c_imu.Init.ClockSpeed      = 400000U;
    b3_hi2c_imu.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    b3_hi2c_imu.Init.OwnAddress1     = 0U;
    b3_hi2c_imu.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    b3_hi2c_imu.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    b3_hi2c_imu.Init.OwnAddress2     = 0U;
    b3_hi2c_imu.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    b3_hi2c_imu.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    (void)HAL_I2C_Init(&b3_hi2c_imu);
}

static void b3_tim_init(void)
{
    TIM_ClockConfigTypeDef clk = {0};

    b3_htim_imu.Instance               = TIM7;
    b3_htim_imu.Init.Prescaler         = 15U;      /* 16MHz / 16 = 1MHz */
    b3_htim_imu.Init.CounterMode       = TIM_COUNTERMODE_UP;
    b3_htim_imu.Init.Period            = 4999U;    /* 1MHz / 5000 = 200Hz */
    b3_htim_imu.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    b3_htim_imu.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    (void)HAL_TIM_Base_Init(&b3_htim_imu);

    clk.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    (void)HAL_TIM_ConfigClockSource(&b3_htim_imu, &clk);
}

/* ------------------------------------------------------------------ */
void b3_hw_init(void)
{
    b3_gpio_init();

    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();
    __HAL_RCC_TIM7_CLK_ENABLE();

    b3_dma_init();

    b3_uart_init(&b3_huart_lidar, USART3, B3_C1_BAUD);
    b3_uart_init(&b3_huart_bt,    USART2, B3_BT_BAUD);
    b3_i2c_init();
    b3_tim_init();

    HAL_NVIC_SetPriority(USART3_IRQn,      5U, 0U);
    HAL_NVIC_EnableIRQ(USART3_IRQn);
    HAL_NVIC_SetPriority(USART2_IRQn,      6U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);
    HAL_NVIC_SetPriority(I2C1_EV_IRQn,     6U, 0U);
    HAL_NVIC_EnableIRQ(I2C1_EV_IRQn);
    HAL_NVIC_SetPriority(I2C1_ER_IRQn,     6U, 0U);
    HAL_NVIC_EnableIRQ(I2C1_ER_IRQn);
    HAL_NVIC_SetPriority(TIM7_IRQn,        6U, 0U);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
}

/* ------------------------------------------------------------------ */
/* 本工程 stm32f4xx_it.c 里没有这些向量, 集中放在这里                   */
void USART3_IRQHandler(void)
{
    HAL_UART_IRQHandler(&b3_huart_lidar);
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&b3_huart_bt);
}

void DMA1_Stream1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&b3_hdma_lidar_rx);
}

void DMA1_Stream6_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&b3_hdma_bt_tx);
}

void I2C1_EV_IRQHandler(void)
{
    HAL_I2C_EV_IRQHandler(&b3_hi2c_imu);
}

void I2C1_ER_IRQHandler(void)
{
    HAL_I2C_ER_IRQHandler(&b3_hi2c_imu);
}

void TIM7_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&b3_htim_imu);
}
