/* ==========================================================================
 * b3_imu.c  --  MPU6500 驱动 + 非阻塞采样 + 航向角估算
 *
 * 时序:
 *   TIM 更新中断(200Hz) -> b3_imu_on_timer() -> HAL_I2C_Mem_Read_IT(0x3B, 14B)
 *   I2C 完成中断        -> b3_imu_on_rx_done() -> 换算 + 去零偏 + 积分航向角
 *   除 init 里的零偏标定外, 全程不阻塞主循环
 * ========================================================================== */
#include "b3_imu.h"

#include <string.h>

/* ---------------- 寄存器 ---------------- */
#define REG_SMPLRT_DIV   0x19U
#define REG_CONFIG       0x1AU
#define REG_GYRO_CONFIG  0x1BU
#define REG_ACCEL_CONFIG 0x1CU
#define REG_ACCEL_CFG2   0x1DU      /* MPU6500 独有: 加速度低通 */
#define REG_ACCEL_XOUT   0x3BU      /* 0x3B..0x48: ACC(6) TEMP(2) GYRO(6) */
#define REG_PWR_MGMT_1   0x6BU
#define REG_WHO_AM_I     0x75U

#define DATA_LEN         14U
#define CAL_SAMPLES      200U

static uint8_t s_raw[DATA_LEN];
static volatile uint8_t s_busy;

static b3_imu_sample_t s_sample;
static b3_imu_stat_t   s_stat;

static float    s_gyro_bias[3];      /* dps */
static float    s_heading;           /* deg  */
static float    s_prev_gz;
static uint8_t  s_prev_valid;
static uint16_t s_err_streak;
static volatile uint8_t s_need_recover;  /* 总线复位交给主循环 */
static uint32_t s_last_cyc;
static uint16_t s_hz_cnt;
static uint32_t s_hz_tick;

/* ------------------------------------------------------------------ */
static uint32_t dwt_now(void)
{
#ifdef DWT
    return DWT->CYCCNT;
#else
    return HAL_GetTick() * (SystemCoreClock / 1000U);
#endif
}

static void dwt_init(void)
{
#ifdef DWT
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
#endif
}

static uint8_t s_addr = B3_IMU_ADDR;    /* 运行时可切 0x68 / 0x69 */

static int reg_write(uint8_t reg, uint8_t val)
{
    return (HAL_I2C_Mem_Write(B3_I2C_IMU, (uint16_t)(s_addr << 1), reg,
                              I2C_MEMADD_SIZE_8BIT, &val, 1U, 20U) == HAL_OK) ? 0 : -1;
}

static int reg_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return (HAL_I2C_Mem_Read(B3_I2C_IMU, (uint16_t)(s_addr << 1), reg,
                             I2C_MEMADD_SIZE_8BIT, buf, len, 20U) == HAL_OK) ? 0 : -1;
}

static int id_ok(uint8_t id)
{
    /* 0x68=MPU6050  0x70=MPU6500  0x71=MPU9250  0x73=MPU9255 */
    return (id == 0x68U || id == 0x70U || id == 0x71U || id == 0x73U) ? 1 : 0;
}

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

/* ------------------------------------------------------------------ */
void b3_imu_init(void)
{
    uint8_t  id = 0U;
    uint16_t i;
    float    sum[3] = { 0.0f, 0.0f, 0.0f };
    float    div;

    memset(&s_stat, 0, sizeof(s_stat));
    memset(&s_sample, 0, sizeof(s_sample));
    memset(s_gyro_bias, 0, sizeof(s_gyro_bias));
    s_busy = 0U;
    s_heading = 0.0f;
    s_prev_valid = 0U;
    s_prev_gz = 0.0f;
    s_err_streak = 0U;
    s_hz_cnt = 0U;

    dwt_init();

    HAL_Delay(100U);                                   /* MPU6500 上电约需 100ms */

    s_addr = B3_IMU_ADDR;
    (void)reg_write(REG_PWR_MGMT_1, 0x80U);            /* 软复位 */
    HAL_Delay(100U);
    (void)reg_write(REG_PWR_MGMT_1, 0x00U);            /* 唤醒 */
    HAL_Delay(50U);

    /* 先试默认地址, 不通再试 AD0=1 那个地址 (很多模块出厂 AD0 拉高) */
    if ((reg_read(REG_WHO_AM_I, &id, 1U) != 0) || (id_ok(id) == 0)) {
        s_addr = (uint8_t)(B3_IMU_ADDR ^ 0x01U);
        (void)reg_write(REG_PWR_MGMT_1, 0x00U);
        HAL_Delay(20U);
        if ((reg_read(REG_WHO_AM_I, &id, 1U) != 0) || (id_ok(id) == 0)) {
            s_stat.online   = 0U;
            s_stat.who_am_i = id;
            return;
        }
    }
    s_stat.who_am_i = id;
    s_stat.addr     = s_addr;

    /* 采样率: 1kHz / (1 + div) = B3_IMU_HZ */
    div = (1000.0f / (float)B3_IMU_HZ) - 1.0f;
    if (div < 0.0f) {
        div = 0.0f;
    }
    (void)reg_write(REG_SMPLRT_DIV, (uint8_t)div);

    (void)reg_write(REG_CONFIG, B3_GYRO_LPF_CFG);      /* 陀螺低通 */
    (void)reg_write(REG_GYRO_CONFIG, 0x18U);           /* ±2000dps */
    (void)reg_write(REG_ACCEL_CONFIG, 0x00U);          /* ±2g */
    if (id != 0x68U) {                                 /* MPU6500 系列才有 0x1D */
        (void)reg_write(REG_ACCEL_CFG2, B3_ACCEL_LPF_CFG);
    }

    (void)reg_write(REG_PWR_MGMT_1, 0x01U);            /* X 轴陀螺 PLL 时钟 */
    HAL_Delay(20U);

    /* ---- 静止零偏标定 (此刻小车必须不动) ---- */
    for (i = 0U; i < CAL_SAMPLES; i++) {
        if (reg_read(REG_ACCEL_XOUT, s_raw, DATA_LEN) == 0) {
            sum[0] += (float)be16(&s_raw[8]);
            sum[1] += (float)be16(&s_raw[10]);
            sum[2] += (float)be16(&s_raw[12]);
        }
        HAL_Delay(2U);
    }
    s_gyro_bias[0] = sum[0] / (float)CAL_SAMPLES / B3_GYRO_LSB_PER_DPS;
    s_gyro_bias[1] = sum[1] / (float)CAL_SAMPLES / B3_GYRO_LSB_PER_DPS;
    s_gyro_bias[2] = sum[2] / (float)CAL_SAMPLES / B3_GYRO_LSB_PER_DPS;

    s_stat.bias_dps_x10 = (uint16_t)(int16_t)(s_gyro_bias[2] * 10.0f);
    s_stat.online   = 1U;
    s_last_cyc      = dwt_now();
    s_hz_tick       = HAL_GetTick();
}

