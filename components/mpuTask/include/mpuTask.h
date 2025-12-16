#ifndef MPUTASK_H
#define MPUTASK_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h" // ADICIONADO: Necessário para o tipo QueueHandle_t

// Enumeração pública para os estados do joystick
typedef enum
{
    STOP,
    FORWARD,
    BACKWARD,
    LEFT,
    RIGHT
} joystick_state_t;

// Estrutura para retornar os ângulos calculados
typedef struct
{
    float roll;  // Ângulo de rotação no eixo X (inclinação Esquerda/Direita)
    float pitch; // Ângulo de rotação no eixo Y (inclinação Frente/Trás)
} mpu_angles_t;

/**
 * @brief Inicia a tarefa de controle do MPU6050.
 *
 * @param data_queue O handle da Fila FreeRTOS para a qual o estado do joystick será enviado.
 */
// ALTERADO: A função agora aceita um parâmetro
void mpu_task_start(QueueHandle_t data_queue);

/**
 * @brief Obtém o estado atual do joystick (Centro, Cima, etc.).
 *
 * @return O estado atual do joystick.
 */
joystick_state_t mpu_get_joystick_state(void);

/**
 * @brief Obtém os ângulos de roll e pitch calculados.
 *
 * @param[out] angles Ponteiro para uma estrutura mpu_angles_t onde os valores serão armazenados.
 */
void mpu_get_angles(mpu_angles_t *angles);

#endif // MPUTASK_H