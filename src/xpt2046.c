#include "xpt2046.h"
#include "ssp1.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

#define XPT_SPI_BITRATE_HZ   50000U     // 50 kHz -> 20 us por bit para leer GPIO1 en sincronía
#define LCD_SPI_BITRATE_HZ   2000000U   // 2 MHz original para la pantalla ILI9341

static void XPT2046_enableCycleCounter(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/*
 * Envía 1 byte por SSP1 hardware (MOSI P2-21 y SCK P2-20) a 50 kHz
 * y lee en paralelo los 8 bits de respuesta desde GPIO1 (P2-32).
 */
static uint8_t XPT2046_transfer_hybrid(uint8_t tx_data)
{
    uint8_t rx = 0;
    uint32_t bit_cycles = SystemCoreClock / XPT_SPI_BITRATE_HZ;
    uint32_t half_bit = bit_cycles / 2U;

    /* Vaciar FIFO RX de SSP1 */
    while (LPC_SSP1->SR & SSP_STAT_RNE) {
        (void)LPC_SSP1->DR;
    }

    /* Esperar a que la FIFO TX tenga lugar */
    while (!(LPC_SSP1->SR & SSP_STAT_TNF));

    /* Disparar transmisión por hardware y tomar referencia de tiempo */
    taskENTER_CRITICAL();
    uint32_t t0 = DWT->CYCCNT;
    LPC_SSP1->DR = tx_data;

    for (uint8_t bit = 0; bit < 8; bit++) {
        uint32_t target = t0 + (bit * bit_cycles) + half_bit;
        while ((int32_t)(DWT->CYCCNT - target) < 0);

        rx <<= 1;
        if (gpioRead(XPT2046_MISO) == ON) {
            rx |= 1U;
        }
    }
    taskEXIT_CRITICAL();

    /* Esperar a que SSP1 termine el byte completo y limpiar RX */
    while (LPC_SSP1->SR & SSP_STAT_BSY);
    while (LPC_SSP1->SR & SSP_STAT_RNE) {
        (void)LPC_SSP1->DR;
    }

    return rx;
}

static uint16_t XPT2046_leerCanal(uint8_t comando)
{
    (void)XPT2046_transfer_hybrid(comando);
    uint8_t hi = XPT2046_transfer_hybrid(0x00);
    uint8_t lo = XPT2046_transfer_hybrid(0x00);

    uint16_t raw = ((uint16_t)hi << 8) | lo;
    return (raw >> 3) & 0x0FFF;
}

void XPT2046_init(void)
{
    XPT2046_enableCycleCounter();

    /* MISO trasladado a GPIO1 (P2-32 / P6_4) */
    Chip_SCU_PinMuxSet(0x6, 4, MD_PLN | MD_EZI | FUNC0);
    gpioInit(XPT2046_MISO, GPIO_INPUT_PULLUP);

    /* Chip Select del táctil */
    gpioInit(XPT2046_CS, GPIO_OUTPUT);
    gpioWrite(XPT2046_CS, ON);
}

bool XPT2046_isPress(void)
{
    uint16_t x, y;
    return XPT2046_getTouch(&x, &y);
}

uint16_t XPT2046_mapX(uint16_t rawX)
{
    if (rawX <= XPT2046_RAW_X_MIN) return 0;
    if (rawX >= XPT2046_RAW_X_MAX) return LCD_WIDTH - 1;
    return (uint32_t)(rawX - XPT2046_RAW_X_MIN) * (LCD_WIDTH - 1) /
           (XPT2046_RAW_X_MAX - XPT2046_RAW_X_MIN);
}

uint16_t XPT2046_mapY(uint16_t rawY)
{
    if (rawY <= XPT2046_RAW_Y_MIN) return 0;
    if (rawY >= XPT2046_RAW_Y_MAX) return LCD_HEIGHT - 1;
    return (uint32_t)(rawY - XPT2046_RAW_Y_MIN) * (LCD_HEIGHT - 1) /
           (XPT2046_RAW_Y_MAX - XPT2046_RAW_Y_MIN);
}

bool XPT2046_getTouch(uint16_t *x, uint16_t *y)
{
    const uint8_t CMD_X = 0xD0;
    const uint8_t CMD_Y = 0x90;

    /* Asegurar LCD deseleccionado y bajar velocidad de SSP1 para muestrear GPIO1 */
    gpioWrite(ILI9341_CS, ON);
    while (LPC_SSP1->SR & SSP_STAT_BSY);
    Chip_SSP_Disable(LPC_SSP1);
    Chip_SSP_SetFormat(LPC_SSP1, SSP_BITS_8, SSP_FRAMEFORMAT_SPI, SSP_CLOCK_CPHA0_CPOL0);
    Chip_SSP_SetMaster(LPC_SSP1, 1);
    Chip_SSP_SetBitRate(LPC_SSP1, XPT_SPI_BITRATE_HZ);
    Chip_SSP_Enable(LPC_SSP1);

    gpioWrite(XPT2046_CS, OFF);

    /* Lecturas dummy para estabilizar el ADC del XPT2046 */
    (void)XPT2046_leerCanal(CMD_X);
    (void)XPT2046_leerCanal(CMD_Y);

    uint16_t muestrasX[5];
    uint16_t muestrasY[5];

    for (uint8_t i = 0; i < 5; i++) {
        muestrasX[i] = XPT2046_leerCanal(CMD_X);
        delay_blocking_ms(1); // Pausa breve para estabilizar el cambio de eje
        muestrasY[i] = XPT2046_leerCanal(CMD_Y);
        delay_blocking_ms(1);
    }

    gpioWrite(XPT2046_CS, ON);
    Chip_SSP_Disable(LPC_SSP1);
    Chip_SSP_SetFormat(LPC_SSP1, SSP_BITS_8, SSP_FRAMEFORMAT_SPI, SSP_CLOCK_CPHA0_CPOL0);
    Chip_SSP_SetBitRate(LPC_SSP1, LCD_SPI_BITRATE_HZ);
    Chip_SSP_Enable(LPC_SSP1);

    /* Ordenar muestras (burbuja) para tomar la mediana */
    for (uint8_t i = 0; i < 4; i++) {
        for (uint8_t j = 0; j < 4 - i; j++) {
            if (muestrasX[j] > muestrasX[j + 1]) {
                uint16_t tmp = muestrasX[j];
                muestrasX[j] = muestrasX[j + 1];
                muestrasX[j + 1] = tmp;
            }
            if (muestrasY[j] > muestrasY[j + 1]) {
                uint16_t tmp = muestrasY[j];
                muestrasY[j] = muestrasY[j + 1];
                muestrasY[j + 1] = tmp;
            }
        }
    }

    uint16_t rawX = (muestrasX[1] + muestrasX[2] + muestrasX[3]) / 3;
    uint16_t rawY = (muestrasY[1] + muestrasY[2] + muestrasY[3]) / 3;

    if (rawX < 100 || rawY < 100 || rawX > 4000 || rawY > 4000) {
        static uint8_t div_idle = 0;
        if (++div_idle >= 20) {
            div_idle = 0;
            printf("[XPT IDLE] rawX=%u | rawY=%u\r\n", rawX, rawY);
        }
        return false;
    }

#if XPT2046_SWAP_XY
    uint16_t temp = rawX;
    rawX = rawY;
    rawY = temp;
#endif

    uint16_t mappedX = XPT2046_mapX(rawX);
    uint16_t mappedY = XPT2046_mapY(rawY);

#if XPT2046_INVERT_X
    if (mappedX < LCD_WIDTH) mappedX = (LCD_WIDTH - 1) - mappedX;
#endif

#if XPT2046_INVERT_Y
    if (mappedY < LCD_HEIGHT) mappedY = (LCD_HEIGHT - 1) - mappedY;
#endif

    printf("[XPT TOUCH] raw=(%u, %u) -> px=(%u, %u)\r\n", rawX, rawY, mappedX, mappedY);

    if (x) *x = mappedX;
    if (y) *y = mappedY;

    return true;
}