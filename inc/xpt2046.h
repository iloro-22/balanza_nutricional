#ifndef XPT2046_H_
#define XPT2046_H_

#include "sapi.h"
#include "ili9341.h"
#include <stdint.h>
#include <stdbool.h>

/* Pines del Táctil */
#define XPT2046_CS   T_FIL1  // P1-36
#define XPT2046_IRQ  T_FIL3  // P1-38 (única configuración de TP_IRQ)
#define XPT2046_MISO GPIO1   // P2-32 (MISO trasladado a GPIO1)

/* Límites crudos calibrados para tu panel (ADC 12 bits) */
#define XPT2046_RAW_X_MIN  120
#define XPT2046_RAW_X_MAX  3709
#define XPT2046_RAW_Y_MIN  124
#define XPT2046_RAW_Y_MAX  3872

/* Orientación para pantalla horizontal (320x240) */
#define XPT2046_SWAP_XY    1
#define XPT2046_INVERT_X   0
#define XPT2046_INVERT_Y   1

#ifndef LCD_WIDTH
#define LCD_WIDTH   ILI9341_WIDTH
#endif
#ifndef LCD_HEIGHT
#define LCD_HEIGHT  ILI9341_HEIGHT
#endif

void XPT2046_init(void);
bool XPT2046_isPress(void);
uint16_t XPT2046_mapX(uint16_t rawX);
uint16_t XPT2046_mapY(uint16_t rawY);
bool XPT2046_getTouch(uint16_t *x, uint16_t *y);

#endif /* XPT2046_H_ */