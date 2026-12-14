/*
 * oled.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_OLED_H_
#define INC_OLED_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

// Endereço I2C de 7 bits deslocado à esquerda (0x3C padrão; altere para 0x3D se necessário)
#define OLED_I2C_ADDR       (0x3C << 1)
#define OLED_TIMEOUT_MS     15U
#define OLED_WIDTH          128U
#define OLED_HEIGHT         64U

bool OLED_Init(I2C_HandleTypeDef *hi2c);
void OLED_Update(I2C_HandleTypeDef *hi2c);

#endif /* INC_OLED_H_ */
