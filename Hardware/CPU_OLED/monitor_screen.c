#include "monitor_screen.h"

#include <stdio.h>
#include <string.h>

enum { GLYPH_WIDTH = 5, GLYPH_HEIGHT = 7, CHARACTER_STEP = GLYPH_WIDTH + 1 };

static const struct {
    char symbol;
    uint8_t columns[GLYPH_WIDTH];
} font[] = {
    {'0', {0x3e, 0x41, 0x41, 0x41, 0x3e}},
    {'1', {0x00, 0x42, 0x7f, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
    {'3', {0x41, 0x49, 0x49, 0x49, 0x36}},
    {'4', {0x18, 0x14, 0x12, 0x7f, 0x10}},
    {'5', {0x4f, 0x49, 0x49, 0x49, 0x31}},
    {'6', {0x3c, 0x4a, 0x49, 0x49, 0x30}},
    {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
    {'9', {0x06, 0x49, 0x49, 0x29, 0x1e}},
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}},
    {'A', {0x7e, 0x09, 0x09, 0x09, 0x7e}},
    {'C', {0x3e, 0x41, 0x41, 0x41, 0x22}},
    {'D', {0x7f, 0x41, 0x41, 0x41, 0x3e}},
    {'E', {0x7f, 0x49, 0x49, 0x49, 0x41}},
    {'I', {0x00, 0x41, 0x7f, 0x41, 0x00}},
    {'L', {0x7f, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7f, 0x02, 0x0c, 0x02, 0x7f}},
    {'N', {0x7f, 0x02, 0x04, 0x08, 0x7f}},
    {'O', {0x3e, 0x41, 0x41, 0x41, 0x3e}},
    {'P', {0x7f, 0x09, 0x09, 0x09, 0x06}},
    {'T', {0x01, 0x01, 0x7f, 0x01, 0x01}},
    {'U', {0x3f, 0x40, 0x40, 0x40, 0x3f}},
    {'W', {0x7f, 0x20, 0x18, 0x20, 0x7f}},
    {'%', {0x43, 0x33, 0x08, 0x66, 0x61}},
    {'\x7f', {0x06, 0x09, 0x09, 0x06, 0x00}},
};

static const uint8_t *glyph_columns(char symbol)
{
    for (size_t index = 0; index < sizeof(font) / sizeof(font[0]); ++index) {
        if (font[index].symbol == symbol) {
            return font[index].columns;
        }
    }
    static const uint8_t blank[GLYPH_WIDTH] = {0};
    return blank;
}

static void set_pixel(OledFrame *frame, unsigned x, unsigned y)
{
    frame->pages[y / 8u][x] |= (uint8_t)(1u << (y % 8u));
}

static void draw_glyph(OledFrame *frame, unsigned x, unsigned y, char symbol, unsigned scale)
{
    const uint8_t *columns = glyph_columns(symbol);
    for (unsigned column = 0; column < GLYPH_WIDTH; ++column) {
        for (unsigned row = 0; row < GLYPH_HEIGHT; ++row) {
            if ((columns[column] & (1u << row)) == 0) {
                continue;
            }
            for (unsigned dy = 0; dy < scale; ++dy) {
                for (unsigned dx = 0; dx < scale; ++dx) {
                    set_pixel(frame, x + column * scale + dx, y + row * scale + dy);
                }
            }
        }
    }
}

static void draw_centered(OledFrame *frame, unsigned left, unsigned region_width, unsigned y,
                          const char *text, unsigned scale)
{
    const unsigned length = (unsigned)strlen(text);
    const unsigned width = (length * CHARACTER_STEP - 1u) * scale;
    unsigned x = left + (region_width - width) / 2u;
    for (; *text != '\0'; ++text) {
        draw_glyph(frame, x, y, *text, scale);
        x += CHARACTER_STEP * scale;
    }
}

void MonitorScreen_Render(OledFrame *frame, CpuReading reading)
{
    memset(frame, 0, sizeof(*frame));
    if (reading.state != CPU_LIVE) {
        const char *message = reading.state == CPU_WAIT ? "WAIT" : "NO DATA";
        draw_centered(frame, 0, OLED_WIDTH, 25, message, 2);
        return;
    }

    char usage[5];
    char temperature[6];
    (void)snprintf(usage, sizeof(usage), "%u%%", (unsigned)reading.sample.usage_percent);
    (void)snprintf(temperature, sizeof(temperature), "%u\x7f" "C", (unsigned)reading.sample.temperature_celsius);

    draw_centered(frame, 0, 63, 9, "CPU LOAD", 1);
    draw_centered(frame, 65, 63, 9, "TEMP", 1);
    draw_centered(frame, 0, 63, 27, usage, 2);
    draw_centered(frame, 65, 63, 27, temperature, 2);
    for (unsigned y = 9; y <= 40; ++y) {
        set_pixel(frame, 63, y);
    }
}
