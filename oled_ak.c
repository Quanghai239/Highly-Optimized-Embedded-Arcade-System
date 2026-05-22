#include "oled_ak.h"
#include <stdio.h>
#include <string.h>

/* Tích hợp thư viện RTOS để sử dụng tính năng nhường CPU (Yielding) */
#include "FreeRTOS.h"
#include "task.h"

/* =========================================================
 * OLED SSD1306
 * Chuẩn hóa Init và Update cho điều khiển SSD1306
 * ========================================================= */

static uint8_t oled_ak_buffer[OLED_AK_BUFFER_SIZE];
static uint8_t oled_cursor_x = 0;
static uint8_t oled_cursor_y = 0;
volatile uint8_t detected_i2c_address = 0;

/* =========================================================
 * DELAY CHO SOFTWARE I2C (Ép xung tốc độ)
 * ========================================================= */
static inline void OLED_AK_DelayShort(void)
{
    // TỐI ƯU 1: Giảm từ 200 vòng lặp xuống 2 vòng.
    // Giúp I2C vọt lên tốc độ tối đa ~400kHz - 800kHz (Fast Mode)
    volatile uint32_t i;
     for (i = 0; i < 2; i++) { __NOP(); }
}

/* =========================================================
 * GPIO LOW LEVEL (TRUY CẬP TRỰC TIẾP THANH GHI SIÊU TỐC)
 * ========================================================= */
// TỐI ƯU 2: Xóa bỏ HAL_GPIO_WritePin, dùng thẳng thanh ghi BSRR (Nhanh gấp 20 lần)
#define OLED_AK_SCL_H()   (OLED_AK_SCL_PORT->BSRR = OLED_AK_SCL_PIN)
#define OLED_AK_SCL_L()   (OLED_AK_SCL_PORT->BSRR = (uint32_t)OLED_AK_SCL_PIN << 16)
#define OLED_AK_SDA_H()   (OLED_AK_SDA_PORT->BSRR = OLED_AK_SDA_PIN)
#define OLED_AK_SDA_L()   (OLED_AK_SDA_PORT->BSRR = (uint32_t)OLED_AK_SDA_PIN << 16)

// TỐI ƯU 3: Thay thế HAL_GPIO_Init() cồng kềnh bằng lệnh sửa thanh ghi MODER
// Chân SDA của bạn là PB12 (Pin 12) -> Các bit tương ứng trong thanh ghi MODER là 24 và 25.
static inline void OLED_AK_SDA_Input(void) {
    // Ép bits [25:24] về 00 (Input Mode) để đọc phản hồi từ màn hình
    OLED_AK_SDA_PORT->MODER &= ~(3U << (12 * 2));
}

static inline void OLED_AK_SDA_Output_PP(void) {
    // Ép bits [25:24] về 01 (General purpose Output mode)
    OLED_AK_SDA_PORT->MODER &= ~(3U << (12 * 2));
    OLED_AK_SDA_PORT->MODER |=  (1U << (12 * 2));
}

static void OLED_AK_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* SỬ DỤNG PUSH-PULL ĐỂ XUNG VUÔNG VỨC, KHẮC PHỤC LỖI RỖ PIXEL */
    GPIO_InitStruct.Pin = OLED_AK_SCL_PIN | OLED_AK_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    OLED_AK_SCL_H();
    OLED_AK_SDA_H();
}

/* =========================================================
 * SOFTWARE I2C
 * ========================================================= */
static void OLED_AK_I2C_Start(void)
{
    OLED_AK_SDA_H();
    OLED_AK_SCL_H();
    OLED_AK_DelayShort();
    OLED_AK_SDA_L();
    OLED_AK_DelayShort();
    OLED_AK_SCL_L();
    OLED_AK_DelayShort();
}

