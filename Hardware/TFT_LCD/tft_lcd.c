#include "tft_lcd.h"

#include "tft_bus.h"

enum {
    CMD_SOFT_RESET = 0x01,
    CMD_READ_DISPLAY_ID = 0x04,
    CMD_SLEEP_OUT = 0x11,
    CMD_NORMAL_MODE = 0x13,
    CMD_INVERT_ON = 0x21,
    CMD_DISPLAY_ON = 0x29,
    CMD_COLUMN_ADDRESS = 0x2a,
    CMD_PAGE_ADDRESS = 0x2b,
    CMD_MEMORY_WRITE = 0x2c,
    CMD_MEMORY_ACCESS = 0x36,
    CMD_PIXEL_FORMAT = 0x3a,
    CMD_READ_ILI9341_ID = 0xd3,
};

typedef struct {
    uint8_t command;
    uint8_t count;
    uint8_t data[5];
} PanelRegister;

// ILI9341 initialization values referenced from Adafruit_ILI9341. See Adafruit-ILI9341-NOTICE.txt.
static const PanelRegister ili9341_setup[] = {
    {0xcf, 3, {0x00, 0xc1, 0x30}},
    {0xed, 4, {0x64, 0x03, 0x12, 0x81}},
    {0xe8, 3, {0x85, 0x00, 0x78}},
    {0xcb, 5, {0x39, 0x2c, 0x00, 0x34, 0x02}},
    {0xf7, 1, {0x20}},
    {0xea, 2, {0x00, 0x00}},
    {0xc0, 1, {0x23}},
    {0xc1, 1, {0x10}},
    {0xc5, 2, {0x3e, 0x28}},
    {0xc7, 1, {0x86}},
    {0xb1, 2, {0x00, 0x18}},
    {0xb6, 3, {0x08, 0x82, 0x27}},
    {0xf2, 1, {0x00}},
    {0x26, 1, {0x01}},
};

static const PanelRegister st7789_setup[] = {
    {0xb2, 5, {0x0c, 0x0c, 0x00, 0x33, 0x33}},
    {0xb7, 1, {0x35}},
    {0xbb, 1, {0x19}},
    {0xc0, 1, {0x2c}},
    {0xc2, 1, {0x01}},
    {0xc3, 1, {0x12}},
    {0xc4, 1, {0x20}},
    {0xc6, 1, {0x0f}},
    {0xd0, 2, {0xa4, 0xa1}},
};

static unsigned read_id(uint8_t command)
{
    TftBus_Command(command);
    (void)TftBus_Read(); // Bus turnaround dummy, then three ID bytes.
    (void)TftBus_Read();
    const unsigned high = TftBus_Read() & 0xffu;
    const unsigned low = TftBus_Read() & 0xffu;
    return (high << 8u) | low;
}

static void configure_panel(const PanelRegister *registers, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        TftBus_Command(registers[i].command);
        for (unsigned j = 0; j < registers[i].count; ++j) {
            TftBus_Data(registers[i].data[j]);
        }
    }
}

TftLcdController TftLcd_Initialize(void)
{
    TftBus_Backlight(false);
    TftBus_DelayMs(20);
    TftBus_Command(CMD_SOFT_RESET);
    TftBus_DelayMs(120);

    TftLcdController controller;
    if (read_id(CMD_READ_ILI9341_ID) == 0x9341u) {
        controller = TFT_LCD_ILI9341;
        configure_panel(ili9341_setup, sizeof(ili9341_setup) / sizeof(ili9341_setup[0]));
    } else if (read_id(CMD_READ_DISPLAY_ID) == 0x8552u) {
        controller = TFT_LCD_ST7789;
        configure_panel(st7789_setup, sizeof(st7789_setup) / sizeof(st7789_setup[0]));
    } else {
        return TFT_LCD_NONE;
    }

    TftBus_Command(CMD_MEMORY_ACCESS);
    TftBus_Data(controller == TFT_LCD_ILI9341 ? 0x28u : 0x60u); // Landscape with panel color order.
    TftBus_Command(CMD_PIXEL_FORMAT);
    TftBus_Data(0x55u);
    TftBus_Command(CMD_SLEEP_OUT);
    TftBus_DelayMs(120);
    if (controller == TFT_LCD_ST7789) {
        TftBus_Command(CMD_INVERT_ON);
    }
    TftBus_Command(CMD_NORMAL_MODE);
    TftBus_Command(CMD_DISPLAY_ON);
    return controller;
}

void TftLcd_EnableBacklight(void)
{
    TftBus_Backlight(true);
}

static void address_range(uint8_t command, unsigned first, unsigned last)
{
    TftBus_Command(command);
    TftBus_Data((uint16_t)(first >> 8u));
    TftBus_Data((uint16_t)(first & 0xffu));
    TftBus_Data((uint16_t)(last >> 8u));
    TftBus_Data((uint16_t)(last & 0xffu));
}

void TftLcd_FillRect(unsigned x, unsigned y, unsigned width, unsigned height, uint16_t color)
{
    if (x >= TFT_LCD_WIDTH || y >= TFT_LCD_HEIGHT || width == 0 || height == 0) {
        return;
    }
    if (width > TFT_LCD_WIDTH - x) {
        width = TFT_LCD_WIDTH - x;
    }
    if (height > TFT_LCD_HEIGHT - y) {
        height = TFT_LCD_HEIGHT - y;
    }
    address_range(CMD_COLUMN_ADDRESS, x, x + width - 1u);
    address_range(CMD_PAGE_ADDRESS, y, y + height - 1u);
    TftBus_Command(CMD_MEMORY_WRITE);
    TftBus_Fill(width * height, color);
}
