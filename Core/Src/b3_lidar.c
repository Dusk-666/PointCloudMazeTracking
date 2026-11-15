/* ==========================================================================
 * b3_lidar.c  --  RPLIDAR C1: 循环 DMA + HT/TC + 5 字节节点解码 + 角度分箱
 *
 * 数据流:
 *   UART(460800) -> DMA 循环写入 s_rx[2500]
 *        |-- 前半满 -> HT 中断 (只置标志)
 *        |-- 后半满 -> TC 中断 (只置标志)
 *   主循环 poll(): 逐字节喂状态机 -> 同步头对齐 -> 5 字节节点 -> 分箱
 *   每圈开始(S 位)时把上一圈快照到 s_out, 由 b3_lidar_take_frame() 取走
 * ========================================================================== */
#include "b3_lidar.h"

#include <string.h>

#define NODE_LEN   5U

static uint8_t  s_rx[B3_LIDAR_DMA_SIZE];
static volatile uint8_t s_half_ready;            /* 0 无 / 1 前半 / 2 后半 */
static b3_lidar_stat_t s_stat;

/* 字节状态机 (跨半缓冲保留, 天然处理半个节点) */
static uint8_t s_state;
static uint8_t s_idx;
static uint8_t s_rec[NODE_LEN];
static uint16_t s_sync_hits;            /* 见到 AA 同步字节的次数 */
static uint8_t  s_halves_seen;
static uint8_t  s_stride;               /* 1 = 定长 5 字节模式(无同步头) */
static volatile uint8_t s_need_restart;   /* 出错后由主循环重启 DMA */
static uint32_t s_last_restart_ms;         /* 重启限流, 防止错误风暴拖死主循环 */
static uint32_t s_last_ping_ms;         /* 上次检查/补发扫描命令的时刻 */
static uint32_t s_last_bytes;           /* 上次检查时的累计字节 */
static uint16_t s_ping_cnt;             /* 补发次数 */
static uint16_t s_resync;              /* 定长模式下的错位纠正次数 */
static uint32_t s_bps_ms;
static uint32_t s_bps_last;

/* 每圈的抽稀结果 */
static uint16_t s_bins[B3_LIDAR_BINS];
static uint16_t s_bins2[B3_LIDAR_BINS];   /* 每个格子的次小值, 用来滤单点毛刺 */
static b3_point_t s_out[B3_LIDAR_BINS];
static volatile uint8_t s_out_ready;
static uint16_t s_out_n;
static uint8_t s_rev_started;

/* ------------------------------------------------------------------ */
static void dwt_init(void)
{
#ifdef DWT
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
#endif
}

static uint32_t dwt_now(void)
{
#ifdef DWT
    return DWT->CYCCNT;
#else
    return 0U;
#endif
}

static uint16_t dwt_us_since(uint32_t t0)
{
#ifdef DWT
    uint32_t d = DWT->CYCCNT - t0;
    uint32_t us = d / (SystemCoreClock / 1000000U);
    return (uint16_t)(us > 0xFFFFU ? 0xFFFFU : us);
#else
    (void)t0;
    return 0U;
#endif
}