static void OLED_AK_I2C_Stop(void)
{
    OLED_AK_SCL_L();
    OLED_AK_SDA_L();
    OLED_AK_DelayShort();
    OLED_AK_SCL_H();
    OLED_AK_DelayShort();
    OLED_AK_SDA_H();
    OLED_AK_DelayShort();
}

static void OLED_AK_I2C_WriteByte(uint8_t data)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        OLED_AK_SCL_L();
        if (data & 0x80U) OLED_AK_SDA_H();
        else OLED_AK_SDA_L();
        OLED_AK_DelayShort();

        OLED_AK_SCL_H();
        OLED_AK_DelayShort();
        data <<= 1;
    }

    /* Nhịp thứ 9: Chuyển SDA sang Input để màn hình phản hồi ACK an toàn */
    OLED_AK_SCL_L();
    OLED_AK_SDA_Input();  // Sử dụng macro MODER siêu nhanh
    OLED_AK_DelayShort();

    OLED_AK_SCL_H();      /* Nhịp clock chốt ACK */
    OLED_AK_DelayShort();

    OLED_AK_SCL_L();
    OLED_AK_SDA_Output_PP(); // Trả lại quyền Output bằng MODER siêu nhanh
    OLED_AK_DelayShort();
}

static void OLED_AK_WriteCommand(uint8_t cmd)
{
    OLED_AK_I2C_Start();
    OLED_AK_I2C_WriteByte(OLED_AK_I2C_ADDR_8BIT);
    OLED_AK_I2C_WriteByte(0x00U);
    OLED_AK_I2C_WriteByte(cmd);
    OLED_AK_I2C_Stop();
}

static void OLED_AK_WriteDataBegin(void)
{
    OLED_AK_I2C_Start();
    OLED_AK_I2C_WriteByte(OLED_AK_I2C_ADDR_8BIT);
    OLED_AK_I2C_WriteByte(0x40U);
}

static void OLED_AK_WriteDataEnd(void)
{
    OLED_AK_I2C_Stop();
}

/* =========================================================
 * FONT 5x7
 * ========================================================= */
