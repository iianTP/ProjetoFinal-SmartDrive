/*
 * telemetry.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_TELEMETRY_H_
#define INC_TELEMETRY_H_

#include "main.h"
#include <stdint.h>

#define TELEMETRY_BUF_SIZE  256U

/**
 * @brief Formata os dados atuais do sistema (GPS, giroscópio, sensores
 *        analógicos e eventos) e transmite de forma não bloqueante por interrupção.
 * @param huart Ponteiro para o handle da UART de telemetria (ex.: &huart2).
 */
void Telemetry_Update(UART_HandleTypeDef *huart);

#endif /* INC_TELEMETRY_H_ */