/* ------------------------------------------------------------------ */
/* 一个完整节点: [S位|质量] [角度q6 lo hi] [距离q2 lo hi]             */
static void handle_record(const uint8_t *r)
{
    uint8_t  flags   = r[0];
    uint16_t angle_q6 = (uint16_t)(r[1] | ((uint16_t)r[2] << 8));
    uint16_t dist_q2  = (uint16_t)(r[3] | ((uint16_t)r[4] << 8));
    uint8_t  quality  = (uint8_t)(flags >> 2);
    uint8_t  start    = (uint8_t)(flags & 0x01U);

    /* 新一圈开始: 把上一圈的成果快照出去 */
    if (start != 0U) {
        uint16_t n = 0U, i;
        for (i = 0U; i < B3_LIDAR_BINS; i++) {
            uint16_t v = (s_bins2[i] != 0U) ? s_bins2[i] : s_bins[i];
            if (v != 0U) {
                /* 装车朝向修正: 先加偏角, 再按需要做左右镜像 */
                int32_t a = (int32_t)i * (int32_t)(36000U / B3_LIDAR_BINS)
                          + (int32_t)B3_LIDAR_MOUNT_OFFSET * 100;
#if (B3_LIDAR_MIRROR != 0)
                a = -a;
#endif
                a %= 36000;
                if (a < 0) {
                    a += 36000;
                }
                s_out[n].angle_cdeg = (uint16_t)a;
                s_out[n].dist_mm    = v;
                n++;
            }
            s_bins[i]  = 0U;
            s_bins2[i] = 0U;
        }
        if (s_rev_started != 0U && n != 0U) {
            s_out_n     = n;
            s_out_ready = 1U;
            s_stat.pts_per_rev = n;
        }
        s_rev_started = 1U;
        return;                       /* 该节点本身属于新一圈, 不参与上一圈 */
    }

    /* 无效点剔除 */
    if (quality == 0U || dist_q2 == 0U) {
        return;
    }
    {
        /* C1 的距离字段实测就是毫米, 不是 A 系列的 Q2(÷4)。
         * 除以 B3_LIDAR_DIST_DIV 方便以后换型号时改。 */
        uint32_t mm  = (uint32_t)dist_q2 / 4U;   /* Q2: 0.25mm/单位, 实测 2400 -> 600mm */
        uint32_t ang = ((uint32_t)angle_q6 * 100U) / 128U; /* C1 实测: 1/128 度 (q7) */
        uint32_t bin;

        if (mm < B3_LIDAR_MIN_MM || mm > B3_LIDAR_MAX_MM) {
            return;
        }
        ang %= 36000U;
        bin = ang * B3_LIDAR_BINS / 36000U;
        if (bin >= B3_LIDAR_BINS) {
            bin = B3_LIDAR_BINS - 1U;
        }
        /* 记最小的两个值, 输出次小值: 单点毛刺(比如打到自己的支架)会被滤掉 */
        {
            uint16_t v = (uint16_t)mm;
            if (v < s_bins[bin]) {
                s_bins2[bin] = s_bins[bin];
                s_bins[bin]  = v;
            } else if (v < s_bins2[bin] || s_bins2[bin] == 0U) {
                s_bins2[bin] = v;
            }
        }
        s_stat.pts_total++;
    }
}

/* 逐字节喂入。
 * 定长模式(5 字节/点)下用"低两位自检"来对齐:
 *   节点首字节 = S位(bit0) + 反向S位(bit1) + 质量(bit7:2)
 *   所以低两位只可能是 01(一圈开始) 或 10(普通点), 不可能是 00/11。
 *   一旦出现 00/11 说明错位, 整体左移一字节重新对齐。 */
static void feed_byte(uint8_t b)
{
#if (B3_LIDAR_HAS_SYNC != 0)
    if (s_stride == 0U) {                 /* 同步模式才走过去的状态机 */
        if (s_state == 0U) {
            if (b == 0xAAU) {
                s_state = 1U;
                if (s_sync_hits < 0xFFFFU) {
                    s_sync_hits++;
                }
            }
            return;
        }
        if (s_state == 1U) {
            if (b == 0x55U) {
                s_state = 2U;
                s_idx   = 0U;
            } else if (b != 0xAAU) {
                s_state = 0U;
            }
            return;
        }
    }
#endif
    s_rec[s_idx++] = b;
    if (s_idx < NODE_LEN) {
        return;
    }

    if (s_stride != 0U) {
        uint8_t low2 = (uint8_t)(s_rec[0] & 0x03U);
        if ((low2 != 0x01U) && (low2 != 0x02U)) {
            /* 错位: 丢第一个字节, 窗口左移, 继续找 */
            s_rec[0] = s_rec[1];
            s_rec[1] = s_rec[2];
            s_rec[2] = s_rec[3];
            s_rec[3] = s_rec[4];
            s_idx = (uint8_t)(NODE_LEN - 1U);
            if (s_resync < 0xFFFFU) {
                s_resync++;
            }
            return;
        }
    }

    s_idx = 0U;
#if (B3_LIDAR_HAS_SYNC != 0)
    if (s_stride == 0U) {
        s_state = 0U;
    }
#endif
    handle_record(s_rec);
}

