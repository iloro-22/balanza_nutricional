#include "main.h"
#include "fsm_balanza.h"
#include "task_pantalla.h"
#include "esp32_uart.h"
#include <stdio.h>

TaskHandle_t handle_sensor_peso = NULL;
QueueHandle_t cola_eventos = NULL;
QueueHandle_t cola_pantalla = NULL;

/* --- Stubs temporales (sacalos cuando agregues alimentos.c y sensor_peso.c) --- */
const informacion_alimento tabla_base[] = {
    { 0.0f,  0.0f,  0.0f,   0.0f }, /* 0: vacio    */
    {26.0f,  0.0f, 15.0f, 240.0f }, /* 1: Lomo     */
    {31.0f,  0.0f,  3.6f, 165.0f }, /* 2: Pechuga  */
    {21.0f,  0.0f, 18.0f, 250.0f }, /* 3: Bondiola */
    { 2.9f,  3.6f,  0.4f,  23.0f }, /* 4: Espinaca */
    { 9.0f, 20.0f,  0.4f, 116.0f }, /* 5: Lentejas */
    { 2.0f, 17.0f,  0.1f,  77.0f }  /* 6: Papa     */
};

void hx711_tara(void) {
}

void hx711_CalibrarEscala(uint16_t peso_patron) {
    (void)peso_patron;
}
/* ----------------------------------------------------------------------------- */

static void task_esp32_consola(void *pvParameters) {
    (void)pvParameters;
    uint8_t rx_buf[64];

    for (;;) {
        uint8_t count = 0;
        uint8_t byte;

        while (count < sizeof(rx_buf) && uartReadByte(UART_232, &byte)) {
            rx_buf[count++] = byte;
        }

        for (uint8_t i = 0; i < count; i++) {
            putchar(rx_buf[i]);
        }

        /* configTICK_RATE_HZ = 100 -> minimo 10 ms (1 tick) para ceder CPU */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void vApplicationIdleHook(void) {
}

static void task_sensor_simulado(void *pvParameters) {
    (void)pvParameters;

    const float pesos_prueba[] = { 150.0f, 225.5f, 340.0f, 85.0f };
    uint8_t idx = 0;

    /* Arranca suspendida hasta que la FSM salga de REPOSO al tocar la pantalla */
    vTaskSuspend(NULL);

    for (;;) {
        MensajeFSM msg = {
            .evento = EV_CAMBIO_PESO,
            .valor_peso = pesos_prueba[idx],
            .id_alimento = 0
        };
        xQueueSend(cola_eventos, &msg, portMAX_DELAY);

        idx = (idx + 1U) % (sizeof(pesos_prueba) / sizeof(pesos_prueba[0]));
        vTaskDelay(pdMS_TO_TICKS(4000));
    }
}

int main(void) {
    boardConfig();
    uartConfig(UART_USB, 115200);
    esp32_uart_init();

    printf("\r\n[MAIN] Iniciando Balanza Nutricional...\r\n");

    cola_eventos  = xQueueCreate(10, sizeof(MensajeFSM));
    cola_pantalla = xQueueCreate(10, sizeof(msj_pantalla));

    if (cola_eventos != NULL && cola_pantalla != NULL) {
        BaseType_t ok = pdPASS;
        ok &= xTaskCreate(task_fsm,             "FSM",       320, NULL, tskIDLE_PRIORITY + 2, NULL);
        ok &= xTaskCreate(task_pantalla,        "Pantalla",  320, NULL, tskIDLE_PRIORITY + 1, NULL);
        ok &= xTaskCreate(task_sensor_simulado, "SensorSim", 160, NULL, tskIDLE_PRIORITY + 1, &handle_sensor_peso);
        ok &= xTaskCreate(task_esp32_consola,   "ESP32Log",  160, NULL, tskIDLE_PRIORITY + 1, NULL);

        if (ok == pdPASS) {
            vTaskStartScheduler();
        } else {
            printf("[MAIN] Error: sin memoria en FreeRTOS heap\r\n");
        }
    }

    while (1);
    return 0;
}