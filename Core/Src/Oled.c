#include "Oled.h"
#include "Board.h"

#define OLED_WIDTH                                   128U
#define OLED_HEIGHT                                  64U
#define OLED_PAGE_COUNT                              (OLED_HEIGHT / 8U)
#define OLED_FRAMEBUFFER_SIZE                        (OLED_WIDTH * OLED_PAGE_COUNT)
#define OLED_TRANSFER_TIMEOUT_US                     100U
#define OLED_CONTROL_COMMAND                         0x00U
#define OLED_CONTROL_DATA                            0x40U
#define OLED_PACKET_DATA_MAX                         7U
#define OLED_GLYPH_WIDTH                              5U
#define OLED_GLYPH_HEIGHT                             7U
#define OLED_GLYPH_CELL_WIDTH                         6U
#define OLED_FRAMEBUFFER_COUNT                         2U

typedef enum {
    OLED_TRANSFER_PHASE_COMMAND = 0,
    OLED_TRANSFER_PHASE_DATA
} OledTransferPhase;

static uint8_t g_oled_framebuffers[OLED_FRAMEBUFFER_COUNT][OLED_FRAMEBUFFER_SIZE];
static uint8_t g_oled_draw_buffer;
static uint8_t g_oled_transfer_buffer;
static uint8_t g_oled_refresh_pending;
static uint8_t g_oled_transfer_busy;
static uint8_t g_oled_packet_in_flight;
static uint8_t g_oled_packet_is_data;
static uint8_t g_oled_packet_data_length;
static uint8_t g_oled_page;
static uint8_t g_oled_page_offset;
static uint8_t g_oled_error;
static OledTransferPhase g_oled_transfer_phase;