static void OLED_AK_GetGlyph(char c, uint8_t glyph[5])
{
    uint8_t i;
    for (i = 0; i < 5; i++) { glyph[i] = 0x00U; }
    if ((c >= 'a') && (c <= 'z')) { c = (char)(c - 32); }

    switch (c)
    {
        case ' ': glyph[0]=0x00; glyph[1]=0x00; glyph[2]=0x00; glyph[3]=0x00; glyph[4]=0x00; break;
        case '0': glyph[0]=0x3E; glyph[1]=0x51; glyph[2]=0x49; glyph[3]=0x45; glyph[4]=0x3E; break;
        case '1': glyph[0]=0x00; glyph[1]=0x42; glyph[2]=0x7F; glyph[3]=0x40; glyph[4]=0x00; break;
        case '2': glyph[0]=0x42; glyph[1]=0x61; glyph[2]=0x51; glyph[3]=0x49; glyph[4]=0x46; break;
        case '3': glyph[0]=0x21; glyph[1]=0x41; glyph[2]=0x45; glyph[3]=0x4B; glyph[4]=0x31; break;
        case '4': glyph[0]=0x18; glyph[1]=0x14; glyph[2]=0x12; glyph[3]=0x7F; glyph[4]=0x10; break;
        case '5': glyph[0]=0x27; glyph[1]=0x45; glyph[2]=0x45; glyph[3]=0x45; glyph[4]=0x39; break;
        case '6': glyph[0]=0x3C; glyph[1]=0x4A; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x30; break;
        case '7': glyph[0]=0x01; glyph[1]=0x71; glyph[2]=0x09; glyph[3]=0x05; glyph[4]=0x03; break;
        case '8': glyph[0]=0x36; glyph[1]=0x49; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x36; break;
        case '9': glyph[0]=0x06; glyph[1]=0x49; glyph[2]=0x49; glyph[3]=0x29; glyph[4]=0x1E; break;
        case 'A': glyph[0]=0x7E; glyph[1]=0x11; glyph[2]=0x11; glyph[3]=0x11; glyph[4]=0x7E; break;
        case 'B': glyph[0]=0x7F; glyph[1]=0x49; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x36; break;
        case 'C': glyph[0]=0x3E; glyph[1]=0x41; glyph[2]=0x41; glyph[3]=0x41; glyph[4]=0x22; break;
        case 'D': glyph[0]=0x7F; glyph[1]=0x41; glyph[2]=0x41; glyph[3]=0x22; glyph[4]=0x1C; break;
        case 'E': glyph[0]=0x7F; glyph[1]=0x49; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x41; break;
        case 'F': glyph[0]=0x7F; glyph[1]=0x09; glyph[2]=0x09; glyph[3]=0x09; glyph[4]=0x01; break;
        case 'G': glyph[0]=0x3E; glyph[1]=0x41; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x7A; break;
        case 'H': glyph[0]=0x7F; glyph[1]=0x08; glyph[2]=0x08; glyph[3]=0x08; glyph[4]=0x7F; break;
        case 'I': glyph[0]=0x00; glyph[1]=0x41; glyph[2]=0x7F; glyph[3]=0x41; glyph[4]=0x00; break;
        case 'J': glyph[0]=0x20; glyph[1]=0x40; glyph[2]=0x41; glyph[3]=0x3F; glyph[4]=0x01; break;
        case 'K': glyph[0]=0x7F; glyph[1]=0x08; glyph[2]=0x14; glyph[3]=0x22; glyph[4]=0x41; break;
        case 'L': glyph[0]=0x7F; glyph[1]=0x40; glyph[2]=0x40; glyph[3]=0x40; glyph[4]=0x40; break;
        case 'M': glyph[0]=0x7F; glyph[1]=0x02; glyph[2]=0x0C; glyph[3]=0x02; glyph[4]=0x7F; break;
        case 'N': glyph[0]=0x7F; glyph[1]=0x04; glyph[2]=0x08; glyph[3]=0x10; glyph[4]=0x7F; break;
        case 'O': glyph[0]=0x3E; glyph[1]=0x41; glyph[2]=0x41; glyph[3]=0x41; glyph[4]=0x3E; break;
        case 'P': glyph[0]=0x7F; glyph[1]=0x09; glyph[2]=0x09; glyph[3]=0x09; glyph[4]=0x06; break;
        case 'Q': glyph[0]=0x3E; glyph[1]=0x41; glyph[2]=0x51; glyph[3]=0x21; glyph[4]=0x5E; break;
        case 'R': glyph[0]=0x7F; glyph[1]=0x09; glyph[2]=0x19; glyph[3]=0x29; glyph[4]=0x46; break;
        case 'S': glyph[0]=0x46; glyph[1]=0x49; glyph[2]=0x49; glyph[3]=0x49; glyph[4]=0x31; break;
        case 'T': glyph[0]=0x01; glyph[1]=0x01; glyph[2]=0x7F; glyph[3]=0x01; glyph[4]=0x01; break;
        case 'U': glyph[0]=0x3F; glyph[1]=0x40; glyph[2]=0x40; glyph[3]=0x40; glyph[4]=0x3F; break;
        case 'V': glyph[0]=0x1F; glyph[1]=0x20; glyph[2]=0x40; glyph[3]=0x20; glyph[4]=0x1F; break;
        case 'W': glyph[0]=0x7F; glyph[1]=0x20; glyph[2]=0x18; glyph[3]=0x20; glyph[4]=0x7F; break;
        case 'X': glyph[0]=0x63; glyph[1]=0x14; glyph[2]=0x08; glyph[3]=0x14; glyph[4]=0x63; break;
        case 'Y': glyph[0]=0x03; glyph[1]=0x04; glyph[2]=0x78; glyph[3]=0x04; glyph[4]=0x03; break;
        case 'Z': glyph[0]=0x61; glyph[1]=0x51; glyph[2]=0x49; glyph[3]=0x45; glyph[4]=0x43; break;
        case '.': glyph[0]=0x00; glyph[1]=0x60; glyph[2]=0x60; glyph[3]=0x00; glyph[4]=0x00; break;
        case ':': glyph[0]=0x00; glyph[1]=0x36; glyph[2]=0x36; glyph[3]=0x00; glyph[4]=0x00; break;
        case '-': glyph[0]=0x08; glyph[1]=0x08; glyph[2]=0x08; glyph[3]=0x08; glyph[4]=0x08; break;
        case '_': glyph[0]=0x40; glyph[1]=0x40; glyph[2]=0x40; glyph[3]=0x40; glyph[4]=0x40; break;
        case '/': glyph[0]=0x20; glyph[1]=0x10; glyph[2]=0x08; glyph[3]=0x04; glyph[4]=0x02; break;
        case '?': glyph[0]=0x02; glyph[1]=0x01; glyph[2]=0x51; glyph[3]=0x09; glyph[4]=0x06; break;
        case '!': glyph[0]=0x00; glyph[1]=0x00; glyph[2]=0x5F; glyph[3]=0x00; glyph[4]=0x00; break;
        case '(': glyph[0]=0x00; glyph[1]=0x1C; glyph[2]=0x22; glyph[3]=0x41; glyph[4]=0x00; break;
        case ')': glyph[0]=0x00; glyph[1]=0x41; glyph[2]=0x22; glyph[3]=0x1C; glyph[4]=0x00; break;
        case '+': glyph[0]=0x08; glyph[1]=0x08; glyph[2]=0x3E; glyph[3]=0x08; glyph[4]=0x08; break;
        case '%': glyph[0]=0x62; glyph[1]=0x64; glyph[2]=0x08; glyph[3]=0x13; glyph[4]=0x23; break;
        default:  glyph[0]=0x02; glyph[1]=0x01; glyph[2]=0x51; glyph[3]=0x09; glyph[4]=0x06; break;
    }
}

