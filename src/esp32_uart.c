#include "esp32_uart.h"
#include "sapi.h"
#include <stdio.h>
#include <stdbool.h>

static void separar_float_1dec(float valor, bool *neg, int *entero, int *decimal) {
    *neg = (valor < 0.0f);
    if (*neg) {
        valor = -valor;
    }
    int total_dec = (int)(valor * 10.0f + 0.5f);
    *entero  = total_dec / 10;
    *decimal = total_dec % 10;
}

void esp32_uart_init(void) {
    uartConfig(UART_232, 115200);
}

void esp_enviar_macros(uint8_t id_alimento, float peso, informacion_alimento datos) {
    char buffer_salida[120];

    bool w_neg, k_neg, p_neg, c_neg, g_neg;
    int w_e, w_d, k_e, k_d, p_e, p_d, c_e, c_d, g_e, g_d;

    separar_float_1dec(peso,                &w_neg, &w_e, &w_d);
    separar_float_1dec(datos.calorias,      &k_neg, &k_e, &k_d);
    separar_float_1dec(datos.proteinas,     &p_neg, &p_e, &p_d);
    separar_float_1dec(datos.carbohidratos, &c_neg, &c_e, &c_d);
    separar_float_1dec(datos.grasas,        &g_neg, &g_e, &g_d);

    snprintf(buffer_salida, sizeof(buffer_salida),
             "ID:%u,W:%s%d.%d,K:%s%d.%d,P:%s%d.%d,C:%s%d.%d,G:%s%d.%d,\r\n",
             id_alimento,
             w_neg ? "-" : "", w_e, w_d,
             k_neg ? "-" : "", k_e, k_d,
             p_neg ? "-" : "", p_e, p_d,
             c_neg ? "-" : "", c_e, c_d,
             g_neg ? "-" : "", g_e, g_d);

    uartWriteString(UART_232, buffer_salida);
}