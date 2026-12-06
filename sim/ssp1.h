#ifndef SSP1_MOCK_H
#define SSP1_MOCK_H

#include <stdint.h>
#include <stdbool.h>

void SSP1_Init(void);
bool SSP1_transfer_byte(uint8_t data, uint8_t *out);
void SSP1_change_format(uint8_t bits);
void SSP1_setSpeed(uint32_t hz);

#endif
