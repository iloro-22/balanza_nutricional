#ifndef DRIVERS_SPI_SSP1_H_
#define DRIVERS_SPI_SSP1_H_

#include "sapi.h"
#include <stdint.h>

/* Asignación de Pines para Soft SPI (Bit-Banging) */
#define SOFT_SPI_MOSI  GPIO2  // P2-31 (Salida enviada OK)
#define SOFT_SPI_MISO  GPIO1  // P2-32 (Entrada con EZI leída OK)
#define SOFT_SPI_SCK   GPIO3  // P2-20 (Reloj Soft SPI)

void SSP1_Init(void);
uint8_t SSP1_transfer_byte(uint8_t data);
void SSP1_change_format(uint8_t data_bits);

#endif /* DRIVERS_SPI_SSP1_H_ */