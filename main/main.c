#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_netif.h"

// Includes dos nossos componentes
#include "mpuTask.h"
#include "espnow_comm.h"

static const char *TAG = "MAIN_APP";

/**
 * @brief Inicializa o NVS, o stack de rede e o Wi-Fi em modo Estação.
 * ESP-NOW requer que o rádio Wi-Fi esteja ativo para funcionar.
 */
static void wifi_init(void)
{
    // 1. Inicializa o NVS (Non-Volatile Storage)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Inicializa o stack TCP/IP e o loop de eventos
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 3. Cria a interface Wi-Fi em modo Estação (STA)
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    // 4. Inicia o driver Wi-Fi
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "Wi-Fi inicializado em modo STA com sucesso.");
}

void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando aplicação principal...");

    // 1. Inicializa o Wi-Fi, que é um pré-requisito para o ESP-NOW
    wifi_init();

    // 2. Cria a Fila FreeRTOS para comunicar os componentes
    ESP_LOGI(TAG, "Criando fila do joystick...");
    // A fila terá tamanho 1, pois só nos interessa o estado mais recente (usando xQueueOverwrite)
    QueueHandle_t joystick_queue = xQueueCreate(1, sizeof(joystick_state_t));
    if (joystick_queue == NULL)
    {
        ESP_LOGE(TAG, "Falha ao criar a fila. Parando a aplicação.");
        return; // Para a execução se a fila não puder ser criada
    }

    // 3. Inicializa o componente de comunicação ESP-NOW
    ESP_LOGI(TAG, "Inicializando componente ESP-NOW...");
    ESP_ERROR_CHECK(espnow_comm_init());

    // 4. Inicia as tarefas dos componentes, passando a mesma fila para ambos
    ESP_LOGI(TAG, "Iniciando tarefas dos componentes...");
    mpu_task_start(joystick_queue);
    espnow_comm_start_task(joystick_queue);

    ESP_LOGI(TAG, "Setup concluído. Iniciando loop de monitoramento local.");

    // 5. Loop principal para monitoramento local (opcional, mas útil para depuração)
    // Este loop lê o estado diretamente do componente mpuTask, mostrando que a funcionalidade de getter ainda funciona.
    joystick_state_t last_state = -1; // Usamos um valor inválido para forçar a primeira impressão

    while (1)
    {
        joystick_state_t current_state = mpu_get_joystick_state();

        if (current_state != last_state)
        {
            const char *state_str;
            switch (current_state)
            {
            case FORWARD:
                state_str = "FORWARD";
                break;
            case BACKWARD:
                state_str = "BACKWARD";
                break;
            case LEFT:
                state_str = "LEFT";
                break;
            case RIGHT:
                state_str = "RIGHT";
                break;
            case STOP:
            default:
                state_str = "STOP";
                break;
            }
            // Usa a API de Logging em vez de printf
            ESP_LOGI(TAG, "Estado local do Joystick: %s", state_str);
            last_state = current_state;
        }

        // Aguarda 100ms antes de verificar o estado novamente
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}