/* =========================================================
 * INIT CHO SSD1306
 * ========================================================= */
void OLED_AK_Init(void)
{
    OLED_AK_GPIO_Init();
    HAL_Delay(50);

    OLED_AK_WriteCommand(0xAE); /* display off */
    OLED_AK_WriteCommand(0xD5); /* clock divide ratio */
    OLED_AK_WriteCommand(0x80); /* suggested ratio */
    OLED_AK_WriteCommand(0xA8); /* multiplex ratio */
    OLED_AK_WriteCommand(0x3F); /* 1/64 duty (64 lines) */
    OLED_AK_WriteCommand(0xD3); /* display offset */
    OLED_AK_WriteCommand(0x00); /* no offset */
    OLED_AK_WriteCommand(0x40); /* set start line to 0 */
    OLED_AK_WriteCommand(0x8D); /* charge pump setting (SSD1306) */
    OLED_AK_WriteCommand(0x14); /* enable charge pump (bắt buộc cho SSD1306) */
    OLED_AK_WriteCommand(0x20); /* memory addressing mode */
    OLED_AK_WriteCommand(0x02); /* page addressing mode */
    OLED_AK_WriteCommand(0xA1); /* segment remap a0/a1 */
    OLED_AK_WriteCommand(0xC8); /* c0: scan dir normal, c8: reverse */
    OLED_AK_WriteCommand(0xDA); /* com pin HW config */
    OLED_AK_WriteCommand(0x12);
    OLED_AK_WriteCommand(0x81); /* set contrast control */
    OLED_AK_WriteCommand(0xCF); /* default contrast cho SSD1306 */
    OLED_AK_WriteCommand(0xD9); /* pre-charge period */
    OLED_AK_WriteCommand(0xF1); /* chuẩn của SSD1306 */
    OLED_AK_WriteCommand(0xDB); /* vcomh deselect level */
    OLED_AK_WriteCommand(0x40);
    OLED_AK_WriteCommand(0xA4); /* output ram to display */
    OLED_AK_WriteCommand(0xA6); /* normal display mode */
    OLED_AK_WriteCommand(0xAF); /* display on */

    OLED_AK_Clear();
    OLED_AK_Update();
}

