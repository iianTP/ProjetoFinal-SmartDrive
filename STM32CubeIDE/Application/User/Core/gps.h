/*
 * gps.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_GPS_H_
#define INC_GPS_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Tempo máximo (em ms) sem sentenças NMEA válidas antes de
 *        sinalizar perda de comunicação com o módulo GPS (RF01).
 */
#define GPS_TIMEOUT_MS    2000U

/**
 * @brief Inicializa o módulo GPS e arma a primeira recepção assíncrona
 *        de 1 byte via interrupção na UART especificada.
 * @param huart Ponteiro para o handle da UART (ex.: &huart1).
 */
void GPS_Init(UART_HandleTypeDef *huart);

/**
 * @brief Consome os bytes acumulados no buffer circular de recepção,
 *        valida sentenças $GPRMC/$GPGGA e atualiza o estado global do sistema.
 *        Deve ser chamada continuamente no loop principal (não bloqueante).
 */
void GPS_Update(void);

#endif /* INC_GPS_H_ */