static const uint8_t *Oled_GetGlyph(char character)
{
    static const uint8_t glyph_blank[5] = { 0U, 0U, 0U, 0U, 0U };
    static const uint8_t glyph_digits[8][5] = {
        { 0x3EU, 0x51U, 0x49U, 0x45U, 0x3EU }, /* 0 */
        { 0x00U, 0x42U, 0x7FU, 0x40U, 0x00U }, /* 1 */
        { 0x42U, 0x61U, 0x51U, 0x49U, 0x46U }, /* 2 */
        { 0x21U, 0x41U, 0x45U, 0x4BU, 0x31U }, /* 3 */
        { 0x18U, 0x14U, 0x12U, 0x7FU, 0x10U }, /* 4 */
        { 0x27U, 0x45U, 0x45U, 0x45U, 0x39U }, /* 5 */
        { 0x3CU, 0x4AU, 0x49U, 0x49U, 0x30U }, /* 6 */
        { 0x01U, 0x71U, 0x09U, 0x05U, 0x03U }  /* 7 */
    };
    static const uint8_t glyph_8[5] = { 0x36U, 0x49U, 0x49U, 0x49U, 0x36U };
    static const uint8_t glyph_9[5] = { 0x06U, 0x49U, 0x49U, 0x29U, 0x1EU };
    static const uint8_t glyph_a[5] = { 0x7EU, 0x11U, 0x11U, 0x11U, 0x7EU };
    static const uint8_t glyph_b[5] = { 0x7FU, 0x49U, 0x49U, 0x49U, 0x36U };
    static const uint8_t glyph_c[5] = { 0x3EU, 0x41U, 0x41U, 0x41U, 0x22U };
    static const uint8_t glyph_f[5] = { 0x7FU, 0x09U, 0x09U, 0x01U, 0x01U };
    static const uint8_t glyph_h[5] = { 0x7FU, 0x08U, 0x08U, 0x08U, 0x7FU };
    static const uint8_t glyph_m[5] = { 0x7FU, 0x02U, 0x0CU, 0x02U, 0x7FU };
    static const uint8_t glyph_n[5] = { 0x7FU, 0x02U, 0x0CU, 0x10U, 0x7FU };
    static const uint8_t glyph_o[5] = { 0x3EU, 0x41U, 0x41U, 0x41U, 0x3EU };
    static const uint8_t glyph_d[5] = { 0x7FU, 0x41U, 0x41U, 0x22U, 0x1CU };
    static const uint8_t glyph_e[5] = { 0x7FU, 0x49U, 0x49U, 0x49U, 0x41U };
    static const uint8_t glyph_g[5] = { 0x3EU, 0x41U, 0x49U, 0x49U, 0x7AU };
    static const uint8_t glyph_l[5] = { 0x7FU, 0x40U, 0x40U, 0x40U, 0x40U };
    static const uint8_t glyph_r[5] = { 0x7FU, 0x09U, 0x19U, 0x29U, 0x46U };
    static const uint8_t glyph_s[5] = { 0x46U, 0x49U, 0x49U, 0x49U, 0x31U };
    static const uint8_t glyph_t[5] = { 0x01U, 0x01U, 0x7FU, 0x01U, 0x01U };
    static const uint8_t glyph_p[5] = { 0x7FU, 0x09U, 0x09U, 0x09U, 0x06U };
    static const uint8_t glyph_u[5] = { 0x3FU, 0x40U, 0x40U, 0x40U, 0x3FU };
    static const uint8_t glyph_i[5] = { 0x00U, 0x41U, 0x7FU, 0x41U, 0x00U };
    static const uint8_t glyph_k[5] = { 0x7FU, 0x08U, 0x14U, 0x22U, 0x41U };
    static const uint8_t glyph_v[5] = { 0x1FU, 0x20U, 0x40U, 0x20U, 0x1FU };
    static const uint8_t glyph_w[5] = { 0x7FU, 0x20U, 0x18U, 0x20U, 0x7FU };
    static const uint8_t glyph_x[5] = { 0x63U, 0x14U, 0x08U, 0x14U, 0x63U };
    static const uint8_t glyph_y[5] = { 0x07U, 0x08U, 0x70U, 0x08U, 0x07U };
    static const uint8_t glyph_z[5] = { 0x61U, 0x51U, 0x49U, 0x45U, 0x43U };
    static const uint8_t glyph_plus[5] = { 0x08U, 0x08U, 0x3EU, 0x08U, 0x08U };
    static const uint8_t glyph_minus[5] = { 0x08U, 0x08U, 0x08U, 0x08U, 0x08U };
    static const uint8_t glyph_dot[5] = { 0x00U, 0x60U, 0x60U, 0x00U, 0x00U };
    static const uint8_t glyph_exclamation[5] = { 0x00U, 0x00U, 0x5FU, 0x00U, 0x00U };

    if ((character >= '0') && (character <= '7')) {
        return glyph_digits[(uint8_t) (character - '0')];
    }
    if (character == '8') {
        return glyph_8;
    }
    if (character == '9') {
        return glyph_9;
    }
    switch (character) {
        case 'A': return glyph_a;
        case 'B': return glyph_b;
        case 'C': return glyph_c;
        case 'M': return glyph_m;
        case 'N': return glyph_n;
        case 'O': return glyph_o;
        case 'D': return glyph_d;
        case 'E': return glyph_e;
        case 'F': return glyph_f;
        case 'G': return glyph_g;
        case 'H': return glyph_h;
        case 'L': return glyph_l;
        case 'R': return glyph_r;
        case 'S': return glyph_s;
        case 'T': return glyph_t;
        case 'P': return glyph_p;
        case 'U': return glyph_u;
        case 'I': return glyph_i;
        case 'K': return glyph_k;
        case 'V': return glyph_v;
        case 'W': return glyph_w;
        case 'X': return glyph_x;
        case 'Y': return glyph_y;
        case 'Z': return glyph_z;
        case '+': return glyph_plus;
        case '-': return glyph_minus;
        case '.': return glyph_dot;
        case '!': return glyph_exclamation;
        default:  return glyph_blank;
    }
}

static void Oled_Sda(uint8_t high)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t Oled_SclHigh(void)
{
    uint32_t start = Board_Micros();
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_4) == GPIO_PIN_RESET) {
        if ((uint32_t)(Board_Micros() - start) >= OLED_TRANSFER_TIMEOUT_US) {
            return 0U;
        }
    }
    Board_DelayMicros(5U);
    return 1U;
}

static void Oled_SclLow(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    Board_DelayMicros(5U);
}

