#include <Arduino.h>
#include <FreeRTOS.h>
#include <stdio.h>
#include <task.h>
#include <semphr.h>  // para semáforos

#define LED_PIN 13
#define ENCODER_PIN 2  // pin del flanco del encoder

// Prototipos de funciones
void blinkTask(void *pvParameters);
void encoderTask(void *pvParameters);
void encoderIsr();


// Semáforo binario que se dará desde la ISR
static SemaphoreHandle_t xEncoderSemaphore = NULL;

void setup() {
    pinMode(LED_PIN, OUTPUT);
    pinMode(ENCODER_PIN, INPUT_PULLUP);

    // crea el semáforo binario en "tomado" (0 recursos disponibles)
    xEncoderSemaphore = xSemaphoreCreateBinary();
    if (xEncoderSemaphore == NULL) {
        printf("Error al crear el semáforo\n");
    }

    // adjunta la interrupción en el flanco de subida (cambiar según necesidad)
    // el pin 2 en Arduino UNO corresponde a INT0.
    attachInterrupt(digitalPinToInterrupt(ENCODER_PIN), encoderIsr, RISING);

    // crea las tareas
    printf("Arranque del programa\n");
    xTaskCreate(blinkTask, "Blink Task", 128, NULL, 1, NULL);
    xTaskCreate(encoderTask, "Encoder Task", 128, NULL, 2, NULL);

    // inicia el scheduler de FreeRTOS
    vTaskStartScheduler();
}

void loop() {
    // El loop se queda vacío porque FreeRTOS maneja las tareas
}


void blinkTask(void *pvParameters) {
    while (1) {
        digitalWrite(LED_PIN, HIGH); // Enciende el LED
        printf("LED encendido\n");
        vTaskDelay(1000 / portTICK_PERIOD_MS); // Espera 1 segundo
        digitalWrite(LED_PIN, LOW);  // Apaga el LED
        printf("LED apagado\n");
        vTaskDelay(1000 / portTICK_PERIOD_MS); // Espera 1 segundo
    }
}

// Tarea que espera al semáforo liberado por la ISR
// y calcula las RPM del encoder.
void encoderTask(void *pvParameters) {
    const TickType_t xSamplePeriod = pdMS_TO_TICKS(1000); // 1 segundo
    uint32_t pulseCount = 0;
    uint32_t pulsesPerRevolution = 270; // ajustar según el encoder (pulsos por vuelta)
    uint32_t rpm = 0;

    while (1) {
        // espera bloqueado hasta que la ISR dé el semáforo
        if (xSemaphoreTake(xEncoderSemaphore, portMAX_DELAY) == pdTRUE) {
            pulseCount++;
        }
        // cada segundo calcula las RPM
        if (xTaskGetTickCount() % xSamplePeriod == 0) {
            // rpm = (pulsos en un segundo / pulsos por revolución) * 60
            rpm = (pulseCount * 60) / pulsesPerRevolution;
            printf("RPM medida: %lu\n", rpm);
            pulseCount = 0; // reiniciar contador para siguiente período
        }
    }
}

// ISR del encoder, debe ser rápida y usar funciones "FromISR"
void encoderIsr() {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xSemaphoreGiveFromISR(xEncoderSemaphore, &xHigherPriorityTaskWoken);
    // si la tarea despertada tiene mayor prioridad, podemos solicitar un cambio de contexto
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}
