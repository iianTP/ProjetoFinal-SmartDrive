/*
 * pcf8591.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_PCF8591_H_
#define INC_PCF8591_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

// Endereço I2C de 7 bits deslocado à esquerda (0x48 a 0x4F conforme A0, A1, A2)
#define PCF8591_ADDR        (0x48 << 1)
#define PCF8591_TIMEOUT_MS  10U

// Mapeamento dos canais analógicos (ajuste 0..3 conforme a ligação na placa)
#define PCF_CH_LDR          0U
#define PCF_CH_THERM        1U
#define PCF_CH_POT          2U   // Obs.: no módulo YL-40, o potenciômetro fica no canal 3

bool PCF8591_Init(I2C_HandleTypeDef *hi2c);
void PCF8591_Update(I2C_HandleTypeDef *hi2c);
void PCF8591_SetDAC(I2C_HandleTypeDef *hi2c, uint8_t value);

#endif /* INC_PCF8591_H_ */
