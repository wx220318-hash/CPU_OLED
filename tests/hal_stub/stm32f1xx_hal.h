#ifndef TEST_STM32F1XX_HAL_H
#define TEST_STM32F1XX_HAL_H

#include <stdint.h>

typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;

enum { HAL_UART_ERROR_NONE = 0, HAL_UART_STATE_READY = 1, HAL_UART_STATE_BUSY_RX = 2 };

typedef struct {
    uint32_t ErrorCode;
    uint32_t RxState;
} UART_HandleTypeDef;

typedef struct {
    int unused;
} I2C_HandleTypeDef;

HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *uart, uint8_t *data, uint16_t count);
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *bus, uint16_t address,
                                       uint32_t trials, uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *bus, uint16_t address, uint8_t *bytes,
                                          uint16_t length, uint32_t timeout);
uint32_t HAL_GetTick(void);
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t saved);

#endif
