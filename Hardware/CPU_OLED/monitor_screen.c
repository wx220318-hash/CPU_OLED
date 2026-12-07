#include "monitor_screen.h"

#include <stdio.h>

#include "tft_lcd.h"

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
    {'G', {0x3e, 0x41, 0x49, 0x49, 0x7a}},
    {'I', {0x00, 0x41, 0x7f, 0x41, 0x00}},
    {'L', {0x7f, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7f, 0x02, 0x0c, 0x02, 0x7f}},
    {'N', {0x7f, 0x02, 0x04, 0x08, 0x7f}},
    {'O', {0x3e, 0x41, 0x41, 0x41, 0x3e}},
    {'P', {0x7f, 0x09, 0x09, 0x09, 0x06}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'T', {0x01, 0x01, 0x7f, 0x01, 0x01}},
    {'U', {0x3f, 0x40, 0x40, 0x40, 0x3f}},
    {'W', {0x7f, 0x20, 0x18, 0x20, 0x7f}},
    {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
    {'H', {0x7f, 0x08, 0x08, 0x08, 0x7f}},
    {'R', {0x7f, 0x09, 0x19, 0x29, 0x46}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}},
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


#define COLOR_BACKGROUND TFT_RGB565(12, 18, 27)
#define COLOR_CARD       TFT_RGB565(25, 36, 49)
#define COLOR_PLOT       TFT_RGB565(16, 25, 36)
#define COLOR_GRID       TFT_RGB565(44, 62, 79)
#define COLOR_TEXT       TFT_RGB565(242, 247, 251)
#define COLOR_SECONDARY  TFT_RGB565(159, 180, 198)
#define COLOR_CPU        TFT_RGB565(57, 215, 244)
#define COLOR_GPU        TFT_RGB565(191, 162, 248)
#define COLOR_ROOM       TFT_RGB565(99, 223, 169)

enum {
    CARD_TOP = 8,
    CARD_HEIGHT = 84,
    CARD_WIDTH = 96,
    CPU_LEFT = 8,
    GPU_LEFT = 112,
    ROOM_LEFT = 216,
    CHART_LEFT = 8,
    CHART_TOP = 100,
    CHART_WIDTH = 304,
    CHART_HEIGHT = 132,
    PLOT_LEFT = 43,
    PLOT_RIGHT = 302,
    PLOT_TOP = 128,
    PLOT_BOTTOM = 208,
};

static void draw_text(unsigned x, unsigned y, const char *text, unsigned scale, uint16_t color)
{
    for (; *text != '\0'; ++text) {
        const uint8_t *columns = glyph_columns(*text);
        for (unsigned row = 0; row < GLYPH_HEIGHT; ++row) {
            const unsigned mask = 1u << row;
            unsigned column = 0;
            while (column < GLYPH_WIDTH) {
                if ((columns[column] & mask) == 0) {
                    ++column;
                    continue;
                }
                const unsigned start = column;
                do {
                    ++column;
                } while (column < GLYPH_WIDTH && (columns[column] & mask) != 0);
                TftLcd_FillRect(x + start * scale, y + row * scale,
                                (column - start) * scale, scale, color);
            }
        }
        x += CHARACTER_STEP * scale;
    }
}

static void draw_card(unsigned left, const char *label, uint16_t accent)
{
    TftLcd_FillRect(left, CARD_TOP, CARD_WIDTH, CARD_HEIGHT, COLOR_CARD);
    TftLcd_FillRect(left, CARD_TOP, CARD_WIDTH, 2, accent);
    draw_text(left + 8, 17, label, 2, accent);
}

void MonitorScreen_DrawBase(void)
{
    TftLcd_FillRect(0, 0, TFT_LCD_WIDTH, TFT_LCD_HEIGHT, COLOR_BACKGROUND);
    draw_card(CPU_LEFT, "CPU", COLOR_CPU);
    draw_card(GPU_LEFT, "GPU", COLOR_GPU);
    draw_card(ROOM_LEFT, "ROOM", COLOR_ROOM);
    TftLcd_FillRect(CHART_LEFT, CHART_TOP, CHART_WIDTH, CHART_HEIGHT, COLOR_CARD);
    draw_text(15, 109, "CPU LOAD %", 1, COLOR_TEXT);
    draw_text(16, PLOT_TOP - 3, "100", 1, COLOR_SECONDARY);
    draw_text(22, (PLOT_TOP + PLOT_BOTTOM) / 2 - 3, "50", 1, COLOR_SECONDARY);
    draw_text(28, PLOT_BOTTOM - 3, "0", 1, COLOR_SECONDARY);
    draw_text(PLOT_LEFT, 218, "-60S", 1, COLOR_SECONDARY);
    draw_text((PLOT_LEFT + PLOT_RIGHT) / 2 - 11, 218, "-30S", 1, COLOR_SECONDARY);
    draw_text(PLOT_RIGHT - 16, 218, "NOW", 1, COLOR_SECONDARY);
}

