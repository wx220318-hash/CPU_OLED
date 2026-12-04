#ifndef OLED_FRAME_H
#define OLED_FRAME_H

#include <stdint.h>

enum {
    OLED_WIDTH = 128,
    OLED_HEIGHT = 64,
    OLED_PAGE_COUNT = OLED_HEIGHT / 8
};

typedef struct {
    uint8_t pages[OLED_PAGE_COUNT][OLED_WIDTH];
} OledFrame;

#endif
