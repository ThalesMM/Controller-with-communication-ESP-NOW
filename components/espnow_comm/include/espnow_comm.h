#ifndef ESPNOW_COMM_H
#define ESPNOW_COMM_H

#include "freertos/queue.h"
#include "esp_err.h"

/**
 * @brief Inicializa a interface ESP-NOW.
 *
 * Esta função deve ser chamada uma vez após a inicialização do Wi-Fi.
 * Ela configura o serviço ESP-NOW e adiciona o endereço MAC do receptor (peer).
 *
 * @return
 *    - ESP_OK: Sucesso
 *    - ESP_FAIL: Falha em alguma etapa da inicialização
 */
esp_err_t espnow_comm_init(void);

/**
 * @brief Inicia a tarefa de comunicação via ESP-NOW.
 *
 * Cria uma tarefa FreeRTOS que aguarda por dados em uma fila e os transmite
 * via ESP-NOW assim que eles chegam.
 *
 * @param data_queue O handle da Fila FreeRTOS da qual os dados serão lidos.
 */
void espnow_comm_start_task(QueueHandle_t data_queue);

#endif // ESPNOW_COMM_H