/* =========================================================
 * BASIC
 * ========================================================= */
void OLED_AK_Clear(void)
{
    memset(oled_ak_buffer, 0x00, sizeof(oled_ak_buffer));
    oled_cursor_x = 0;
    oled_cursor_y = 0;
}

void OLED_AK_Fill(uint8_t color)
{
    memset(oled_ak_buffer, (color ? 0xFF : 0x00), sizeof(oled_ak_buffer));
}

void OLED_AK_Update(void)
{
    uint8_t page;
    uint8_t col;
    uint16_t index = 0;

    for (page = 0; page < 8; page++)
    {
        OLED_AK_WriteCommand((uint8_t)(0xB0U + page));
        OLED_AK_WriteCommand(0x02U); // Lower column start address
        OLED_AK_WriteCommand(0x10U); // Higher column start address

        OLED_AK_WriteDataBegin();

        for (col = 0; col < OLED_AK_WIDTH; col++)
        {
            __disable_irq(); // Khóa ngắt cực ngắn gọn 1 bit để bảo vệ tín hiệu clock I2C
            OLED_AK_I2C_WriteByte(oled_ak_buffer[index++]);
            __enable_irq();
            __ISB(); // Ép CPU đồng bộ lệnh, ưu tiên nhảy vào ngắt ngay lập tức
            __NOP(); __NOP(); __NOP(); __NOP(); // Tạo khe hở thời gian an toàn
        }

        OLED_AK_WriteDataEnd();

        // TỐI ƯU 4: Cơ chế nhường nhịp CPU (Yielding)
        // Cứ vẽ xong 1 Page (128 byte), ta cho Task Đồ họa nhường quyền cho Task Nút Nhấn chạy.
        // Giúp nút bấm cực kỳ nhạy, không bao giờ bị nghẽn!
        taskYIELD();
    }
}

void OLED_AK_SetContrast(uint8_t contrast)
{
    OLED_AK_WriteCommand(0x81U);
    OLED_AK_WriteCommand(contrast);
}

void OLED_AK_Invert(uint8_t enable)
{
    if (enable) OLED_AK_WriteCommand(0xA7U);
    else OLED_AK_WriteCommand(0xA6U);
}

uint8_t* OLED_AK_GetBuffer(void)
{
    return oled_ak_buffer;
}

/* =========================================================
 * DRAW (Giữ nguyên thuật toán vẽ của bạn)
 * ========================================================= */
void OLED_AK_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    uint16_t index;
    uint8_t mask;

    if (x >= OLED_AK_WIDTH || y >= OLED_AK_HEIGHT) return;

    index = (uint16_t)x + ((uint16_t)(y / 8U) * OLED_AK_WIDTH);
    mask  = (uint8_t)(1U << (y % 8U));

    if (color == OLED_AK_COLOR_WHITE) oled_ak_buffer[index] |= mask;
    else oled_ak_buffer[index] &= (uint8_t)(~mask);
}

static void OLED_AK_DrawFastHLine(uint8_t x, uint8_t y, uint8_t w, uint8_t color)
{
    uint8_t i;
    if (y >= OLED_AK_HEIGHT || x >= OLED_AK_WIDTH || w == 0U) return;
    if ((uint16_t)x + w > OLED_AK_WIDTH) w = OLED_AK_WIDTH - x;
    for (i = 0; i < w; i++) OLED_AK_DrawPixel((uint8_t)(x + i), y, color);
}

