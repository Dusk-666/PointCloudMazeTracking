/* ==========================================================================
 * b3_link.c  --  两条消息的组帧 + 双缓冲队列 + DMA 发送
 * ========================================================================== */
#include "b3_link.h"

#include <string.h>

#include "b3_imu.h"

#define MSG_POSE   0x01U
#define MSG_STATS  0x02U
#define MSG_TEXT   0x03U

#define QUEUE_LEN  2U

static uint8_t  s_buf[QUEUE_LEN][B3_FRAME_MAX];
static uint16_t s_len[QUEUE_LEN];
static volatile uint8_t s_w, s_r, s_busy, s_dropped;
static uint8_t  s_seq;
static uint32_t s_last_pose_ms;
static uint32_t s_last_stat_ms;
static uint16_t s_tx_bps;
static uint32_t s_tx_rate_ms;
static uint16_t s_pps;
static uint32_t s_pts_last;
static uint32_t s_tx_start_ms;             /* 本次 DMA 发送的起始时刻, 用来兜底 */
static volatile uint8_t s_need_abort;    /* 发送出错后由主循环中止 */
static uint16_t s_tx_fail;          /* HAL 拒绝启动发送的次数 */
static uint16_t s_tx_done_cnt;      /* DMA 传输完成次数 */
static uint32_t s_tx_ok_acc;        /* 成功启动发送的字节 (算速率用) */
static b3_point_t s_cache[B3_POINTS_PER_FRAME];   /* 上一圈, 无新数据时重发 */
static uint16_t   s_cache_n;
static uint32_t s_pts_rate_ms;

