#include "monitor_screen.h"
#include "tft_lcd.h"

#include <stdio.h>

#define EXPECT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static uint16_t frame[TFT_LCD_HEIGHT][TFT_LCD_WIDTH];
static bool invalid_rectangle;

void TftLcd_FillRect(unsigned x, unsigned y, unsigned width, unsigned height, uint16_t color)
{
    if (x >= TFT_LCD_WIDTH || y >= TFT_LCD_HEIGHT || width > TFT_LCD_WIDTH - x ||
        height > TFT_LCD_HEIGHT - y || width == 0 || height == 0) {
        invalid_rectangle = true;
        return;
    }
    for (unsigned row = y; row < y + height; ++row) {
        for (unsigned col = x; col < x + width; ++col) {
            frame[row][col] = color;
        }
    }
}

static unsigned color_count(unsigned x, unsigned y, unsigned width, unsigned height, uint16_t color)
{
    unsigned count = 0;
    for (unsigned row = y; row < y + height; ++row) {
        for (unsigned col = x; col < x + width; ++col) {
            if (frame[row][col] == color) {
                ++count;
            }
        }
    }
    return count;
}

int main(void)
{
    const uint16_t text = TFT_RGB565(242, 247, 251);
    const uint16_t cyan = TFT_RGB565(57, 215, 244);
    MonitorScreen_DrawBase();
    MonitorScreen_DrawDevice(TELEMETRY_CPU, (TelemetryReading){TELEMETRY_LIVE, {100, 57}});
    MonitorScreen_DrawDevice(TELEMETRY_GPU, (TelemetryReading){TELEMETRY_LIVE, {68, 74}});
    MonitorScreen_DrawRoom((Dht11Reading){DHT11_LIVE, -200, 1000});

    EXPECT(color_count(8, 33, 96, 55, text) > 0);
    EXPECT(color_count(112, 33, 96, 55, text) > 0);
    EXPECT(color_count(216, 33, 96, 55, text) > 0);
    MonitorScreen_DrawDevice(TELEMETRY_CPU, (TelemetryReading){.state = TELEMETRY_NO_DATA});
    EXPECT(color_count(8, 33, 96, 55, text) == 0);
    EXPECT(color_count(112, 33, 96, 55, text) > 0);
    EXPECT(color_count(216, 33, 96, 55, text) > 0);
    MonitorScreen_DrawRoom((Dht11Reading){.state = DHT11_WAIT});
    EXPECT(color_count(216, 33, 96, 55, text) == 0);

    CpuHistory history;
    CpuHistory_Start(&history, 0);
    EXPECT(CpuHistory_Record(&history, 0, 0));
    EXPECT(CpuHistory_Advance(&history, 1000));
    EXPECT(CpuHistory_Record(&history, 100, 1000));
    EXPECT(CpuHistory_Advance(&history, 3000));
    EXPECT(CpuHistory_Record(&history, 50, 3000));
    MonitorScreen_DrawHistory(&history);
    EXPECT(frame[208][288] == cyan);
    EXPECT(frame[128][293] == cyan);
    EXPECT(frame[168][302] == cyan);
    EXPECT(color_count(297, 128, 1, 81, cyan) == 0);
    EXPECT(color_count(289, 128, 1, 81, cyan) > 0);
    EXPECT(CpuHistory_Advance(&history, 64000));
    MonitorScreen_DrawHistory(&history);
    EXPECT(color_count(43, 128, 260, 81, cyan) == 0);
    EXPECT(!invalid_rectangle);

    puts("Dashboard: simultaneous cards, stale clearing, chart bounds and gaps passed");
    return 0;
}