static uint8_t Oled_Start(void)
{
    Oled_Sda(1U);
    if (Oled_SclHigh() == 0U) {
        return 0U;
    }
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET) {
        return 0U;
    }
    Oled_Sda(0U);
    Board_DelayMicros(5U);
    Oled_SclLow();
    return 1U;
}

static void Oled_Stop(void)
{
    Oled_Sda(0U);
    Oled_SclLow();
    (void)Oled_SclHigh();
    Oled_Sda(1U);
    Board_DelayMicros(5U);
}

static uint8_t Oled_WriteByte(uint8_t value)
{
    uint8_t bit;
    uint8_t ack;
    for (bit = 0U; bit < 8U; bit++) {
        Oled_Sda((value & 0x80U) ? 1U : 0U);
        Board_DelayMicros(5U);
        if (Oled_SclHigh() == 0U) {
            return 0U;
        }
        Oled_SclLow();
        value <<= 1U;
    }
    Oled_Sda(1U);
    Board_DelayMicros(5U);
    if (Oled_SclHigh() == 0U) {
        return 0U;
    }
    ack = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET) ? 1U : 0U;
    Oled_SclLow();
    return ack;
}

static uint8_t Oled_SendPacketBlocking(const uint8_t *packet, uint32_t length)
{
    uint32_t index;
    uint8_t ok;
    if ((packet == 0) || (length == 0U) || (length > 8U) || (Oled_Start() == 0U)) {
        Oled_Stop();
        return 0U;
    }
    ok = Oled_WriteByte((uint8_t)(OLED_I2C_ADDRESS << 1U));
    for (index = 0U; (index < length) && (ok != 0U); index++) {
        ok = Oled_WriteByte(packet[index]);
    }
    Oled_Stop();
    return ok;
}

static uint8_t Oled_WriteBlocking(uint8_t control, const uint8_t *data, uint32_t length)
{
    uint8_t packet[8];
    uint32_t offset = 0U;

    while (offset < length) {
        uint32_t chunk_length = length - offset;
        uint32_t index;
        if (chunk_length > OLED_PACKET_DATA_MAX) {
            chunk_length = OLED_PACKET_DATA_MAX;
        }
        packet[0] = control;
        for (index = 0U; index < chunk_length; index++) {
            packet[index + 1U] = data[offset + index];
        }
        if (Oled_SendPacketBlocking(packet, chunk_length + 1U) == 0U) {
            return 0U;
        }
        offset += chunk_length;
    }
    return 1U;
}

static void Oled_SetPixel(uint8_t x, uint8_t y)
{
    if ((x < OLED_WIDTH) && (y < OLED_HEIGHT)) {
        g_oled_framebuffers[g_oled_draw_buffer][((uint32_t) (y / 8U) * OLED_WIDTH) + x] |=
            (uint8_t) (1U << (y & 0x07U));
    }
}

static uint8_t Oled_IsRectInBounds(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    if ((width == 0U) || (height == 0U) ||
        (width > OLED_WIDTH) || (height > OLED_HEIGHT)) {
        return 0U;
    }

    return ((x <= (uint8_t) (OLED_WIDTH - width)) &&
            (y <= (uint8_t) (OLED_HEIGHT - height))) ? 1U : 0U;
}

