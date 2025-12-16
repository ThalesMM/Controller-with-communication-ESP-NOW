#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h" // ADICIONADO: Necessário para as funções da fila
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/i2c.h"

// Header da biblioteca externa
#include "mpu6050.h"
// Header público do nosso componente
#include "mpuTask.h"

#define TAG "MPU_TASK"

// --- Configurações do Filtro e Joystick ---
#define RAD_TO_DEG 57.2957795131f
#define ALPHA 0.98f
#define JOYSTICK_THRESHOLD_DEGREES 10.0f

// --- Variáveis Globais Estáticas (Privadas ao Componente) ---
static volatile joystick_state_t g_current_joystick_state = STOP;
static volatile mpu_angles_t g_current_angles = {0.0f, 0.0f};
static SemaphoreHandle_t g_mpu_data_mutex = NULL;

/**
 * @brief Tarefa principal que lê e processa os dados do MPU6050.
 */
static void mpu_control_task(void *pvParameters)
{
    // ADICIONADO: Recebe o handle da fila passado como parâmetro
    QueueHandle_t data_queue = (QueueHandle_t)pvParameters;

    mpu6050_handle_t mpu6050 = NULL;

    // ... (toda a sua lógica de inicialização do I2C e MPU6050 permanece a mesma) ...
    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = GPIO_NUM_21,
        .scl_io_num = GPIO_NUM_22,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 400000,
    };
    i2c_param_config(I2C_NUM_0, &i2c_conf);
    i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);

    mpu6050 = mpu6050_create(I2C_NUM_0, MPU6050_I2C_ADDRESS);
    if (mpu6050 == NULL)
    {
        ESP_LOGE(TAG, "Falha ao criar handle do MPU6050. Verifique as conexões.");
        vTaskDelete(NULL);
        return;
    }
    mpu6050_wake_up(mpu6050);
    mpu6050_config(mpu6050, ACCE_FS_2G, GYRO_FS_500DPS);

    // ... (toda a sua lógica de calibração permanece a mesma) ...
    ESP_LOGI(TAG, "Iniciando calibração do giroscópio... MANTENHA O SENSOR PARADO!");
    float gyro_roll_offset = 0.0f, gyro_pitch_offset = 0.0f;
    int calibration_samples = 1000;
    mpu6050_gyro_value_t gyro_cal;
    for (int i = 0; i < calibration_samples; i++)
    {
        mpu6050_get_gyro(mpu6050, &gyro_cal);
        gyro_roll_offset += gyro_cal.gyro_x;
        gyro_pitch_offset += gyro_cal.gyro_y;
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    gyro_roll_offset /= calibration_samples;
    gyro_pitch_offset /= calibration_samples;
    ESP_LOGI(TAG, "Calibração concluída. Offset Roll: %.2f, Pitch: %.2f", gyro_roll_offset, gyro_pitch_offset);

    mpu6050_acce_value_t acce;
    mpu6050_gyro_value_t gyro;
    float angle_roll = 0.0f, angle_pitch = 0.0f;
    int64_t last_update_time = esp_timer_get_time();

    while (1)
    {
        int64_t current_time = esp_timer_get_time();
        float dt = (float)(current_time - last_update_time) / 1000000.0f;
        last_update_time = current_time;

        if (mpu6050_get_acce(mpu6050, &acce) == ESP_OK && mpu6050_get_gyro(mpu6050, &gyro) == ESP_OK)
        {
            float accel_roll = atan2(acce.acce_y, acce.acce_z) * RAD_TO_DEG;
            float accel_pitch = atan2(-acce.acce_x, sqrt(pow(acce.acce_y, 2) + pow(acce.acce_z, 2))) * RAD_TO_DEG;

            float gyro_roll_rate = gyro.gyro_x - gyro_roll_offset;
            float gyro_pitch_rate = gyro.gyro_y - gyro_pitch_offset;

            angle_roll = ALPHA * (angle_roll + gyro_roll_rate * dt) + (1.0f - ALPHA) * accel_roll;
            angle_pitch = ALPHA * (angle_pitch + gyro_pitch_rate * dt) + (1.0f - ALPHA) * accel_pitch;

            joystick_state_t new_state = STOP;
            if (angle_pitch > JOYSTICK_THRESHOLD_DEGREES)
                new_state = BACKWARD;
            else if (angle_pitch < -JOYSTICK_THRESHOLD_DEGREES)
                new_state = FORWARD;
            else if (angle_roll > JOYSTICK_THRESHOLD_DEGREES)
                new_state = RIGHT;
            else if (angle_roll < -JOYSTICK_THRESHOLD_DEGREES)
                new_state = LEFT;

            // --- Atualiza variáveis globais de forma segura ---
            if (xSemaphoreTake(g_mpu_data_mutex, portMAX_DELAY) == pdTRUE)
            {
                g_current_angles.roll = angle_roll;
                g_current_angles.pitch = angle_pitch;
                g_current_joystick_state = new_state;
                xSemaphoreGive(g_mpu_data_mutex);
            }

            // ADICIONADO: Envia o novo estado para a fila para o componente espnow_comm.
            // Usamos xQueueOverwrite para garantir que a fila contenha sempre o dado mais recente.
            if (data_queue != NULL)
            {
                xQueueOverwrite(data_queue, &new_state);
            }
        }
        else
        {
            ESP_LOGW(TAG, "Falha na leitura do sensor");
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// --- Funções Públicas ---

// ALTERADO: A função agora aceita a fila e a passa para a tarefa.
void mpu_task_start(QueueHandle_t data_queue)
{
    g_mpu_data_mutex = xSemaphoreCreateMutex();
    if (g_mpu_data_mutex != NULL)
    {
        xTaskCreate(mpu_control_task,
                    "mpu_control_task",
                    4096,
                    (void *)data_queue, // Passa a fila como parâmetro
                    5,
                    NULL);

        ESP_LOGI(TAG, "Tarefa do MPU iniciada.");
    }
    else
    {
        ESP_LOGE(TAG, "Falha ao criar o mutex de dados do MPU.");
    }
}

joystick_state_t mpu_get_joystick_state(void)
{
    // Esta função usa 'volatile', então não precisa de mutex para uma leitura simples de enum.
    return g_current_joystick_state;
}

void mpu_get_angles(mpu_angles_t *angles)
{
    if (angles != NULL && xSemaphoreTake(g_mpu_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        *angles = g_current_angles;
        xSemaphoreGive(g_mpu_data_mutex);
    }
}