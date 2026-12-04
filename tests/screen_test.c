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
    MonitorScreen_Render(&frame, (CpuReading){.state = CPU_WAIT});
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 0, 25) == 0);
    CHECK(is_set(&frame, 41, 25));
    CHECK(!is_set(&frame, 43, 25));
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 25, 39) > 60);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 39, OLED_HEIGHT) == 0);
    return true;
}

static bool timeout_draws_the_same_clean_screen_after_old_numbers(void)
{
    OledFrame frame = {0};
    OledFrame expected = {0};
    MonitorScreen_Render(&frame, (CpuReading){.state = CPU_LIVE, .sample = {100, 125}});
    CHECK(lit_pixels(&frame, 0, 63, 27, 41) > 100);
    CHECK(lit_pixels(&frame, 65, OLED_WIDTH, 27, 41) > 100);

    MonitorScreen_Render(&expected, (CpuReading){.state = CPU_NO_DATA});
    MonitorScreen_Render(&frame, (CpuReading){.state = CPU_NO_DATA, .sample = {100, 125}});
    CHECK(memcmp(&frame, &expected, sizeof(frame)) == 0);
    CHECK(is_set(&frame, 23, 25));
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 0, 25) == 0);
    CHECK(lit_pixels(&frame, 0, OLED_WIDTH, 39, OLED_HEIGHT) == 0);
    return true;
}

int main(void)
{
    bool wait_ok = shows_wait_at_startup();
    bool timeout_ok = timeout_draws_the_same_clean_screen_after_old_numbers();
    printf("OLED screen rendering: %u/2 passed\n", (wait_ok ? 1u : 0u) + (timeout_ok ? 1u : 0u));
    return wait_ok && timeout_ok ? 0 : 1;
}