/* ------------------------------------------------------------------ */
void b3_lidar_init(void)
{
    static const uint8_t scan_cmd[2] = { 0xA5U, 0x20U };   /* SCAN */

    memset(&s_stat, 0, sizeof(s_stat));
    memset(s_bins, 0, sizeof(s_bins));
    memset(s_bins2, 0, sizeof(s_bins2));
    s_half_ready  = 0U;
    s_out_ready   = 0U;
    s_out_n       = 0U;
    s_rev_started = 0U;
    s_idx         = 0U;
    s_sync_hits   = 0U;
    s_halves_seen = 0U;
    s_last_ping_ms = HAL_GetTick();
    s_last_bytes = 0U;
    s_ping_cnt = 0U;
    s_resync = 0U;
    s_bps_ms = HAL_GetTick();
    s_last_restart_ms = HAL_GetTick();
    s_bps_last = 0U;
#if (B3_LIDAR_HAS_SYNC != 0)
    s_state     = 0U;
    s_stride    = 0U;
    s_stat.mode = 0U;
#else
    s_state     = 0U;
    s_stride    = 1U;
    s_stat.mode = 1U;
#endif

    dwt_init();

    /* 1) 发扫描命令 */
    (void)HAL_UART_Transmit(B3_UART_LIDAR, (uint8_t *)scan_cmd, sizeof(scan_cmd), 50U);
    HAL_Delay(10U);

    /* 2) 启动循环 DMA 接收 (CubeMX 里该 DMA 通道必须是 Circular) */
    (void)HAL_UART_Receive_DMA(B3_UART_LIDAR, s_rx, B3_LIDAR_DMA_SIZE);
}

void b3_lidar_on_half(UART_HandleTypeDef *huart)
{
    if (huart != B3_UART_LIDAR) {
        return;
    }
    s_stat.ht_cnt++;
    if (s_half_ready != 0U) {
        s_stat.overflow++;            /* 上次的半缓冲还没处理完, 数据被覆盖 */
    }
    s_half_ready = 1U;
}

void b3_lidar_on_complete(UART_HandleTypeDef *huart)
{
    if (huart != B3_UART_LIDAR) {
        return;
    }
    s_stat.tc_cnt++;
    if (s_half_ready != 0U) {
        s_stat.overflow++;
    }
    s_half_ready = 2U;
}

void b3_lidar_on_error(UART_HandleTypeDef *huart)
{
    if (huart != B3_UART_LIDAR) {
        return;
    }
    /* 中断里只做三件事: 掐中断源、计数、置标志。
     *
     * 1) 绝不能调 HAL_UART_AbortReceive/Receive_DMA: 它们内部的 HAL_DMA_Abort
     *    用 HAL_GetTick() 做超时, 而 SysTick(15) 比本中断(5) 低, 进不来,
     *    tick 不涨 -> 超时永不到 -> 死循环。
     * 2) 但也不能什么都不做: 线路持续异常(RX 悬空/被拉低)时错误中断会连续触发,
     *    形成中断风暴, 主循环一步都跑不了。所以先关掉错误中断, 由主循环重启时再打开。 */
    __HAL_UART_DISABLE_IT(huart, UART_IT_ERR);
    s_stat.err_cnt++;
    s_need_restart = 1U;
}