/* TIM 更新中断里调用: 发起一次非阻塞读 */
void b3_imu_on_timer(void)
{
    if (s_stat.online == 0U) {
        return;                       /* 没检测到传感器就不发请求, 避免 NACK 风暴 */
    }
    if (s_busy != 0U) {
        return;                       /* 上一笔还没回, 直接跳过(不排队) */
    }
    s_busy = 1U;
    if (HAL_I2C_Mem_Read_IT(B3_I2C_IMU, (uint16_t)(B3_IMU_ADDR << 1), REG_ACCEL_XOUT,
                            I2C_MEMADD_SIZE_8BIT, s_raw, DATA_LEN) != HAL_OK) {
        s_busy = 0U;
        s_stat.err_cnt++;
    }
}

/* I2C 完成中断里调用: 换算 + 积分 */
void b3_imu_on_rx_done(void)
{
    uint32_t now = dwt_now();
    uint32_t dcyc = now - s_last_cyc;
    float    dt;
    int16_t  ax, ay, az, gx, gy, gz;
    float    gz_dps;

    s_last_cyc = now;
    s_busy = 0U;

    dt = (float)dcyc / (float)SystemCoreClock;
    if (dt < 0.0005f) {
        dt = 0.0005f;
    } else if (dt > 0.050f) {
        dt = 0.050f;                  /* 长时间被打断时防止一次积太多 */
    }

    ax = be16(&s_raw[0]);
    ay = be16(&s_raw[2]);
    az = be16(&s_raw[4]);
    gx = be16(&s_raw[8]);
    gy = be16(&s_raw[10]);
    gz = be16(&s_raw[12]);

    s_sample.ax = (float)ax / B3_ACCEL_LSB_PER_G;
    s_sample.ay = (float)ay / B3_ACCEL_LSB_PER_G;
    s_sample.az = (float)az / B3_ACCEL_LSB_PER_G;
    s_sample.gx = (float)gx / B3_GYRO_LSB_PER_DPS - s_gyro_bias[0];
    s_sample.gy = (float)gy / B3_GYRO_LSB_PER_DPS - s_gyro_bias[1];
    s_sample.gz = (float)gz / B3_GYRO_LSB_PER_DPS - s_gyro_bias[2];
    s_sample.temp_c = (float)be16(&s_raw[6]) / 340.0f + 36.53f;

    /* 死区: 静止时不积零漂 */
    gz_dps = s_sample.gz;
    if (gz_dps > -0.25f && gz_dps < 0.25f) {
        gz_dps = 0.0f;
    }

    /* 梯形积分 */
    if (s_prev_valid == 0U) {
        s_prev_gz = gz_dps;
        s_prev_valid = 1U;
    }
    s_heading += 0.5f * (s_prev_gz + gz_dps) * dt;
    s_prev_gz = gz_dps;
    while (s_heading > 180.0f)  { s_heading -= 360.0f; }
    while (s_heading < -180.0f) { s_heading += 360.0f; }

    /* 实测采样率 */
    s_hz_cnt++;
    if ((now - s_hz_tick) >= (SystemCoreClock / 4U)) {   /* 每 250ms 更新一次 */
        s_stat.sample_hz = (uint16_t)(s_hz_cnt * 4U);
        s_hz_cnt  = 0U;
        s_hz_tick = now;
    }
    s_stat.ok_cnt++;
    s_err_streak = 0U;
}

void b3_imu_on_error(void)
{
    s_busy = 0U;
    s_stat.err_cnt++;

    /* 连续出错才复位总线, 偶发一次不折腾; 复位动作放到主循环做 */
    if (++s_err_streak >= 8U) {
        s_err_streak = 0U;
        s_need_recover = 1U;
    }
}

/* 主循环调用: 总线真的坏了才复位 */
void b3_imu_poll(void)
{
    if (s_need_recover != 0U) {
        s_need_recover = 0U;
        (void)HAL_I2C_DeInit(B3_I2C_IMU);
        (void)HAL_I2C_Init(B3_I2C_IMU);
        s_busy = 0U;
    }
}

float b3_imu_heading(void)
{
    return s_heading;
}

void b3_imu_zero_heading(void)
{
    s_heading = 0.0f;
    s_prev_valid = 0U;
}

void b3_imu_get_sample(b3_imu_sample_t *out)
{
    if (out != 0) {
        *out = s_sample;
    }
}

const b3_imu_stat_t *b3_imu_stat(void)
{
    return &s_stat;
}
