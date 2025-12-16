#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "esp_mac.h"

// Inclui o próprio header para garantir consistência
#include "espnow_comm.h"

// Inclui o header do mpuTask para que possamos usar o tipo joystick_state_t
#include "mpuTask.h"

// Tag para os logs deste componente
static const char *TAG = "ESPNOW_COMM";

// =================================================================================================
// !! IMPORTANTE !!
// Altere este endereço MAC para o endereço do seu ESP32 RECEPTOR.
// Para descobrir o MAC do receptor, grave um firmware simples nele que imprima seu próprio MAC.
// O endereço de broadcast {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF} funciona para testes iniciais.
// =================================================================================================
static uint8_t s_receiver_mac[] = {0x04, 0x83, 0x08, 0x0c, 0x55, 0xa0};

/**
 * @brief Callback chamado após o envio de um pacote ESP-NOW.
 *
 * Informa se a transmissão foi bem-sucedida ou falhou.
 */
static void espnow_send_cb(const uint8_t *mac_addr, esp_now_send_status_t status)
{
    if (mac_addr == NULL)
    {
        ESP_LOGE(TAG, "Erro no callback de envio: MAC address é nulo.");
        return;
    }

    if (status == ESP_NOW_SEND_SUCCESS)
    {
        ESP_LOGI(TAG, "Pacote enviado com sucesso para " MACSTR, MAC2STR(mac_addr));
    }
    else
    {
        ESP_LOGW(TAG, "Falha no envio do pacote para " MACSTR, MAC2STR(mac_addr));
    }
}

/**
 * @brief Tarefa FreeRTOS que aguarda e envia dados da fila.
 */
static void espnow_sender_task(void *pvParameters)
{
    QueueHandle_t data_queue = (QueueHandle_t)pvParameters;
    ESP_LOGI(TAG, "Tarefa de envio iniciada. Aguardando dados na fila...");

    // O tipo de dado deve ser consistente com o que é colocado na fila.
    // Usamos uint8_t pois é o tamanho mais provável de um enum como joystick_state_t.
    joystick_state_t received_state;

    while (1)
    {
        // Aguarda (bloqueado) até que um item esteja disponível na fila.
        if (xQueueReceive(data_queue, &received_state, portMAX_DELAY) == pdTRUE)
        {

            ESP_LOGD(TAG, "Estado recebido da fila: %d. Enviando via ESP-NOW...", received_state);

            // Envia os dados para o peer pré-configurado.
            //esp_err_t result = esp_now_send(s_receiver_mac, &received_state, sizeof(received_state));
            esp_err_t result = esp_now_send(s_receiver_mac, (const uint8_t *)&received_state, sizeof(received_state));
            if (result != ESP_OK)
            {
                ESP_LOGE(TAG, "Erro ao enviar dados via ESP-NOW: %s", esp_err_to_name(result));
            }
        }
    }
}

// --- Implementação das Funções Públicas ---

esp_err_t espnow_comm_init(void)
{
    ESP_LOGI(TAG, "Inicializando ESP-NOW...");

    // Inicializa o serviço ESP-NOW
    if (esp_now_init() != ESP_OK)
    {
        ESP_LOGE(TAG, "Falha ao inicializar ESP-NOW.");
        return ESP_FAIL;
    }

    // Registra o callback de status de envio
    if (esp_now_register_send_cb(espnow_send_cb) != ESP_OK)
    {
        ESP_LOGE(TAG, "Falha ao registrar o callback de envio.");
        return ESP_FAIL;
    }

    // Configura e adiciona o peer (receptor)
    esp_now_peer_info_t peer_info = {0};
    memcpy(peer_info.peer_addr, s_receiver_mac, ESP_NOW_ETH_ALEN);
    peer_info.channel = 0;     // 0 significa usar o canal Wi-Fi atual
    peer_info.encrypt = false; // Desativa a criptografia para este exemplo

    if (esp_now_add_peer(&peer_info) != ESP_OK)
    {
        ESP_LOGE(TAG, "Falha ao adicionar o peer (receptor).");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "ESP-NOW inicializado com sucesso. Peer adicionado.");
    return ESP_OK;
}

void espnow_comm_start_task(QueueHandle_t data_queue)
{
    if (data_queue == NULL)
    {
        ESP_LOGE(TAG, "Falha ao iniciar a tarefa: o handle da fila é nulo.");
        return;
    }

    // Cria a tarefa que ficará responsável por ler da fila e enviar
    xTaskCreate(espnow_sender_task,
                "espnow_sender_task",
                4096,
                (void *)data_queue, // Passa a fila como parâmetro para a tarefa
                5,
                NULL);

    ESP_LOGI(TAG, "Tarefa de comunicação ESP-NOW criada.");
}