#include "tft_bus.h"

#include "main.h"

// PG12 is FSMC_NE4. On a 16-bit bus, PG0 (FSMC_A10) follows byte address bit 11.
#define LCD_COMMAND (*(volatile uint16_t *)(uintptr_t)0x6c000000u)
#define LCD_DATA (*(volatile uint16_t *)(uintptr_t)0x6c000800u)

void TftBus_Command(uint8_t command)
{
    LCD_COMMAND = command;
}

void TftBus_Data(uint16_t value)
{
    LCD_DATA = value;
}

uint16_t TftBus_Read(void)
{
    __DSB();
    return LCD_DATA;
}

void TftBus_Fill(unsigned count, uint16_t color)
{
    for (unsigned i = 0; i < count; ++i) {
        LCD_DATA = color;
    }
}

void TftBus_Backlight(bool enabled)
{
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void TftBus_DelayMs(uint32_t ms)
{
    HAL_Delay(ms);
}