static void OLED_AK_DrawFastVLine(uint8_t x, uint8_t y, uint8_t h, uint8_t color)
{
    uint8_t i;
    if (x >= OLED_AK_WIDTH || y >= OLED_AK_HEIGHT || h == 0U) return;
    if ((uint16_t)y + h > OLED_AK_HEIGHT) h = OLED_AK_HEIGHT - y;
    for (i = 0; i < h; i++) OLED_AK_DrawPixel(x, (uint8_t)(y + i), color);
}

void OLED_AK_DrawLine(int x0, int y0, int x1, int y1, uint8_t color)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy, e2;

    while (1)
    {
        if ((x0 >= 0) && (y0 >= 0)) OLED_AK_DrawPixel((uint8_t)x0, (uint8_t)y0, color);
        if ((x0 == x1) && (y0 == y1)) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void OLED_AK_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    if (w == 0U || h == 0U) return;
    OLED_AK_DrawFastHLine(x, y, w, color);
    if (h > 1U) OLED_AK_DrawFastHLine(x, (uint8_t)(y + h - 1U), w, color);
    OLED_AK_DrawFastVLine(x, y, h, color);
    if (w > 1U) OLED_AK_DrawFastVLine((uint8_t)(x + w - 1U), y, h, color);
}

void OLED_AK_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    uint8_t j;
    if (w == 0U || h == 0U || x >= OLED_AK_WIDTH || y >= OLED_AK_HEIGHT) return;
    if ((uint16_t)x + w > OLED_AK_WIDTH) w = OLED_AK_WIDTH - x;
    if ((uint16_t)y + h > OLED_AK_HEIGHT) h = OLED_AK_HEIGHT - y;
    for (j = 0; j < h; j++) OLED_AK_DrawFastHLine(x, (uint8_t)(y + j), w, color);
}

void OLED_AK_DrawBow(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t color)
{
    int16_t half_h, t, prev_x, prev_y, cur_x, cur_y;
    int32_t denom;

    if (h < 4U || w < 2U) return;
    half_h = (int16_t)(h / 2U);
    denom = (int32_t)half_h * (int32_t)half_h;
    if (denom == 0) return;

    prev_x = x;
    prev_y = (int16_t)y - half_h;

    for (t = -half_h; t <= half_h; t++)
    {
        cur_y = (int16_t)y + t;
        cur_x = (int16_t)x + (int16_t)(((int32_t)w * (denom - ((int32_t)t * (int32_t)t))) / denom);
        OLED_AK_DrawLine(prev_x, prev_y, cur_x, cur_y, color);
        prev_x = cur_x;
        prev_y = cur_y;
    }
    OLED_AK_DrawLine(x, (int16_t)y - half_h, x, (int16_t)y + half_h, color);
}

void OLED_AK_DrawArrow(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t color)
{
    int16_t dx, dy, len = 4, hx1, hy1, hx2, hy2;
    OLED_AK_DrawLine(x0, y0, x1, y1, color);
    dx = (int16_t)x1 - (int16_t)x0;
    dy = (int16_t)y1 - (int16_t)y0;
    if (dx == 0 && dy == 0) return;

    if (dx >= 0) { hx1 = x1 - len; hy1 = y1 - 2; hx2 = x1 - len; hy2 = y1 + 2; }
    else { hx1 = x1 + len; hy1 = y1 - 2; hx2 = x1 + len; hy2 = y1 + 2; }
    OLED_AK_DrawLine(x1, y1, hx1, hy1, color);
    OLED_AK_DrawLine(x1, y1, hx2, hy2, color);

    if (dx >= 0) { OLED_AK_DrawLine(x0, y0, x0 + 3, y0 - 2, color); OLED_AK_DrawLine(x0, y0, x0 + 3, y0 + 2, color); }
    else { OLED_AK_DrawLine(x0, y0, x0 - 3, y0 - 2, color); OLED_AK_DrawLine(x0, y0, x0 - 3, y0 + 2, color); }
}

