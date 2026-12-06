#ifndef SAPI_MOCK_H
#define SAPI_MOCK_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#define OFF 0
#define ON  1

#define GPIO_OUTPUT 1
#define GPIO_INPUT  0

#define GPIO0 0
#define GPIO1 1
#define GPIO2 2
#define GPIO3 3
#define GPIO4 4

/* Definiciones de pines EDU-CIAA (mock para simulador en PC).
   Los valores son arbitrarios; solo se usan como identificadores de pin. */
#define T_COL0  10
#define T_COL1  11
#define T_COL2  12
#define T_FIL0  13
#define T_FIL1  14
#define T_FIL2  15

void boardConfig(void);
void gpioInit(uint8_t pin, uint8_t direction);
void gpioWrite(uint8_t pin, uint8_t value);
bool  gpioRead(uint8_t pin);
void delay(uint32_t duration_ms);

#endif