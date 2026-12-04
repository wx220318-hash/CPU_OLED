#ifndef SSD1306_H
#define SSD1306_H

#include <stdbool.h>
#include "stm32f1xx_hal.h"
#include "oled_frame.h"

typedef struct {
    I2C_HandleTypeDef *bus;
    uint16_t address;
    bool visible;
} Ssd1306;

bool Ssd1306_Connect(Ssd1306 *display, I2C_HandleTypeDef *bus);
bool Ssd1306_Write(Ssd1306 *display, const OledFrame *frame, bool hide_previous);

#endif
