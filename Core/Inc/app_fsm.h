/*
 * app_fsm.h
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

//#ifndef APPLICATION_USER_CORE_INC_APP_FSM_H_
//#define APPLICATION_USER_CORE_INC_APP_FSM_H_

#ifndef INC_APP_FSM_H_
#define INC_APP_FSM_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    // GPS (RF01)
    bool gps_online;          // true se recebeu dados dentro do timeout
    bool gps_fix_valid;       // true se RMC='A' e GGA quality > 0
    double latitude;
    double longitude;
    float altitude_m;
    float speed_kmh;
    uint8_t satellites;
    char utc_time[12];        // "HH:MM:SS"

    // Giroscópio L3G4200D (RF02)
    bool gyro_ok;
    float gyro_x_dps;         // Velocidade angular filtrada (°/s)
    float gyro_y_dps;
    float gyro_z_dps;
    float angle_z_deg;        // Variação angular integrada (°)

    // Analógico PCF8591 (RF03)
    bool pcf_ok;
    uint8_t adc_ldr;          // Valor bruto 0-255
    uint8_t adc_therm;
    uint8_t adc_pot;
    float light_pct;          // 0.0 a 100.0 %
    float temp_c;             // Temperatura em °C
    float pot_pct;            // 0.0 a 100.0 %

    // IHM e Eventos (RF04 / RF05)
    uint8_t active_screen;    // 0, 1 ou 2
    bool evt_turn;            // Curva brusca detectada
    bool evt_vibration;       // Vibração excessiva detectada
    bool evt_overtemp;        // Temperatura acima do limite
    bool evt_gps_loss;        // Perda de sinal ou fix inválido
    const char *active_event_str;
} SmartDrive_State_t;

extern SmartDrive_State_t sys_state;

void App_Init(void);
void App_ProcessEvents(I2C_HandleTypeDef *hi2c);

#endif /* INC_APP_FSM_H_ */

//#endif /* APPLICATION_USER_CORE_INC_APP_FSM_H_ */
