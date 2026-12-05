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
typedef struct {
    uint32_t IDR;
    uint32_t mode;
    uint16_t output;
} GPIO_TypeDef;

typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
} GPIO_InitTypeDef;

typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
enum { GPIO_MODE_OUTPUT_OD = 1, GPIO_MODE_IT_FALLING = 2 };
enum { GPIO_NOPULL = 0, GPIO_PULLUP = 1, GPIO_SPEED_FREQ_LOW = 1 };

extern struct TestCoreDebug { uint32_t DEMCR; } *const CoreDebug;
extern struct TestExti { uint32_t IMR; } *const EXTI;
extern struct TestDwt { uint32_t CTRL; uint32_t CYCCNT; } *const DWT;
enum { CoreDebug_DEMCR_TRCENA_Msk = 1u << 24, DWT_CTRL_CYCCNTENA_Msk = 1 };

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init);
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
uint32_t HAL_RCC_GetHCLKFreq(void);
#define __HAL_GPIO_EXTI_CLEAR_IT(pin) ((void)(pin))

uint32_t HAL_GetTick(void);
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t saved);

#endif
