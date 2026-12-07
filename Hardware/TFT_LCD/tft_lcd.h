#ifndef TFT_LCD_H
#define TFT_LCD_H

#include <stdint.h>

enum { TFT_LCD_WIDTH = 320, TFT_LCD_HEIGHT = 240 };

typedef enum {
    TFT_LCD_NONE = 0,
    TFT_LCD_ILI9341 = 0x9341,
    TFT_LCD_ST7789 = 0x7789,
} TftLcdController;

#define TFT_RGB565(r, g, b) ((uint16_t)((((r) & 0xf8u) << 8u) | (((g) & 0xfcu) << 3u) | ((b) >> 3u)))

TftLcdController TftLcd_Initialize(void);
void TftLcd_EnableBacklight(void);
void TftLcd_FillRect(unsigned x, unsigned y, unsigned width, unsigned height, uint16_t color);

#endif