static void clear_card_values(unsigned left)
{
    TftLcd_FillRect(left + 4, 33, CARD_WIDTH - 8, 55, COLOR_CARD);
}

static void draw_missing(unsigned left, bool waiting)
{
    draw_text(left + 7, 49, waiting ? "WAIT" : "NO DATA", 2, COLOR_SECONDARY);
}

void MonitorScreen_DrawDevice(TelemetryDevice device, TelemetryReading reading)
{
    const unsigned left = device == TELEMETRY_CPU ? CPU_LEFT : GPU_LEFT;
    clear_card_values(left);
    if (reading.state != TELEMETRY_LIVE) {
        draw_missing(left, reading.state == TELEMETRY_WAIT);
        return;
    }

    char usage[5];
    char temperature[6];
    (void)snprintf(usage, sizeof(usage), "%u%%", (unsigned)reading.sample.usage_percent);
    (void)snprintf(temperature, sizeof(temperature), "%u\x7f" "C",
                   (unsigned)reading.sample.temperature_celsius);
    draw_text(left + 8, 38, usage, 3, COLOR_TEXT);
    draw_text(left + 8, 67, temperature, 2, COLOR_SECONDARY);
}

void MonitorScreen_DrawRoom(Dht11Reading reading)
{
    clear_card_values(ROOM_LEFT);
    if (reading.state != DHT11_LIVE) {
        draw_missing(ROOM_LEFT, reading.state == DHT11_WAIT);
        return;
    }

    const int value = reading.temperature_tenths;
    const unsigned temperature = (unsigned)(value < 0 ? -value : value);
    const unsigned humidity = reading.humidity_tenths;
    char temperature_text[12];
    char humidity_text[8];
    (void)snprintf(temperature_text, sizeof(temperature_text), "%s%u.%u\x7f" "C",
                   value < 0 ? "-" : "", temperature / 10u, temperature % 10u);
    (void)snprintf(humidity_text, sizeof(humidity_text), "%u.%u%%", humidity / 10u, humidity % 10u);
    draw_text(ROOM_LEFT + 8, 39, temperature_text, 2, COLOR_TEXT);
    draw_text(ROOM_LEFT + 7, 71, "RH", 1, COLOR_SECONDARY);
    draw_text(ROOM_LEFT + 22, 67, humidity_text, 2, COLOR_TEXT);
}

static void draw_segment(unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned previous_y = y0;
    for (unsigned x = x0 + 1u; x <= x1; ++x) {
        const int delta_y = (int)y1 - (int)y0;
        const unsigned y = (unsigned)((int)y0 + delta_y * (int)(x - x0) / (int)(x1 - x0));
        const unsigned top = y < previous_y ? y : previous_y;
        const unsigned bottom = y > previous_y ? y : previous_y;
        TftLcd_FillRect(x, top, 1, bottom - top + 1u, COLOR_CPU);
        previous_y = y;
    }
}

void MonitorScreen_DrawHistory(const CpuHistory *history)
{
    const unsigned width = PLOT_RIGHT - PLOT_LEFT + 1;
    const unsigned height = PLOT_BOTTOM - PLOT_TOP + 1;
    const unsigned middle_x = (PLOT_LEFT + PLOT_RIGHT) / 2;
    const unsigned middle_y = (PLOT_TOP + PLOT_BOTTOM) / 2;
    TftLcd_FillRect(PLOT_LEFT, PLOT_TOP, width, height, COLOR_PLOT);
    TftLcd_FillRect(PLOT_LEFT, PLOT_TOP, width, 1, COLOR_GRID);
    TftLcd_FillRect(PLOT_LEFT, middle_y, width, 1, COLOR_GRID);
    TftLcd_FillRect(PLOT_LEFT, PLOT_BOTTOM, width, 1, COLOR_GRID);
    TftLcd_FillRect(PLOT_LEFT, PLOT_TOP, 1, height, COLOR_GRID);
    TftLcd_FillRect(middle_x, PLOT_TOP, 1, height, COLOR_GRID);
    TftLcd_FillRect(PLOT_RIGHT, PLOT_TOP, 1, height, COLOR_GRID);

    unsigned previous_x = 0;
    unsigned previous_y = 0;
    bool previous_valid = false;
    for (unsigned index = 0; index < CPU_HISTORY_SECONDS; ++index) {
        const uint8_t usage = CpuHistory_At(history, index);
        if (usage == CPU_HISTORY_GAP) {
            previous_valid = false;
            continue;
        }
        const unsigned x = PLOT_LEFT + index * (width - 1) / (CPU_HISTORY_SECONDS - 1u);
        const unsigned y = PLOT_BOTTOM - (usage * (height - 1) + 50u) / 100u;
        if (previous_valid) {
            draw_segment(previous_x, previous_y, x, y);
        } else {
            TftLcd_FillRect(x, y, 1, 1, COLOR_CPU);
        }
        previous_x = x;
        previous_y = y;
        previous_valid = true;
    }
}
