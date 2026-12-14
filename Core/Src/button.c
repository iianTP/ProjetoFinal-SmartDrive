/*
 * button.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#include "button.h"
#include "app_fsm.h"
#include <stdbool.h>

void Button_Update(void) {
    static uint8_t stable_count = 0U;
    static bool debounced_pressed = false;

    // Na NUCLEO-L476RG, o botão B1 possui pull-up e vai para nível baixo (RESET) ao ser pressionado
    bool raw_pressed = (HAL_GPIO_ReadPin(BTN_B1_PORT, BTN_B1_PIN) == GPIO_PIN_RESET);

    if (raw_pressed != debounced_pressed) {
        stable_count++;

        // Exige BTN_DEBOUNCE_TICKS (3 x 10 ms = 30 ms) de estabilidade para validar a transição
        if (stable_count >= BTN_DEBOUNCE_TICKS) {
            debounced_pressed = raw_pressed;
            stable_count = 0U;

            // Avança a tela apenas na borda de acionamento (transição solto -> pressionado)
            if (debounced_pressed) {
                sys_state.active_screen = (uint8_t)((sys_state.active_screen + 1U) % BTN_NUM_SCREENS);
            }
        }
    } else {
        // Reinicia a contagem caso ocorra oscilação mecânica (bouncing) antes de completar 30 ms
        stable_count = 0U;
    }
}
