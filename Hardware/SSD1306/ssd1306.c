#include "ssd1306.h"

#include <string.h>

enum {
    SSD1306_COMMAND = 0x00,
    SSD1306_DATA = 0x40,
    SSD1306_OFF = 0xAE,
    SSD1306_ON = 0xAF,
    SSD1306_TIMEOUT_MS = 25
};

static bool transmit(const Ssd1306 *display, uint8_t *bytes, uint16_t length)
{
    return HAL_I2C_Master_Transmit(display->bus, display->address, bytes,
                                   length, SSD1306_TIMEOUT_MS) == HAL_OK;
}

bool Ssd1306_Connect(Ssd1306 *display, I2C_HandleTypeDef *bus)
{
    const uint16_t addresses[] = {0x3Cu << 1, 0x3Du << 1};
    for (size_t index = 0; index < sizeof(addresses) / sizeof(addresses[0]); ++index) {
        const uint16_t address = addresses[index];
        if (HAL_I2C_IsDeviceReady(bus, address, 1, SSD1306_TIMEOUT_MS) != HAL_OK) {
            continue;
        }

        *display = (Ssd1306){.bus = bus, .address = address};
        // Keep the panel off until the first rendered frame replaces display RAM.
        uint8_t init[] = {
            SSD1306_COMMAND, SSD1306_OFF,
            0xD5, 0x80,       // Oscillator and clock divider
            0xA8, 0x3F,       // 64 rows
            0xD3, 0x00, 0x40, // Display offset and start line
            0x8D, 0x14,       // Internal charge pump
            0x20, 0x00,       // Horizontal addressing
            0xA1, 0xC8,       // Segment and common output direction
            0xDA, 0x12,       // COM pin configuration for 128x64
            0x81, 0x7F,       // Contrast
            0xD9, 0xF1,       // Pre-charge
            0xDB, 0x40,       // VCOMH deselect
            0xA4, 0xA6, 0x2E  // Display RAM, normal polarity, scroll disabled
        };
        return transmit(display, init, sizeof(init));
    }
    return false;
}

bool Ssd1306_Write(Ssd1306 *display, const OledFrame *frame, bool hide_previous)
{
    if (display->visible && hide_previous) {
        uint8_t off[] = {SSD1306_COMMAND, SSD1306_OFF};
        if (!transmit(display, off, sizeof(off))) {
            return false;
        }
        display->visible = false;
    }

    uint8_t window[] = {
        SSD1306_COMMAND, 0x21, 0, OLED_WIDTH - 1, 0x22, 0, OLED_PAGE_COUNT - 1
    };
    if (!transmit(display, window, sizeof(window))) {
        return false;
    }

    uint8_t transfer[OLED_WIDTH + 1] = {SSD1306_DATA};
    for (unsigned page = 0; page < OLED_PAGE_COUNT; ++page) {
        memcpy(transfer + 1, frame->pages[page], OLED_WIDTH);
        if (!transmit(display, transfer, sizeof(transfer))) {
            return false;
        }
    }

    if (!display->visible) {
        uint8_t on[] = {SSD1306_COMMAND, SSD1306_ON};
        display->visible = transmit(display, on, sizeof(on));
    }
    return display->visible;
}
