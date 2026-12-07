#include "tft_bus.h"
#include "tft_lcd.h"

#include <stdio.h>

#define EXPECT(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

static uint8_t panel_id[4];
static uint8_t mapped_id_command, active_command;
static unsigned read_index, event_count, fill_count, pixel_count;
static uint16_t fill_color;
static bool backlight;
static uint16_t events[300];
static uint8_t parameters[256];
static unsigned delay_total;

void TftBus_Command(uint8_t command)
{
    active_command = command;
    read_index = 0;
    events[event_count++] = (uint16_t)(0x100u | command);
}

void TftBus_Data(uint16_t value)
{
    events[event_count++] = value;
    parameters[active_command] = (uint8_t)value;
}

uint16_t TftBus_Read(void)
{
    return active_command == mapped_id_command && read_index < 4u
        ? panel_id[read_index++] : 0xffffu;
}

void TftBus_Fill(unsigned count, uint16_t color)
{
    ++fill_count;
    pixel_count = count;
    fill_color = color;
}

void TftBus_Backlight(bool enabled) { backlight = enabled; }
void TftBus_DelayMs(uint32_t ms) { delay_total += ms; }

static void use_id(uint8_t command, uint8_t first, uint8_t second, uint8_t third)
{
    mapped_id_command = command;
    panel_id[0] = 0;
    panel_id[1] = first;
    panel_id[2] = second;
    panel_id[3] = third;
    event_count = 0;
    delay_total = 0;
    backlight = true;
}

int main(void)
{
    use_id(0xd3, 0, 0x93, 0x41);
    EXPECT(TftLcd_Initialize() == TFT_LCD_ILI9341);
    EXPECT(parameters[0x36] == 0x28);
    EXPECT(parameters[0x3a] == 0x55);
    EXPECT(delay_total >= 120 && !backlight);
    TftLcd_EnableBacklight();
    EXPECT(backlight);

    event_count = 0;
    TftLcd_FillRect(319, 238, 4, 5, 0x5678);
    const uint16_t window[] = {0x12a, 1, 63, 1, 63, 0x12b, 0, 238, 0, 239, 0x12c};
    EXPECT(event_count == sizeof(window) / sizeof(window[0]));
    for (unsigned index = 0; index < event_count; ++index) {
        EXPECT(events[index] == window[index]);
    }
    EXPECT(fill_count == 1 && pixel_count == 2 && fill_color == 0x5678);
    TftLcd_FillRect(320, 1, 9, 9, 0);
    TftLcd_FillRect(0, 0, 0, 1, 0);
    EXPECT(fill_count == 1);

    use_id(0x04, 0x85, 0x85, 0x52);
    EXPECT(TftLcd_Initialize() == TFT_LCD_ST7789);
    EXPECT((parameters[0x36] & 0x20) != 0);
    EXPECT(parameters[0x3a] == 0x55 && !backlight);

    use_id(0x04, 0xff, 0xff, 0xff);
    EXPECT(TftLcd_Initialize() == TFT_LCD_NONE);
    EXPECT(!backlight && event_count < 10);

    puts("TFT driver: controller IDs, RGB565, clipping and address window passed");
    return 0;
}
