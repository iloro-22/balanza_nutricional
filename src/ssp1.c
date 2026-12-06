#include "ssp1.h"

void SSP1_Init(void) {
    spiInit(SPI0);

    Chip_SSP_Disable(LPC_SSP1);
    Chip_SSP_SetFormat(LPC_SSP1, SSP_BITS_8, SSP_FRAMEFORMAT_SPI, SSP_CLOCK_CPHA0_CPOL0);
    Chip_SSP_SetMaster(LPC_SSP1, 1);
    Chip_SSP_SetBitRate(LPC_SSP1, 2000000);
    Chip_SSP_Enable(LPC_SSP1);

    uint32_t timeout = 1000;
    while ((LPC_SSP1->SR & SSP_STAT_RNE) && (--timeout > 0)) {
        (void)LPC_SSP1->DR;
    }
}

uint8_t SSP1_transfer_byte(uint8_t data) {
    uint32_t timeout = 100000;

    // 1. Esperar espacio disponible en buffer TX
    while (!(LPC_SSP1->SR & SSP_STAT_TNF) && (--timeout > 0));

    LPC_SSP1->DR = data;

    // 2. Esperar fin de transmisión del byte
    timeout = 100000;
    while ((LPC_SSP1->SR & SSP_STAT_BSY) && (--timeout > 0));

    // 3. ESPERAR con while a que el dato de retorno esté disponible en la FIFO RX
    timeout = 100000;
    while (!(LPC_SSP1->SR & SSP_STAT_RNE) && (--timeout > 0));

    if (LPC_SSP1->SR & SSP_STAT_RNE) {
        return (uint8_t)(LPC_SSP1->DR & 0xFF);
    }

    return 0;
}

void SSP1_change_format(uint8_t data_bits) {
    uint32_t timeout = 100000;
    while ((LPC_SSP1->SR & SSP_STAT_BSY) && (--timeout > 0));

    Chip_SSP_Disable(LPC_SSP1);
    if (data_bits == 16) {
        Chip_SSP_SetFormat(LPC_SSP1, SSP_BITS_16, SSP_FRAMEFORMAT_SPI, SSP_CLOCK_CPHA0_CPOL0);
    } else {
        Chip_SSP_SetFormat(LPC_SSP1, SSP_BITS_8, SSP_FRAMEFORMAT_SPI, SSP_CLOCK_CPHA0_CPOL0);
    }
    Chip_SSP_Enable(LPC_SSP1);
}