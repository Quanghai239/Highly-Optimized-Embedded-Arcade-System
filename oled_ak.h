#ifndef __OLED_AK_H
#define __OLED_AK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32l1xx_hal.h"
#include <stdint.h>

/* =========================================================
 * OLED SSD1306 0.96 inch (AK Base Kit STM32L151)
 * - Software I2C / bit-bang Open-Drain
 * - PB13 = SCL
 * - PB12 = SDA
 * - OLED 128x64 chuẩn SSD1306
 * ========================================================= */

#define OLED_AK_WIDTH           128U
#define OLED_AK_HEIGHT          64U
#define OLED_AK_BUFFER_SIZE     (OLED_AK_WIDTH * OLED_AK_HEIGHT / 8U)

#define OLED_AK_COLOR_BLACK     0U
#define OLED_AK_COLOR_WHITE     1U

/* OLED onboard AK Base Kit */
#define OLED_AK_SCL_PORT        GPIOB
#define OLED_AK_SCL_PIN         GPIO_PIN_13

#define OLED_AK_SDA_PORT        GPIOB
#define OLED_AK_SDA_PIN         GPIO_PIN_12

/* Địa chỉ I2C của SSD1306
 * 0x78 nếu chân SA0 nối GND, 0x7A nếu nối VCC
 */
#define OLED_AK_I2C_ADDR_8BIT   0x78U

/* =========================================================
 * BASIC
 * ========================================================= */
void OLED_AK_Init(void);
void OLED_AK_Clear(void);
void OLED_AK_Fill(uint8_t color);
void OLED_AK_Update(void);
void OLED_AK_SetContrast(uint8_t contrast);
void OLED_AK_Invert(uint8_t enable);
uint8_t* OLED_AK_GetBuffer(void);

/* =========================================================
 * DRAW
 * ========================================================= */
void OLED_AK_DrawPixel(uint8_t x, uint8_t y, uint8_t color);
void OLED_AK_DrawLine(int x0, int y0, int x1, int y1, uint8_t color);
void OLED_AK_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_AK_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_AK_DrawBow(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t color);
void OLED_AK_DrawArrow(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t color);
void OLED_AK_DrawBowWithArrowInside(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t color);
void OLED_AK_DrawBowPulled(uint8_t x, uint8_t y, uint8_t h, uint8_t w, uint8_t pull, uint8_t color);
void OLED_AK_DrawNewBow(uint8_t x, uint8_t y, uint8_t color) ;
void OLED_AK_DrawNewBowPulled(uint8_t x, uint8_t y, uint8_t color);
void OLED_AK_DrawNewArrow(uint8_t x, uint8_t y, uint8_t color);
void OLED_AK_DrawMeteoroid(uint8_t x, uint8_t y, uint8_t color);
void OLED_AK_DrawBang(uint8_t x, uint8_t y, uint8_t color);

/* =========================================================
 * TEXT
 * ========================================================= */
void OLED_AK_SetCursor(uint8_t x, uint8_t y);
void OLED_AK_WriteChar(char c);
void OLED_AK_WriteString(const char *str);

/* =========================================================
 * UTILS
 * ========================================================= */
void OLED_AK_ScanBus(void);

#ifdef __cplusplus
}
#endif

#endif /* __OLED_AK_H */