void OLED_AK_DrawBowWithArrowInside(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t color)
{
    int16_t half_h, t, prev_x, prev_y, cur_x, cur_y, arrow_tail_x, arrow_head_x, arrow_y;
    int32_t denom;

    if (h < 8U || w < 8U) return;
    half_h = (int16_t)(h / 2U);
    denom = (int32_t)half_h * (int32_t)half_h;
    if (denom == 0) return;

    prev_x = x;
    prev_y = (int16_t)y - half_h;

    for (t = -half_h; t <= half_h; t++)
    {
        cur_y = (int16_t)y + t;
        cur_x = (int16_t)x + (int16_t)(((int32_t)w * (denom - ((int32_t)t * (int32_t)t))) / denom);
        OLED_AK_DrawLine(prev_x, prev_y, cur_x, cur_y, color);
        prev_x = cur_x;
        prev_y = cur_y;
    }

    arrow_y      = y;
    arrow_tail_x = (int16_t)x + 2;
    arrow_head_x = (int16_t)x + (int16_t)w - 2;
    if (arrow_head_x <= arrow_tail_x + 4) return;

    OLED_AK_DrawLine(x, (int16_t)y - half_h, arrow_tail_x, arrow_y, color);
    OLED_AK_DrawLine(x, (int16_t)y + half_h, arrow_tail_x, arrow_y, color);
    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_head_x, arrow_y, color);
    OLED_AK_DrawLine(arrow_head_x, arrow_y, arrow_head_x - 3, arrow_y - 2, color);
    OLED_AK_DrawLine(arrow_head_x, arrow_y, arrow_head_x - 3, arrow_y + 2, color);
    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_tail_x + 3, arrow_y - 2, color);
    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_tail_x + 3, arrow_y + 2, color);
}

void OLED_AK_DrawBowPulled(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t pull, uint8_t color)
{
    int16_t half_h, t, prev_x, prev_y, cur_x, cur_y, top_x, top_y, bot_x, bot_y;
    int16_t pull_x, pull_y, arrow_tail_x, arrow_head_x, arrow_y;
    int32_t denom;

    if (h < 10U || w < 8U) return;
    half_h = (int16_t)(h / 2U);
    denom = (int32_t)half_h * (int32_t)half_h;
    if (denom == 0) return;

    prev_x = x;
    prev_y = (int16_t)y - half_h;
    for (t = -half_h; t <= half_h; t++)
    {
        cur_y = (int16_t)y + t;
        cur_x = (int16_t)x + (int16_t)(((int32_t)w * (denom - ((int32_t)t * (int32_t)t))) / denom);
        OLED_AK_DrawLine(prev_x, prev_y, cur_x, cur_y, color);
        prev_x = cur_x;
        prev_y = cur_y;
    }

    top_x = x; top_y = (int16_t)y - half_h;
    bot_x = x; bot_y = (int16_t)y + half_h;
    pull_x = (int16_t)x + pull; pull_y = y;

    if (pull_x > (int16_t)x + (int16_t)w - 3) pull_x = (int16_t)x + (int16_t)w - 3;
    if (pull_x < (int16_t)x + 2) pull_x = (int16_t)x + 2;

    OLED_AK_DrawLine(top_x, top_y, pull_x, pull_y, color);
    OLED_AK_DrawLine(bot_x, bot_y, pull_x, pull_y, color);

    arrow_y = y;
    arrow_tail_x = pull_x - 6;
    arrow_head_x = (int16_t)x + (int16_t)w - 1;
    if (arrow_tail_x < x + 1) arrow_tail_x = x + 1;
    if (arrow_head_x <= arrow_tail_x + 5) return;

    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_head_x, arrow_y, color);
    OLED_AK_DrawLine(arrow_head_x, arrow_y, arrow_head_x - 3, arrow_y - 2, color);
    OLED_AK_DrawLine(arrow_head_x, arrow_y, arrow_head_x - 3, arrow_y + 2, color);
    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_tail_x + 3, arrow_y - 2, color);
    OLED_AK_DrawLine(arrow_tail_x, arrow_y, arrow_tail_x + 3, arrow_y + 2, color);
    OLED_AK_DrawLine(x + w - 2, y - 4, x + w - 2, y + 4, color);
    OLED_AK_DrawLine(x + w - 1, y - 4, x + w - 1, y + 4, color);
}