static void Oled_DrawTextScaled(uint8_t x, uint8_t y, const char *text, uint8_t scale)
{
    uint8_t glyph_height;
    uint8_t character_width;

    if ((text == 0) || (scale == 0U) ||
        (scale > (OLED_WIDTH / OLED_GLYPH_CELL_WIDTH)) ||
        (scale > (OLED_HEIGHT / OLED_GLYPH_HEIGHT))) {
        return;
    }

    glyph_height = (uint8_t) (OLED_GLYPH_HEIGHT * scale);
    character_width = (uint8_t) (OLED_GLYPH_CELL_WIDTH * scale);

    while (*text != '\0') {
        const uint8_t *glyph;
        uint8_t column;

        /* Each full character cell, including its spacing, must fit onscreen. */
        if ((x > (uint8_t) (OLED_WIDTH - character_width)) ||
            (y > (uint8_t) (OLED_HEIGHT - glyph_height))) {
            break;
        }

        glyph = Oled_GetGlyph(*text++);
        for (column = 0U; column < OLED_GLYPH_WIDTH; column++) {
            uint8_t row;

            for (row = 0U; row < OLED_GLYPH_HEIGHT; row++) {
                if ((glyph[column] & (uint8_t) (1U << row)) != 0U) {
                    uint8_t pixel_x;

                    for (pixel_x = 0U; pixel_x < scale; pixel_x++) {
                        uint8_t pixel_y;

                        for (pixel_y = 0U; pixel_y < scale; pixel_y++) {
                            Oled_SetPixel((uint8_t) (x + (column * scale) + pixel_x),
                                (uint8_t) (y + (row * scale) + pixel_y));
                        }
                    }
                }
            }
        }
        x = (uint8_t) (x + character_width);
    }
}

void Oled_Clear(void)
{
    uint32_t index;

    for (index = 0U; index < OLED_FRAMEBUFFER_SIZE; index++) {
        g_oled_framebuffers[g_oled_draw_buffer][index] = 0U;
    }
}

void Oled_DrawText(uint8_t x, uint8_t y, const char *text)
{
    Oled_DrawTextScaled(x, y, text, 1U);
}

void Oled_DrawTextMedium(uint8_t x, uint8_t y, const char *text)
{
    Oled_DrawTextScaled(x, y, text, 2U);
}

void Oled_DrawTextLarge(uint8_t x, uint8_t y, const char *text)
{
    Oled_DrawTextScaled(x, y, text, 3U);
}

void Oled_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    uint8_t column;

    if (Oled_IsRectInBounds(x, y, width, height) == 0U) {
        return;
    }

    for (column = 0U; column < width; column++) {
        uint8_t row;
        for (row = 0U; row < height; row++) {
            Oled_SetPixel((uint8_t) (x + column), (uint8_t) (y + row));
        }
    }
}

void Oled_DrawRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    if (Oled_IsRectInBounds(x, y, width, height) == 0U) {
        return;
    }

    Oled_FillRect(x, y, width, 1U);
    Oled_FillRect(x, (uint8_t) (y + height - 1U), width, 1U);
    Oled_FillRect(x, y, 1U, height);
    Oled_FillRect((uint8_t) (x + width - 1U), y, 1U, height);
}

void Oled_InvertRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    uint8_t column;

    if (Oled_IsRectInBounds(x, y, width, height) == 0U) {
        return;
    }

    for (column = 0U; column < width; column++) {
        uint8_t row;
        for (row = 0U; row < height; row++) {
            uint8_t pixel_x = (uint8_t) (x + column);
            uint8_t pixel_y = (uint8_t) (y + row);

            g_oled_framebuffers[g_oled_draw_buffer][((uint32_t) (pixel_y / 8U) * OLED_WIDTH) + pixel_x] ^=
                (uint8_t) (1U << (pixel_y & 0x07U));
        }
    }
}

