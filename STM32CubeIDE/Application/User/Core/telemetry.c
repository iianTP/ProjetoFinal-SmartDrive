/*
 * telemetry.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "telemetry.h"
#include "app_fsm.h"
#include <stdio.h>

static char telem_buf[TELEMETRY_BUF_SIZE];

void Telemetry_Update(UART_HandleTypeDef *huart) {
    // só inicia nova transmissão se a anterior já tiver terminado
    if (huart == NULL || huart->gState != HAL_UART_STATE_READY) {
        return;
    }

    int len = snprintf(telem_buf, sizeof(telem_buf),
        "TIME=%s\nGPS=%s\nLAT=%.5f\nLON=%.5f\nSPD=%.1f\nGX=%.2f\nGY=%.2f\nGZ=%.2f\nTEMP=%.1f\nLIGHT=%.0f\nEVT=%s\n\r\n",
        sys_state.utc_time,
        sys_state.gps_fix_valid ? "VALID" : "INVALID",
        sys_state.latitude,
        sys_state.longitude,
        sys_state.speed_kmh,
        sys_state.gyro_x_dps,
        sys_state.gyro_y_dps,
        sys_state.gyro_z_dps,
        sys_state.temp_c,
        sys_state.light_pct,
        sys_state.active_event_str ? sys_state.active_event_str : "NONE");

    if (len > 0) {
        HAL_UART_Transmit_IT(huart, (uint8_t *)telem_buf, (uint16_t)len);
    }
}
