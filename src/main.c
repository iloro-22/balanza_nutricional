#include "sapi.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "fsm_balanza.h"
#include "task_pantalla.h"
#include "alimentos.h"

#include <stdio.h>

/* =========================================================================
 * Recursos globales compartidos
 * ========================================================================= */
QueueHandle_t cola_eventos       = NULL;
QueueHandle_t cola_pantalla      = NULL;
TaskHandle_t  handle_sensor_peso = NULL;

static volatile float sim_peso_actual = 0.0f;
static volatile bool  sim_tarado      = false;

/* =========================================================================
 * Tabla nutricional base (cada 100 g) requerida por calculo_nutricional.c
 * Orden en alimentos.h: { proteinas, carbohidratos, grasas, calorias }
 * ========================================================================= */
const informacion_alimento tabla_base[] = {
    {  0.0f,  0.0f,  0.0f,   0.0f }, /* 0: Sin alimento */
    { 26.0f,  0.0f,  8.0f, 176.0f }, /* 1: Lomo */
    { 23.0f,  0.0f,  2.5f, 115.0f }, /* 2: Pechuga */
    { 18.0f,  0.0f, 16.0f, 216.0f }, /* 3: Bondiola */
    {  2.9f,  3.6f,  0.4f,  23.0f }, /* 4: Espinaca */
    {  9.0f, 20.0f,  0.4f, 116.0f }, /* 5: Lentejas */
    {  2.0f, 17.0f,  0.1f,  77.0f }  /* 6: Papa */
};

/* =========================================================================
 * Helper para separar un float en parte entera y 2 decimales (sin usar %f)
 * ========================================================================= */
static void separar_float_2dec(float valor, int *entero, int *decimal) {
    if (valor < 0.0f) {
        valor = -valor;
    }
    int total_cent = (int)(valor * 100.0f + 0.5f);
    *entero  = total_cent / 100;
    *decimal = total_cent % 100;
}

/* =========================================================================
 * Stubs de simulacion (HX711 y ESP32)
 * ========================================================================= */
void hx711_tara(void) {
    sim_tarado = true;
    sim_peso_actual = 0.0f;
    printf("[SIM HX711] Tara ejecutada -> Peso a 0,00 g\r\n");
    fflush(stdout);
}

void hx711_CalibrarEscala(uint16_t peso_patron) {
    printf("[SIM HX711] Escala calibrada con peso patron de %u g\r\n", peso_patron);
    fflush(stdout);
}

void esp_enviar_macros(uint8_t id_alimento, float peso_g, informacion_alimento macros) {
    int p_e, p_d, k_e, k_d, pr_e, pr_d, c_e, c_d, g_e, g_d;

    separar_float_2dec(peso_g,               &p_e,  &p_d);
    separar_float_2dec(macros.calorias,      &k_e,  &k_d);
    separar_float_2dec(macros.proteinas,     &pr_e, &pr_d);
    separar_float_2dec(macros.carbohidratos, &c_e,  &c_d);
    separar_float_2dec(macros.grasas,        &g_e,  &g_d);

    printf("[SIM ESP32] ID=%u | Peso=%d,%02dg | Kcal=%d,%02d | P=%d,%02d | C=%d,%02d | G=%d,%02d\r\n",
           id_alimento, p_e, p_d, k_e, k_d, pr_e, pr_d, c_e, c_d, g_e, g_d);
    fflush(stdout);
}

/* =========================================================================
 * Tarea simuladora de la balanza (solo variacion periodica de peso)
 * ========================================================================= */
static void task_sensor_peso_sim(void *pvParameters) {
    (void)pvParameters;

    const float secuencia_pesos[] = { 0.0f, 125.5f, 250.0f, 380.2f, 180.0f };
    const uint8_t cant_pasos = sizeof(secuencia_pesos) / sizeof(secuencia_pesos[0]);
    uint8_t idx = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));

        if (sim_tarado) {
            sim_tarado = false;
            idx = 0;
        } else {
            idx = (idx + 1) % cant_pasos;
        }
        sim_peso_actual = secuencia_pesos[idx];

        MensajeFSM msg = {
            .evento      = EV_CAMBIO_PESO,
            .valor_peso  = sim_peso_actual,
            .id_alimento = 0
        };
        xQueueSend(cola_eventos, &msg, 0);

        int ent, dec;
        separar_float_2dec(sim_peso_actual, &ent, &dec);
        printf("[SIM SENSOR] Nuevo peso -> %d,%02d g\r\n", ent, dec);
        fflush(stdout);
    }
}

/* =========================================================================
 * Hooks obligatorios segun FreeRTOSConfig.h
 * (Si el linker da "multiple definition", borrar estos 3 hooks)
 * ========================================================================= */
void vApplicationIdleHook(void) {
    /* Mantener comentado __WFI() en desarrollo para no trabar OpenOCD/JTAG */
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    printf("\r\n[ERROR FATAL] Stack Overflow en tarea: %s\r\n", pcTaskName);
    fflush(stdout);
    taskDISABLE_INTERRUPTS();
    for (;;);
}

void vApplicationMallocFailedHook(void) {
    printf("\r\n[ERROR FATAL] Sin memoria Heap en FreeRTOS\r\n");
    fflush(stdout);
    taskDISABLE_INTERRUPTS();
    for (;;);
}

/* =========================================================================
 * Funcion principal
 * ========================================================================= */
int main(void) {
    boardConfig();
    uartConfig(UART_USB, 115200);

    printf("\r\n==================================================\r\n");
    printf("   TEST INTEGRAL BALANZA NUTRICIONAL (SIMULADO)   \r\n");
    printf("==================================================\r\n");
    fflush(stdout);

    cola_eventos  = xQueueCreate(10, sizeof(MensajeFSM));
    cola_pantalla = xQueueCreate(10, sizeof(msj_pantalla));

    if (cola_eventos == NULL || cola_pantalla == NULL) {
        printf("[ERROR] No se pudieron crear las colas.\r\n");
        fflush(stdout);
        while (1);
    }

    BaseType_t res = pdPASS;

    res &= xTaskCreate(task_pantalla, "Pantalla", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    res &= xTaskCreate(task_fsm,      "FSM",      384, NULL, tskIDLE_PRIORITY + 3, NULL);
    res &= xTaskCreate(task_sensor_peso_sim, "SimPeso", 256, NULL, tskIDLE_PRIORITY + 1, &handle_sensor_peso);

    if (res != pdPASS || handle_sensor_peso == NULL) {
        printf("[ERROR] Fallo xTaskCreate (revisar configTOTAL_HEAP_SIZE).\r\n");
        fflush(stdout);
        while (1);
    }

    vTaskSuspend(handle_sensor_peso);

    printf("Iniciando scheduler FreeRTOS...\r\n");
    fflush(stdout);

    vTaskStartScheduler();

    for (;;);
    return 0;
}