/* ------------------------------------------------------------------ */
uint16_t b3_crc16(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFFU;
    uint16_t i;
    uint8_t  b;

    for (i = 0U; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (b = 0U; b < 8U; b++) {
            crc = ((crc & 0x8000U) != 0U) ? (uint16_t)((crc << 1) ^ 0x1021U)
                                          : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static size_t put_u16(uint8_t *b, size_t i, uint16_t v)
{
    b[i]     = (uint8_t)(v & 0xFFU);
    b[i + 1] = (uint8_t)(v >> 8);
    return i + 2U;
}

static size_t put_u32(uint8_t *b, size_t i, uint32_t v)
{
    b[i]     = (uint8_t)(v & 0xFFU);
    b[i + 1] = (uint8_t)((v >> 8) & 0xFFU);
    b[i + 2] = (uint8_t)((v >> 16) & 0xFFU);
    b[i + 3] = (uint8_t)(v >> 24);
    return i + 4U;
}

static void put_header(uint8_t *b, uint8_t type, uint8_t seq, uint16_t plen)
{
    b[0] = 0xAAU;
    b[1] = 0x55U;
    b[2] = type;
    b[3] = seq;
    b[4] = (uint8_t)(plen & 0xFFU);
    b[5] = (uint8_t)(plen >> 8);
}

static size_t put_crc(uint8_t *b, size_t body_len)
{
    return put_u16(b, 2U + body_len, b3_crc16(&b[2], (uint16_t)body_len));
}

/* ------------------------------------------------------------------ */
static size_t build_pose(uint8_t *buf, size_t cap, uint8_t seq, uint32_t t_ms,
                         int16_t heading_cdeg, const b3_point_t *pts, uint16_t n)
{
    uint16_t plen;
    size_t   i;
    uint16_t k;

    if (n > B3_POINTS_PER_FRAME) {
        n = B3_POINTS_PER_FRAME;
    }
    plen = (uint16_t)(8U + 4U * n);
    if (cap < (size_t)(8U + plen)) {
        return 0U;
    }

    put_header(buf, MSG_POSE, seq, plen);
    i  = 6U;
    i  = put_u32(buf, i, t_ms);
    i  = put_u16(buf, i, (uint16_t)heading_cdeg);
    i  = put_u16(buf, i, n);
    for (k = 0U; k < n; k++) {
        i = put_u16(buf, i, pts[k].angle_cdeg);
        i = put_u16(buf, i, pts[k].dist_mm);
    }
    return put_crc(buf, (size_t)4U + plen);
}

static size_t build_stats(uint8_t *buf, size_t cap, uint8_t seq, uint32_t t_ms,
                          uint16_t lidar_pps, uint16_t imu_hz, uint16_t tx_bps,
                          uint16_t ht, uint16_t tc, uint16_t proc_us,
                          int16_t heading_cdeg)
{
    const uint16_t plen  = 24U;
    const size_t   total = 8U + 24U;
    size_t   i;

    if (cap < total) {
        return 0U;
    }

    put_header(buf, MSG_STATS, seq, plen);
    i = 6U;
    i = put_u32(buf, i, t_ms);
    i = put_u16(buf, i, lidar_pps);
    i = put_u16(buf, i, imu_hz);
    i = put_u32(buf, i, (uint32_t)tx_bps);
    i = put_u16(buf, i, (uint16_t)b3_lidar_stat()->err_cnt);
    i = put_u16(buf, i, b3_imu_stat()->err_cnt);
    i = put_u16(buf, i, (uint16_t)heading_cdeg);
    i = put_u16(buf, i, ht);
    i = put_u16(buf, i, tc);
    i = put_u16(buf, i, proc_us);
    return put_crc(buf, (size_t)4U + plen);
}

/* ------------------------------------------------------------------ */
static int queue_frame(const uint8_t *frame, size_t len)
{
    uint8_t next;

    if (len == 0U || len > B3_FRAME_MAX) {
        return -1;
    }
    next = (uint8_t)((s_w + 1U) % QUEUE_LEN);
    if (next == s_r) {
        s_dropped++;
        return -1;
    }
    memcpy(s_buf[s_w], frame, len);
    s_len[s_w] = (uint16_t)len;
    s_w = next;
    return 0;
}

void b3_link_init(void)
{
    s_w = 0U;
    s_r = 0U;
    s_busy = 0U;
    s_dropped = 0U;
    s_seq = 0U;
    s_last_pose_ms = 0U;
    s_last_stat_ms = 0U;
    s_tx_bps = 0U;
    s_tx_rate_ms = 0U;
    s_tx_fail = 0U;
    s_tx_done_cnt = 0U;
    s_tx_ok_acc = 0U;
    s_pps = 0U;
    s_pts_last = 0U;
    s_pts_rate_ms = 0U;
    s_cache_n = 0U;
}

void b3_link_poll(void)
{
    if (s_need_abort != 0U) {
        s_need_abort = 0U;
        (void)HAL_UART_AbortTransmit(B3_UART_BT);
        s_busy = 0U;
    }
    /* 兜底: TxCplt 万一丢了, s_busy 会永远为 1, 之后一帧都发不出去。
     * 9600 下 254 字节要 265ms, 超过 800ms 就当它卡住了, 强制放行。 */
    if ((s_busy != 0U) && ((uint32_t)(HAL_GetTick() - s_tx_start_ms) > 800U)) {
        s_busy = 0U;
        if (s_tx_fail < 0xFFFFU) {
            s_tx_fail++;
        }
    }
    if (s_busy != 0U || s_r == s_w) {
        return;
    }
    if (HAL_UART_Transmit_DMA(B3_UART_BT, s_buf[s_r], s_len[s_r]) == HAL_OK) {
        s_busy = 1U;
        s_tx_start_ms = HAL_GetTick();
        s_tx_ok_acc += s_len[s_r];          /* 只有真正启动成功的字节才计入 */
        s_r = (uint8_t)((s_r + 1U) % QUEUE_LEN);
    } else {
        if (s_tx_fail < 0xFFFFU) {
            s_tx_fail++;                    /* HAL 拒绝启动 (状态/忙) */
        }
    }
}

void b3_link_on_tx_done(void)
{
    s_busy = 0U;
    if (s_tx_done_cnt < 0xFFFFU) {
        s_tx_done_cnt++;                    /* 每完成一次 DMA 传输 +1 */
    }
}

void b3_link_on_error(void)
{
    /* 同上: 中断里不调 HAL 的 Abort(内部靠 tick 超时, 会死等) */
    s_busy = 0U;
    s_need_abort = 1U;
}

/* 10Hz 发一帧位姿; 1Hz 发一帧统计 */
void b3_link_on_tick(uint32_t now_ms)
{
    static b3_point_t pts[B3_POINTS_PER_FRAME];
    uint16_t n = 0U;
    static uint8_t frame[B3_FRAME_MAX];   /* 放静态区: 默认栈只有 1KB, 656B 数组不能放栈上 */
    size_t   len;
    const b3_lidar_stat_t *ls = b3_lidar_stat();

    /* 每秒统计一次点率/发送率 —— 用于 Member 6 的实测数据 */
    if ((now_ms - s_pts_rate_ms) >= 1000U) {
        uint32_t d = ls->pts_total - s_pts_last;
        s_pps = (uint16_t)d;
        s_pts_last = ls->pts_total;
        s_pts_rate_ms = now_ms;

        s_tx_bps = (uint16_t)(s_tx_ok_acc * 1000U / (now_ms - s_tx_rate_ms + 1U));
        s_tx_ok_acc = 0U;
        s_tx_rate_ms = now_ms;
    }

    if ((now_ms - s_last_pose_ms) >= B3_FRAME_PERIOD_MS) {
        s_last_pose_ms = now_ms;
        if (b3_lidar_take_frame(pts, &n) != 0) {
            /* 有新的一圈: 更新缓存 */
            s_cache_n = n;
            memcpy(s_cache, pts, n * sizeof(b3_point_t));
        } else {
            /* 没有新数据也照发, 用上一圈: 蓝牙链路是否活着可以单独看出来 */
            n = s_cache_n;
            memcpy(pts, s_cache, n * sizeof(b3_point_t));
        }
#if (B3_POINT_DECIMATION > 1)
        {   /* 带宽不够: 隔点取, 120 -> 60, 帧从 494B 降到 254B */
            uint16_t k;
            uint16_t m = 0U;
            for (k = 0U; k < n; k += B3_POINT_DECIMATION) {
                pts[m++] = pts[k];
            }
            n = m;
        }
#endif
        {
            int16_t hdg = (int16_t)(b3_imu_heading() * 100.0f);
            len = build_pose(frame, sizeof(frame), s_seq++, now_ms, hdg, pts, n);
            if (queue_frame(frame, len) == 0) {
            }
        }
    }

    if ((now_ms - s_last_stat_ms) >= 1000U) {
        s_last_stat_ms = now_ms;
        len = build_stats(frame, sizeof(frame), s_seq++, now_ms, s_pps,
                          b3_imu_stat()->sample_hz, s_tx_bps,
                          ls->ht_cnt, ls->tc_cnt, ls->proc_us,
                          (int16_t)(b3_imu_heading() * 100.0f));
        if (queue_frame(frame, len) == 0) {
        }
    }
}

uint16_t b3_link_tx_bytes_per_s(void)
{
    return s_tx_bps;
}

uint8_t b3_link_dropped(void)
{
    return s_dropped;
}

uint16_t b3_link_pps(void)
{
    return s_pps;
}

uint16_t b3_link_tx_fail(void)
{
    return s_tx_fail;
}

uint16_t b3_link_tx_done(void)
{
    return s_tx_done_cnt;
}

/* 调试字符串帧: 开机把诊断信息直接送到 PC, 不依赖调试器 */
void b3_link_send_text(const char *s)
{
    static uint8_t frame[B3_FRAME_MAX];
    size_t  n;
    size_t  len;

    if (s == 0) {
        return;
    }
    n = strlen(s);
    if (n > 100U) {
        n = 100U;
    }
    if ((8U + n) > sizeof(frame)) {
        return;
    }
    put_header(frame, MSG_TEXT, s_seq++, (uint16_t)n);
    memcpy(&frame[6], s, n);
    len = put_crc(frame, (size_t)4U + n);
    (void)queue_frame(frame, len);
}
