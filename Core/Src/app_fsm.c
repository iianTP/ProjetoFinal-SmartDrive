/*
 * app_fsm.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */

#include "app_fsm.h"
#include "pcf8591.h"
#include <math.h>
#include <string.h>

// Limiares de detecção de eventos (RF05 - ajustar e justificar nos testes de bancada)
#define EVT_TURN_THRESHOLD_DPS    45.0f   // Velocidade angular em Z para curva brusca (°/s)
#define EVT_VIB_DELTA_DPS         25.0f   // Variação rápida entre amostras a 50 Hz (°/s)
#define EVT_TEMP_THRESHOLD_C      35.0f   // Limite superior de temperatura (°C)

// Níveis de saída do DAC do PCF8591 (0 a 255 -> 0 V a 3,3 V)
#define DAC_LEVEL_NORMAL          0U      // 0,00 V - Operação normal
#define DAC_LEVEL_WARNING         128U    // ~1,65 V - Alerta ambiental ou perda de GPS
#define DAC_LEVEL_CRITICAL        255U    // ~3,30 V - Alerta dinâmico (curva brusca / vibração)

// Instância única da estrutura global de estado (declarada como extern em app_fsm.h)
SmartDrive_State_t sys_state;

void App_Init(void) {
    memset(&sys_state, 0, sizeof(SmartDrive_State_t));

    strcpy(sys_state.utc_time, "00:00:00");
    sys_state.active_screen = 0U;
    sys_state.active_event_str = "NONE";

    // Garante que o LED integrado LD2 (PA5) inicie desligado
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
}

void App_ProcessEvents(I2C_HandleTypeDef *hi2c) {
    static float prev_gz = 0.0f;
    static uint8_t last_dac_level = 0xFFU; // Força atualização na primeira execução

    // 1. Detecção de mudança brusca de direção (só avalia se o giroscópio estiver ativo)
    if (sys_state.gyro_ok) {
        sys_state.evt_turn = (fabsf(sys_state.gyro_z_dps) > EVT_TURN_THRESHOLD_DPS);

        // 2. Detecção de vibração excessiva pela derivada discreta da velocidade angular
        float delta_gz = fabsf(sys_state.gyro_z_dps - prev_gz);
        sys_state.evt_vibration = (delta_gz > EVT_VIB_DELTA_DPS);
        prev_gz = sys_state.gyro_z_dps;
    } else {
        sys_state.evt_turn = false;
        sys_state.evt_vibration = false;
        prev_gz = 0.0f;
    }

    // 3. Detecção de temperatura acima do limite (só avalia se o PCF8591 estiver ativo)
    if (sys_state.pcf_ok) {
        sys_state.evt_overtemp = (sys_state.temp_c > EVT_TEMP_THRESHOLD_C);
    } else {
        sys_state.evt_overtemp = false;
    }

    // 4. Detecção de perda de comunicação com o GPS ou ausência de fix válido
    sys_state.evt_gps_loss = (!sys_state.gps_online || !sys_state.gps_fix_valid);

    // 5. Seleção da string de evento por ordem de prioridade e definição do nível DAC
    uint8_t target_dac = DAC_LEVEL_NORMAL;

    if (sys_state.evt_turn) {
        sys_state.active_event_str = "TURN_ALERT";
        target_dac = DAC_LEVEL_CRITICAL;
    } else if (sys_state.evt_vibration) {
        sys_state.active_event_str = "VIBRATION";
        target_dac = DAC_LEVEL_CRITICAL;
    } else if (sys_state.evt_overtemp) {
        sys_state.active_event_str = "HIGH_TEMP";
        target_dac = DAC_LEVEL_WARNING;
    } else if (sys_state.evt_gps_loss) {
        sys_state.active_event_str = "GPS_LOSS";
        target_dac = DAC_LEVEL_WARNING;
    } else {
        sys_state.active_event_str = "NONE";
        target_dac = DAC_LEVEL_NORMAL;
    }

    // 6. Acionamento do alerta visual (LED LD2 em PA5)
    if (target_dac > DAC_LEVEL_NORMAL) {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    }

    // 7. Atualização da saída analógica DAC apenas quando houver mudança de estado
    if (sys_state.pcf_ok && (target_dac != last_dac_level)) {
        PCF8591_SetDAC(hi2c, target_dac);
        last_dac_level = target_dac;
    }
}