void b3_lidar_poll(void)
{
    uint8_t which;
    const uint8_t *p;
    uint32_t t0;
    uint16_t i;

    /* 主循环里恢复: 这里 SysTick 正常, HAL 的超时才会生效。
     * 限流 100ms: 线路持续出错时, 每轮都中止+重启会把 CPU 拖死
     * (每次 HAL_DMA_Abort 最多等 5ms)。 */
    if ((s_need_restart != 0U) &&
        ((uint32_t)(HAL_GetTick() - s_last_restart_ms) >= 100U)) {
        s_last_restart_ms = HAL_GetTick();
        s_need_restart = 0U;
        (void)HAL_UART_AbortReceive(B3_UART_LIDAR);
        (void)HAL_UART_Receive_DMA(B3_UART_LIDAR, s_rx, B3_LIDAR_DMA_SIZE);
        /* 重启后从干净状态开始解析, 避免残留半个节点造成错位 */
        s_half_ready  = 0U;
        s_idx         = 0U;
        s_state       = 0U;
        s_rev_started = 0U;
        memset(s_bins, 0, sizeof(s_bins));
        memset(s_bins2, 0, sizeof(s_bins2));
    }

    which = s_half_ready;

    /* ---- 自愈: 2 秒没有新字节就重发扫描命令 ----
     * 雷达常常比单片机晚上电, 开机那一条 A5 20 会被丢掉, 雷达就一直不转。
     * 这里每 2 秒检查一次, 没有数据就补发。 */
    if ((uint32_t)(HAL_GetTick() - s_last_ping_ms) >= 2000U) {
        s_last_ping_ms = HAL_GetTick();
        if (s_stat.bytes == s_last_bytes) {
            static const uint8_t scan_cmd[2] = { 0xA5U, 0x20U };
            (void)HAL_UART_Transmit(B3_UART_LIDAR,
                                    (uint8_t *)scan_cmd, sizeof(scan_cmd), 20U);
            if (s_ping_cnt < 0xFFFFU) {
                s_ping_cnt++;
            }
        }
        s_last_bytes = s_stat.bytes;
    }

    if (which == 0U) {
        return;
    }
    s_half_ready = 0U;                /* 先清, 让中断能继续标下一半 */
    p  = (which == 1U) ? s_rx : (s_rx + B3_LIDAR_HALF);
    t0 = dwt_now();

    for (i = 0U; i < B3_LIDAR_HALF; i++) {
        feed_byte(p[i]);
    }

    s_stat.bytes  += B3_LIDAR_HALF;
    s_stat.proc_us = dwt_us_since(t0);

    /* 实测字节率: 用来判断线速对不对 */
    if ((uint32_t)(HAL_GetTick() - s_bps_ms) >= 1000U) {
        s_stat.bps = (s_stat.bytes - s_bps_last) * 1000U /
                     (uint32_t)(HAL_GetTick() - s_bps_ms);
        s_bps_last = s_stat.bytes;
        s_bps_ms = HAL_GetTick();
    s_last_restart_ms = HAL_GetTick();
    }

#if (B3_LIDAR_HAS_SYNC != 0)
    /* 自愈: 连续 4 个半缓冲(约 5 kB) 一次 AA 同步字节都没见到,
     * 说明这颗雷达的节点是定长 5 字节(不带同步头), 自动切过去。 */
    if (s_halves_seen < 0xFFU) {
        s_halves_seen++;
    }
    if (s_stat.mode == 0U && s_halves_seen >= 4U && s_sync_hits == 0U) {
        s_stride     = 1U;
        s_state      = 0U;
        s_idx        = 0U;
        s_stat.mode  = 1U;
    }
#endif
}

int b3_lidar_take_frame(b3_point_t *out, uint16_t *n)
{
    uint16_t i;

    if (s_out_ready == 0U) {
        return 0;
    }
    s_out_ready = 0U;
    for (i = 0U; i < s_out_n; i++) {
        out[i] = s_out[i];
    }
    *n = s_out_n;
    return 1;
}

const b3_lidar_stat_t *b3_lidar_stat(void)
{
    return &s_stat;
}
