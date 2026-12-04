#include "monitor_screen.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        return false; \
    } \
} while (0)

static bool is_set(const OledFrame *frame, unsigned x, unsigned y)
{
    return (frame->pages[y / 8][x] & (1u << (y % 8))) != 0;
}

static unsigned lit_pixels(const OledFrame *frame, unsigned x0, unsigned x1,
                           unsigned y0, unsigned y1)
{
    unsigned count = 0;
    for (unsigned y = y0; y < y1; ++y) {
        for (unsigned x = x0; x < x1; ++x) {
            count += is_set(frame, x, y) ? 1u : 0u;
        }
    }
    return count;
}

static bool shows_wait_at_startup(void)
{
    OledFrame frame;
    memset(&frame, 0xFF, sizeof(frame));
    const TelemetryReading waiting[TELEMETRY_DEVICE_COUNT] = {
        {.state = TELEMETRY_WAIT}, {.state = TELEMETRY_WAIT}
    };
    MonitorScreen_Render(&frame, waiting);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 0, 25) == 0);
    CHECK(is_set(&frame, 41, 25));
    CHECK(!is_set(&frame, 43, 25));
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 25, 39) > 60);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 39, OLED_HEIGHT) == 0);
    return true;
}

static bool both_rows_fit_maximum_values(void)
{
    OledFrame frame;
    const TelemetryReading readings[TELEMETRY_DEVICE_COUNT] = {
        {.state = TELEMETRY_LIVE, .sample = {100, 125}},
        {.state = TELEMETRY_LIVE, .sample = {100, 125}}
    };
    MonitorScreen_Render(&frame, readings);
    CHECK(lit_pixels(&frame, 23, 69, 18, 32) > 100);
    CHECK(lit_pixels(&frame, 70, OLED_WIDTH, 18, 32) > 100);
    CHECK(lit_pixels(&frame, 23, 69, 42, 56) > 100);
    CHECK(lit_pixels(&frame, 70, OLED_WIDTH, 42, 56) > 100);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 56, OLED_HEIGHT) == 0);
    return true;
}

static bool stale_gpu_values_become_two_placeholders_with_cpu_still_live(void)
{
    OledFrame frame;
    TelemetryReading readings[TELEMETRY_DEVICE_COUNT] = {
        {.state = TELEMETRY_LIVE, .sample = {37, 56}},
        {.state = TELEMETRY_LIVE, .sample = {72, 64}}
    };
    MonitorScreen_Render(&frame, readings);
    OledFrame live = frame;
    readings[TELEMETRY_GPU].state = TELEMETRY_NO_DATA;
    MonitorScreen_Render(&frame, readings);
    CHECK(memcmp(frame.pages, live.pages, sizeof(frame.pages[0]) * 4) == 0);
    CHECK(lit_pixels(&frame, 23, 69, 42, 56) == 40);
    CHECK(lit_pixels(&frame, 70, OLED_WIDTH, 42, 56) == 40);
    CHECK(is_set(&frame, 35, 48));
    CHECK(is_set(&frame, 88, 48));
    return true;
}

static bool full_timeout_replaces_all_old_values(void)
{
    OledFrame frame;
    OledFrame expected;
    TelemetryReading readings[TELEMETRY_DEVICE_COUNT] = {
        {.state = TELEMETRY_LIVE, .sample = {100, 125}},
        {.state = TELEMETRY_LIVE, .sample = {100, 125}}
    };
    const TelemetryReading expired[TELEMETRY_DEVICE_COUNT] = {
        {.state = TELEMETRY_NO_DATA}, {.state = TELEMETRY_NO_DATA}
    };
    MonitorScreen_Render(&frame, readings);
    readings[TELEMETRY_CPU].state = TELEMETRY_NO_DATA;
    readings[TELEMETRY_GPU].state = TELEMETRY_NO_DATA;
    MonitorScreen_Render(&frame, readings);
    MonitorScreen_Render(&expected, expired);
    CHECK(memcmp(&frame, &expected, sizeof(frame)) == 0);
    CHECK(is_set(&frame, 23, 25));
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 0, 25) == 0);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 39, OLED_HEIGHT) == 0);
    return true;
}

int main(void)
{
    const bool tests[] = { shows_wait_at_startup(), both_rows_fit_maximum_values(),
                           stale_gpu_values_become_two_placeholders_with_cpu_still_live(),
                           full_timeout_replaces_all_old_values() };
    unsigned passed = 0;
    for (size_t index = 0; index < sizeof(tests) / sizeof(tests[0]); ++index) {
        passed += tests[index] ? 1u : 0u;
    }
    printf("OLED screen rendering: %u/%zu passed\n", passed, sizeof(tests) / sizeof(tests[0]));
    return passed == sizeof(tests) / sizeof(tests[0]) ? 0 : 1;
}
