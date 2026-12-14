/*
 * button.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

#include "main.h"
#include <stdint.h>

// Pino integrado do botão B1 na NUCLEO-L476RG (ativo em nível baixo)
#define BTN_B1_PORT         GPIOC
#define BTN_B1_PIN          GPIO_PIN_13

// Parâmetros de debounce e navegação IHM (RF04)
#define BTN_DEBOUNCE_TICKS  3U       // 3 leituras de 10 ms = 30 ms de estabilidade
#define BTN_NUM_SCREENS     3U       // Total de telas no OLED (0, 1 e 2)

/**
 * @brief Realiza a leitura periódica (10 ms) do botão B1 com filtro de debounce
 *        e avança a tela ativa no estado global a cada acionamento válido.
 */
void Button_Update(void);

#endif /* INC_BUTTON_H_ */