static void Oled_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t dx = (x1 >= x0) ? (x1 - x0) : (x0 - x1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (y1 >= y0) ? (y0 - y1) : (y1 - y0);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t error = dx + dy;

    while (1) {
        if ((x0 >= 0) && (x0 < (int16_t) OLED_WIDTH) &&
            (y0 >= 0) && (y0 < (int16_t) OLED_HEIGHT)) {
            Oled_SetPixel((uint8_t) x0, (uint8_t) y0);
        }
        if ((x0 == x1) && (y0 == y1)) {
            break;
        }
        if ((2 * error) >= dy) {
            error += dy;
            x0 += sx;
        }
        if ((2 * error) <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

static void Oled_DrawFilledCircle(int16_t center_x, int16_t center_y, int16_t radius)
{
    int16_t y;
    for (y = -radius; y <= radius; y++) {
        int16_t x;
        int16_t span = radius;
        while ((span * span) + (y * y) > (radius * radius)) {
            span--;
        }
        for (x = -span; x <= span; x++) {
            int16_t pixel_x = center_x + x;
            int16_t pixel_y = center_y + y;
            if ((pixel_x >= 0) && (pixel_x < (int16_t) OLED_WIDTH) &&
                (pixel_y >= 0) && (pixel_y < (int16_t) OLED_HEIGHT)) {
                Oled_SetPixel((uint8_t) pixel_x, (uint8_t) pixel_y);
            }
        }
    }
}

uint8_t Oled_Init(void)
{
    /*
     * The supplied four-pin module schematic specifies SSD1306. The sequence
     * and page-addressing mode follow the vendor examples. The module responds
     * to 8-bit address 0x78, i.e. 7-bit address 0x3C.
     */
    static const uint8_t init_commands[] = {
        /* A0 keeps text left-to-right; C0 keeps the installed panel upright. */
        0xAEU, 0x00U, 0x10U, 0x40U, 0x81U, 0xCFU, 0xA0U, 0xC0U,
        0xA6U, 0xA8U, 0x3FU, 0xD3U, 0x00U, 0xD5U, 0x80U, 0xD9U,
        0xF1U, 0xDAU, 0x12U, 0xDBU, 0x40U, 0x20U, 0x02U, 0x8DU,
        0x14U, 0xA4U, 0xA6U, 0xAFU
    };
    uint32_t index;
    uint8_t initialized;

    g_oled_draw_buffer = 0U;
    g_oled_transfer_buffer = 1U;
    g_oled_refresh_pending = 0U;
    g_oled_transfer_busy = 0U;
    g_oled_packet_in_flight = 0U;
    g_oled_packet_is_data = 0U;
    g_oled_packet_data_length = 0U;
    g_oled_page = 0U;
    g_oled_page_offset = 0U;
    g_oled_transfer_phase = OLED_TRANSFER_PHASE_COMMAND;
    g_oled_error = 0U;

    for (index = 0U; index < OLED_FRAMEBUFFER_SIZE; index++) {
        g_oled_framebuffers[0][index] = 0U;
        g_oled_framebuffers[1][index] = 0U;
    }

    initialized = Oled_WriteBlocking(OLED_CONTROL_COMMAND, init_commands, sizeof(init_commands));
    if (initialized == 0U) {
        g_oled_error = 1U;
    }
    return initialized;
}

void Oled_DrawTestPattern(void)
{
    uint8_t x;
    uint8_t y;

    Oled_Clear();
    Oled_DrawLine(1, 1, 126, 1);
    Oled_DrawLine(126, 1, 126, 62);
    Oled_DrawLine(126, 62, 1, 62);
    Oled_DrawLine(1, 62, 1, 1);
    Oled_DrawLine(2, 2, 125, 61);
    Oled_DrawLine(2, 61, 125, 2);
    Oled_DrawLine(64, 4, 64, 59);
    Oled_DrawLine(4, 32, 123, 32);
    Oled_DrawFilledCircle(64, 32, 9);
    for (x = 8U; x < 120U; x += 8U) {
        for (y = 8U; y < 56U; y += 8U) {
            Oled_SetPixel(x, y);
        }
    }
}

uint8_t Oled_Refresh(void)
{
    uint8_t page;

    if ((Oled_IsBusy() != 0U) || (g_oled_error != 0U)) {
        return 0U;
    }

    for (page = 0U; page < OLED_PAGE_COUNT; page++) {
        const uint8_t page_commands[] = {
            (uint8_t) (0xB0U + page), 0x00U, 0x10U
        };
        const uint8_t *page_data =
            &g_oled_framebuffers[g_oled_draw_buffer][(uint32_t) page * OLED_WIDTH];

        if (Oled_WriteBlocking(OLED_CONTROL_COMMAND, page_commands, sizeof(page_commands)) == 0U) {
            g_oled_error = 1U;
            return 0U;
        }
        if (Oled_WriteBlocking(OLED_CONTROL_DATA, page_data, OLED_WIDTH) == 0U) {
            g_oled_error = 1U;
            return 0U;
        }
    }
    return 1U;
}

void Oled_RequestRefresh(void)
{
    if (g_oled_error == 0U) {
        /* The main loop is the sole producer and consumer of these indices. */
        g_oled_refresh_pending = 1U;
    }
}

uint8_t Oled_IsBusy(void)
{
    return ((g_oled_transfer_busy != 0U) || (g_oled_packet_in_flight != 0U) ||
        (g_oled_refresh_pending != 0U)) ? 1U : 0U;
}

uint8_t Oled_HasError(void)
{
    return g_oled_error;
}

static void Oled_StartLatestFrame(void)
{
    uint8_t previous_transfer_buffer = g_oled_transfer_buffer;

    g_oled_transfer_buffer = g_oled_draw_buffer;
    g_oled_draw_buffer = previous_transfer_buffer;
    g_oled_refresh_pending = 0U;
    g_oled_transfer_busy = 1U;
    g_oled_page = 0U;
    g_oled_page_offset = 0U;
    g_oled_transfer_phase = OLED_TRANSFER_PHASE_COMMAND;
}

static void Oled_CompletePacket(void)
{
    if (g_oled_packet_is_data == 0U) {
        g_oled_transfer_phase = OLED_TRANSFER_PHASE_DATA;
        return;
    }

    g_oled_page_offset = (uint8_t) (g_oled_page_offset + g_oled_packet_data_length);
    if (g_oled_page_offset < OLED_WIDTH) {
        return;
    }

    g_oled_page++;
    g_oled_page_offset = 0U;
    g_oled_transfer_phase = OLED_TRANSFER_PHASE_COMMAND;
    if (g_oled_page >= OLED_PAGE_COUNT) {
        g_oled_transfer_busy = 0U;
    }
}

static uint8_t Oled_StartPacket(const uint8_t *packet, uint8_t length)
{
    return Oled_SendPacketBlocking(packet, length);
}

OledServiceResult Oled_Service(void)
{
    uint8_t packet[8];
    uint8_t packet_length;
    uint8_t start_result;

    if (g_oled_error != 0U) {
        return OLED_SERVICE_FAILED;
    }

    if (g_oled_packet_in_flight != 0U) {
        g_oled_packet_in_flight = 0U;
        Oled_CompletePacket();
        if ((g_oled_transfer_busy == 0U) && (g_oled_refresh_pending == 0U)) {
            return OLED_SERVICE_COMPLETE;
        }
    }

    /* Finish the in-flight frame before swapping buffers for a newer one.
     * Restarting here on every pending refresh starves lower display pages
     * when a full-frame transfer takes longer than the redraw interval. */
    if ((g_oled_refresh_pending != 0U) && (g_oled_transfer_busy == 0U)) {
        Oled_StartLatestFrame();
    }
    if (g_oled_transfer_busy == 0U) {
        return OLED_SERVICE_IDLE;
    }

    if (g_oled_transfer_phase == OLED_TRANSFER_PHASE_COMMAND) {
        packet[0] = OLED_CONTROL_COMMAND;
        packet[1] = (uint8_t) (0xB0U + g_oled_page);
        packet[2] = 0x00U;
        packet[3] = 0x10U;
        packet_length = 4U;
        g_oled_packet_is_data = 0U;
        g_oled_packet_data_length = 0U;
    } else {
        uint8_t remaining = (uint8_t) (OLED_WIDTH - g_oled_page_offset);
        uint8_t data_length = (remaining > OLED_PACKET_DATA_MAX) ? OLED_PACKET_DATA_MAX : remaining;
        uint8_t index;

        packet[0] = OLED_CONTROL_DATA;
        for (index = 0U; index < data_length; index++) {
            packet[index + 1U] = g_oled_framebuffers[g_oled_transfer_buffer]
                [(uint32_t) g_oled_page * OLED_WIDTH + g_oled_page_offset + index];
        }
        packet_length = (uint8_t) (data_length + 1U);
        g_oled_packet_is_data = 1U;
        g_oled_packet_data_length = data_length;
    }

    start_result = Oled_StartPacket(packet, packet_length);
    if (start_result == 0U) {
        g_oled_transfer_busy = 0U;
        g_oled_refresh_pending = 0U;
        g_oled_error = 1U;
        return OLED_SERVICE_FAILED;
    }
    g_oled_packet_in_flight = 1U;
    return OLED_SERVICE_IN_PROGRESS;
}