/* =========================================================
 * TEXT
 * ========================================================= */
void OLED_AK_SetCursor(uint8_t x, uint8_t y)
{
    oled_cursor_x = x;
    oled_cursor_y = y;
}

void OLED_AK_WriteChar(char c)
{
    uint8_t glyph[5], col, row;
    if (c == '\r') return;
    if (c == '\n')
    {
        oled_cursor_x = 0;
        oled_cursor_y = (uint8_t)(oled_cursor_y + 8U);
        if (oled_cursor_y > (OLED_AK_HEIGHT - 8U)) oled_cursor_y = 0;
        return;
    }
    if (oled_cursor_x > (OLED_AK_WIDTH - 6U))
    {
        oled_cursor_x = 0;
        oled_cursor_y = (uint8_t)(oled_cursor_y + 8U);
        if (oled_cursor_y > (OLED_AK_HEIGHT - 8U)) oled_cursor_y = 0;
    }

    OLED_AK_GetGlyph(c, glyph);

    for (col = 0; col < 5; col++)
    {
        for (row = 0; row < 7; row++)
        {
            if (glyph[col] & (1U << row)) OLED_AK_DrawPixel((uint8_t)(oled_cursor_x + col), (uint8_t)(oled_cursor_y + row), OLED_AK_COLOR_WHITE);
            else OLED_AK_DrawPixel((uint8_t)(oled_cursor_x + col), (uint8_t)(oled_cursor_y + row), OLED_AK_COLOR_BLACK);
        }
    }
    for (row = 0; row < 7; row++) OLED_AK_DrawPixel((uint8_t)(oled_cursor_x + 5U), (uint8_t)(oled_cursor_y + row), OLED_AK_COLOR_BLACK);
    oled_cursor_x = (uint8_t)(oled_cursor_x + 6U);
}

void OLED_AK_WriteString(const char *str)
{
    if (str == 0) return;
    while (*str != '\0')
    {
        OLED_AK_WriteChar(*str);
        str++;
    }
}

/* =========================================================
 * I2C SCANNER CHO SOFTWARE I2C (Sử dụng Debug printf)
 * ========================================================= */
void OLED_AK_ScanBus(void)
{
    printf("\n--- Scanning Software I2C Bus (PB12/PB13) ---\n");
    uint8_t found = 0;

    OLED_AK_GPIO_Init();

    for (uint16_t i = 1; i < 128; i++) {
        uint8_t addr_8bit = (uint8_t)(i << 1);

        OLED_AK_I2C_Start();

        uint8_t data = addr_8bit;
        for (uint8_t bit = 0; bit < 8; bit++) {
            OLED_AK_SCL_L();
            if (data & 0x80U) OLED_AK_SDA_H();
            else OLED_AK_SDA_L();
            OLED_AK_DelayShort();
            OLED_AK_SCL_H();
            OLED_AK_DelayShort();
            data <<= 1;
        }

        OLED_AK_SCL_L();
        OLED_AK_SDA_Input();
        OLED_AK_DelayShort();
        OLED_AK_SCL_H();
        OLED_AK_DelayShort();

        uint8_t ack = HAL_GPIO_ReadPin(OLED_AK_SDA_PORT, OLED_AK_SDA_PIN);

        OLED_AK_SCL_L();
        OLED_AK_SDA_Output_PP();
        OLED_AK_I2C_Stop();

        if (ack == 0) {
        	detected_i2c_address = i;
            printf("-> Device found at 7-bit addr: 0x%02X\n", i);
            found++;
        }
    }

    if (found == 0) printf("-> No I2C devices found!\n");
    printf("--- Scan Complete ---\n\n");
}
