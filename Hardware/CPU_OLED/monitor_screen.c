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
    {'G', {0x3e, 0x41, 0x49, 0x49, 0x7a}},
    {'I', {0x00, 0x41, 0x7f, 0x41, 0x00}},
    {'L', {0x7f, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7f, 0x02, 0x0c, 0x02, 0x7f}},
    {'N', {0x7f, 0x02, 0x04, 0x08, 0x7f}},
    {'O', {0x3e, 0x41, 0x41, 0x41, 0x3e}},
    {'P', {0x7f, 0x09, 0x09, 0x09, 0x06}},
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

enum {
    LABEL_WIDTH = 21,
    LOAD_LEFT = 23,
    LOAD_WIDTH = 46,
    TEMPERATURE_LEFT = 70,
    TEMPERATURE_WIDTH = 58
};

static void draw_reading(OledFrame *frame, const char *label, unsigned y, TelemetryReading reading)
{
    char usage[5] = "--";
    char temperature[6] = "--";
    if (reading.state == TELEMETRY_LIVE) {
        (void)snprintf(usage, sizeof(usage), "%u%%", (unsigned)reading.sample.usage_percent);
        (void)snprintf(temperature, sizeof(temperature), "%u\x7f" "C",
                       (unsigned)reading.sample.temperature_celsius);
    }

    draw_centered(frame, 0, LABEL_WIDTH, y + 3u, label, 1);
    draw_centered(frame, LOAD_LEFT, LOAD_WIDTH, y, usage, 2);
    draw_centered(frame, TEMPERATURE_LEFT, TEMPERATURE_WIDTH, y, temperature, 2);
}

void MonitorScreen_Render(OledFrame *frame, const TelemetryReading readings[TELEMETRY_DEVICE_COUNT])
{
    memset(frame, 0, sizeof(*frame));
    const TelemetryReading cpu = readings[TELEMETRY_CPU];
    const TelemetryReading gpu = readings[TELEMETRY_GPU];
    if (cpu.state != TELEMETRY_LIVE && gpu.state != TELEMETRY_LIVE) {
        const bool waiting = cpu.state == TELEMETRY_WAIT || gpu.state == TELEMETRY_WAIT;
        draw_centered(frame, 0, OLED_WIDTH, 25, waiting ? "WAIT" : "NO DATA", 2);
        return;
    }

    draw_centered(frame, LOAD_LEFT, LOAD_WIDTH, 3, "LOAD", 1);
    draw_centered(frame, TEMPERATURE_LEFT, TEMPERATURE_WIDTH, 3, "TEMP", 1);
    draw_reading(frame, "CPU", 18, cpu);
    draw_reading(frame, "GPU", 42, gpu);
    for (unsigned x = 0; x < OLED_WIDTH; ++x) {
        set_pixel(frame, x, 13);
        set_pixel(frame, x, 36);
    }
}

void MonitorScreen_RenderRoom(OledFrame *frame, Dht11Reading reading)
{
    memset(frame, 0, sizeof(*frame));
    draw_centered(frame, 0, OLED_WIDTH, 3, "ROOM", 1);
    for (unsigned x = 0; x < OLED_WIDTH; ++x) {
        set_pixel(frame, x, 13);
    }
    if (reading.state != DHT11_LIVE) {
        draw_centered(frame, 0, OLED_WIDTH, 30, reading.state == DHT11_WAIT ? "WAIT" : "NO DATA", 2);
        return;
    }

    const int signed_temperature = reading.temperature_tenths;
    const unsigned temperature = (unsigned)(signed_temperature < 0
        ? -signed_temperature : signed_temperature);
    const unsigned humidity = reading.humidity_tenths;
    char temperature_text[12];
    char humidity_text[8];

    (void)snprintf(temperature_text, sizeof(temperature_text), "%s%u.%u\x7f" "C",
                   signed_temperature < 0 ? "-" : "", temperature / 10u, temperature % 10u);
    (void)snprintf(humidity_text, sizeof(humidity_text), "%u.%u%%", humidity / 10u, humidity % 10u);
    draw_centered(frame, 0, 32, 21, "TEMP", 1);
    draw_centered(frame, 36, 92, 18, temperature_text, 2);
    draw_centered(frame, 0, 32, 45, "HUM", 1);
    draw_centered(frame, 36, 92, 42, humidity_text, 2);
    for (unsigned x = 0; x < OLED_WIDTH; ++x) {
        set_pixel(frame, x, 36);
    }
}
