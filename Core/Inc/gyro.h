/*
 * gyro.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_GYRO_H_
#define INC_GYRO_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

// Endereço I2C de 7 bits deslocado à esquerda (0x69 com SDO em 3.3V; 0x68 com SDO em GND)
#define GYRO_I2C_ADDR       (0x69 << 1)
#define GYRO_ADDR           GYRO_I2C_ADDR
#define GYRO_TIMEOUT_MS     10U

// Parâmetros de calibração, filtragem e integração (RF02)
#define GYRO_CALIB_SAMPLES  500U     // Quantidade de amostras em repouso para cálculo de bias
#define GYRO_FILTER_ALPHA   0.2f     // Coeficiente do filtro passa-baixas de 1ª ordem
#define GYRO_DT_SEC         0.01f    // Período de amostragem de 10 ms (100 Hz)

/**
 * @brief Verifica o registrador WHO_AM_I (0xD3), configura o L3G4200D para
 *        100 Hz (±500 dps) e executa a calibração inicial de bias em repouso.
 * @param hi2c Ponteiro para o handle do barramento I2C1.
 * @return true se o sensor respondeu e foi calibrado; false em caso de falha I2C.
 */
bool Gyro_Init(I2C_HandleTypeDef *hi2c);

/**
 * @brief Lê os 3 eixos via I2C1, remove o bias, aplica o filtro passa-baixas
 *        de 1ª ordem, integra o ângulo em Z e atualiza o estado global.
 * @param hi2c Ponteiro para o handle do barramento I2C1.
 */
void Gyro_Update(I2C_HandleTypeDef *hi2c);

/**
 * @brief Zera o ângulo acumulado em Z (útil para compensar deriva após repouso).
 */
void Gyro_ResetAngle(void);

#endif /* INC_GYRO_H_ */
