#include "ili9341.h"
#include "xpt2046.h"
#include <stdio.h>

void delay_blocking_ms(uint32_t ms) {
    for (volatile uint32_t i = 0; i < ms * 30000; i++) {
        __asm__ volatile ("nop");
    }
}

void writeCommand(uint8_t cmd) {
    gpioWrite(ILI9341_DC, OFF);
    gpioWrite(ILI9341_CS, OFF);
    SSP1_transfer_byte(cmd);
    gpioWrite(ILI9341_CS, ON);
}

void writeData(uint8_t data) {
    gpioWrite(ILI9341_DC, ON);
    gpioWrite(ILI9341_CS, OFF);
    SSP1_transfer_byte(data);
    gpioWrite(ILI9341_CS, ON);
}

void ILI9341_init(void) {
    printf("   a. Desactivando Chip Select del Tactil (XPT2046_CS)...\r\n"); fflush(stdout);
    gpioInit(XPT2046_CS, GPIO_OUTPUT);
    gpioWrite(XPT2046_CS, ON);

    printf("   b. Configurando pines GPIO de la pantalla (CS, DC, RST)...\r\n"); fflush(stdout);
    gpioInit(ILI9341_CS, GPIO_OUTPUT);
    gpioInit(ILI9341_DC, GPIO_OUTPUT);
    gpioInit(ILI9341_RST, GPIO_OUTPUT);

    gpioWrite(ILI9341_CS, ON);
    gpioWrite(ILI9341_DC, ON);
    gpioWrite(ILI9341_RST, ON);

    printf("   c. Inicializando periferico SPI (SSP1)...\r\n"); fflush(stdout);
    SSP1_Init();

    printf("   d. Ejecutando Software Reset (0x01)...\r\n"); fflush(stdout);
    delay_blocking_ms(50);
    writeCommand(0x01);
    delay_blocking_ms(150);

    printf("   e. Enviando comandos de configuracion ILI9341...\r\n"); fflush(stdout);
    writeCommand(0xCB); writeData(0x39); writeData(0x2C); writeData(0x00); writeData(0x34); writeData(0x02);
    writeCommand(0xCF); writeData(0x00); writeData(0xC1); writeData(0x30);
    writeCommand(0xE8); writeData(0x85); writeData(0x00); writeData(0x78);
    writeCommand(0xEA); writeData(0x00); writeData(0x00);
    writeCommand(0xED); writeData(0x64); writeData(0x03); writeData(0x12); writeData(0x81);
    writeCommand(0xF7); writeData(0x20);

    writeCommand(0xC0); writeData(0x23); // Power Control 1
    writeCommand(0xC1); writeData(0x10); // Power Control 2
    writeCommand(0xC5); writeData(0x3E); writeData(0x28); // VCOM Control 1
    writeCommand(0xC7); writeData(0x86); // VCOM Control 2

    writeCommand(0x36); writeData(0x28); // Orientation: Landscape (320x240) + BGR
    writeCommand(0x3A); writeData(0x55); // Pixel Format RGB565

    writeCommand(0xB1); writeData(0x00); writeData(0x18); // Frame Rate
    writeCommand(0xB6); writeData(0x08); writeData(0x82); writeData(0x27); // Display Function Control

    printf("   f. Encendiendo Display (Sleep Out + Display ON)...\r\n"); fflush(stdout);
    writeCommand(0x11); // Sleep Out
    delay_blocking_ms(150);

    writeCommand(0x29); // Display ON
    delay_blocking_ms(50);

    printf("   g. Inicializacion de ILI9341 completada con exito!\r\n"); fflush(stdout);
}

void ILI9341_setAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    writeCommand(0x2A);
    writeData(x0 >> 8); writeData(x0 & 0xFF);
    writeData(x1 >> 8); writeData(x1 & 0xFF);

    writeCommand(0x2B);
    writeData(y0 >> 8); writeData(y0 & 0xFF);
    writeData(y1 >> 8); writeData(y1 & 0xFF);

    writeCommand(0x2C);
}

void ILI9341_drawPixel(uint16_t x, uint16_t y, uint16_t color) {
    ILI9341_setAddressWindow(x, y, x, y);
    writeData(color >> 8);
    writeData(color & 0xFF);
}

void ILI9341_fillScreen(uint16_t color) {
    ILI9341_setAddressWindow(0, 0, ILI9341_WIDTH - 1, ILI9341_HEIGHT - 1);

    gpioWrite(ILI9341_DC, ON);
    gpioWrite(ILI9341_CS, OFF);

    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    for (uint32_t i = 0; i < (uint32_t)ILI9341_WIDTH * ILI9341_HEIGHT; i++) {
        SSP1_transfer_byte(hi);
        SSP1_transfer_byte(lo);
    }

    gpioWrite(ILI9341_CS, ON);
}

void ILI9341_fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    ILI9341_setAddressWindow(x, y, x + w - 1, y + h - 1);

    gpioWrite(ILI9341_DC, ON);
    gpioWrite(ILI9341_CS, OFF);

    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    for (uint32_t i = 0; i < (uint32_t)w * h; i++) {
        SSP1_transfer_byte(hi);
        SSP1_transfer_byte(lo);
    }

    gpioWrite(ILI9341_CS, ON);
}

void ILI9341_drawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    for (uint16_t i = 0; i < w; i++) {
        ILI9341_drawPixel(x + i, y, color);
        ILI9341_drawPixel(x + i, y + h - 1, color);
    }
    for (uint16_t i = 0; i < h; i++) {
        ILI9341_drawPixel(x, y + i, color);
        ILI9341_drawPixel(x + w - 1, y + i, color);
    }
}

void ILI9341_drawChar(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg) {
    if (c < 32 || c > 126) return;

    // En tu font8x8: números en MSB-first (0x80 >> j) y letras en LSB-first (1 << j)
    uint8_t es_numero = (c >= '0' && c <= '9');

    for (uint8_t i = 0; i < 8; i++) {
        uint8_t line = font8x8[c - 32][i];
        for (uint8_t j = 0; j < 8; j++) {
            uint8_t mask = es_numero ? (0x80 >> j) : (1 << j);
            if (line & mask) {
                ILI9341_drawPixel(x + j, y + i, color);
            } else {
                ILI9341_drawPixel(x + j, y + i, bg);
            }
        }
    }
}

void ILI9341_drawString(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg) {
    while (*str) {
        ILI9341_drawChar(x, y, *str, color, bg);
        x += 8;
        str++;
    }
}