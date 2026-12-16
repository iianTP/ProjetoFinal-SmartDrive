/*
 * gps.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "gps.h"
#include "app_fsm.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define GPS_RING_SIZE     256U
#define NMEA_MAX_LEN      96U
#define GPS_TIMEOUT_MS    2000U

static UART_HandleTypeDef *gps_huart = NULL;
static uint8_t rx_byte;
static volatile uint8_t ring_buf[GPS_RING_SIZE];
static volatile uint16_t head = 0;
static uint16_t tail = 0;

static char line_buf[NMEA_MAX_LEN];
static uint8_t line_idx = 0;
static uint32_t last_gps_tick = 0;

static volatile bool uart_need_rearm = false;
static uint32_t last_uart_rearm_tick = 0U;


static bool NMEA_ValidateChecksum(const char *sentence) {
    if (sentence[0] != '$') return false;

    uint8_t calc_cs = 0;
    uint16_t i = 1;
    while (sentence[i] != '\0' && sentence[i] != '*') {
        calc_cs ^= (uint8_t)sentence[i];
        i++;
    }

    if (sentence[i] != '*' || strlen(&sentence[i + 1]) < 2) {
        return false;
    }

    uint8_t recv_cs = (uint8_t)strtol(&sentence[i + 1], NULL, 16);
    return (calc_cs == recv_cs);
}

static bool NMEA_GetField(const char *sentence, uint8_t target_idx, char *out, size_t max_len) {
    uint8_t current_idx = 0;
    const char *start = sentence;
    const char *p = sentence;

    while (*p != '\0' && *p != '*') {
        if (*p == ',') {
            if (current_idx == target_idx) {
                size_t len = (size_t)(p - start);
                if (len >= max_len) len = max_len - 1;
                memcpy(out, start, len);
                out[len] = '\0';
                return (len > 0);
            }
            current_idx++;
            start = p + 1;
        }
        p++;
    }

    if (current_idx == target_idx) {
        size_t len = (size_t)(p - start);
        if (len >= max_len) len = max_len - 1;
        memcpy(out, start, len);
        out[len] = '\0';
        return (len > 0);
    }

    out[0] = '\0';
    return false;
}

// converte coordenada NMEA para graus decimais
static double NMEA_ConvertCoord(const char *raw_coord, char hemi) {
    double val = atof(raw_coord);
    int degrees = (int)(val / 100.0);
    double minutes = val - (degrees * 100.0);
    double decimal_deg = (double)degrees + (minutes / 60.0);

    if (hemi == 'S' || hemi == 'W') {
        decimal_deg = -decimal_deg;
    }
    return decimal_deg;
}

// interpreta $GPRMC e $GNRMC: horário UTC, validade ('A'/'V'), latitude, longitude e velocidade
static void NMEA_ParseRMC(const char *sentence) {
    char field[20], hemi[4];

    // campo 1: Horário UTC (hhmmss.ss)
    if (NMEA_GetField(sentence, 1, field, sizeof(field)) && strlen(field) >= 6) {
        snprintf(sys_state.utc_time, sizeof(sys_state.utc_time),
                 "%.2s:%.2s:%.2s", &field[0], &field[2], &field[4]);
    }

    // campo 2: status ('A' = válido, 'V' = inválido)
    if (!NMEA_GetField(sentence, 2, field, sizeof(field))) return;

    sys_state.gps_online = true;
    last_gps_tick = HAL_GetTick();

    if (field[0] == 'A') {
        sys_state.gps_fix_valid = true;

        // campos 3 e 4: latitude e N/S
        if (NMEA_GetField(sentence, 3, field, sizeof(field)) &&
            NMEA_GetField(sentence, 4, hemi, sizeof(hemi))) {
            sys_state.latitude = NMEA_ConvertCoord(field, hemi[0]);
        }

        // campos 5 e 6: longitude e E/W
        if (NMEA_GetField(sentence, 5, field, sizeof(field)) &&
            NMEA_GetField(sentence, 6, hemi, sizeof(hemi))) {
            sys_state.longitude = NMEA_ConvertCoord(field, hemi[0]);
        }

        // campo 7: velocidade em nós -> km/h
        if (NMEA_GetField(sentence, 7, field, sizeof(field))) {
            sys_state.speed_kmh = strtof(field, NULL) * 1.852f;
        }
    } else {
        sys_state.gps_fix_valid = false;
        sys_state.speed_kmh = 0.0f;
    }
}

// interpreta $GPGGA e $GNGGA: qualidade do fix, número de satélites e altitude
static void NMEA_ParseGGA(const char *sentence) {
    char field[20];

    // campo 6: qualidade do fix (0 = sem fix, >= 1 = fix válido)
    if (!NMEA_GetField(sentence, 6, field, sizeof(field))) return;
    int fix_quality = atoi(field);

    sys_state.gps_online = true;
    last_gps_tick = HAL_GetTick();

    // campo 7: número de satélites rastreados
    if (NMEA_GetField(sentence, 7, field, sizeof(field))) {
        sys_state.satellites = (uint8_t)atoi(field);
    }

    if (fix_quality > 0) {
        sys_state.gps_fix_valid = true;

        // campo 9: altitude em metros
        if (NMEA_GetField(sentence, 9, field, sizeof(field))) {
            sys_state.altitude_m = strtof(field, NULL);
        }
    } else {
        sys_state.gps_fix_valid = false;
    }
}

// roteia a sentença validada para o parser correspondente
static void NMEA_ProcessLine(const char *sentence) {
    if (!NMEA_ValidateChecksum(sentence)) {
    	return; // Descarta linha corrompida
    }
    //sys_state.gps_online = true;
    //last_gps_tick = HAL_GetTick();

    if (strncmp(sentence + 3, "RMC", 3) == 0) {
        NMEA_ParseRMC(sentence);
    } else if (strncmp(sentence + 3, "GGA", 3) == 0) {
        NMEA_ParseGGA(sentence);
    }
}




void GPS_Init(UART_HandleTypeDef *huart) {
    gps_huart = huart;
    strcpy(sys_state.utc_time, "00:00:00");
    HAL_UART_Receive_IT(gps_huart, &rx_byte, 1);
}

void GPS_Update(void) {

	if (uart_need_rearm && (HAL_GetTick() - last_uart_rearm_tick) >= 20U) {
		last_uart_rearm_tick = HAL_GetTick();
		__HAL_UART_CLEAR_OREFLAG(gps_huart);
		__HAL_UART_CLEAR_FEFLAG(gps_huart);
		__HAL_UART_CLEAR_NEFLAG(gps_huart);
		if (HAL_UART_Receive_IT(gps_huart, &rx_byte, 1U) == HAL_OK) {
			uart_need_rearm = false;
		}
	}

    uint16_t processed = 0;

    while (tail != head && processed < 128U) {
        uint8_t ch = ring_buf[tail];
        tail = (tail + 1U) % GPS_RING_SIZE;
        processed++;

        if (ch == '$') {

            line_idx = 0;
            line_buf[line_idx++] = (char)ch;

        } else if (line_idx > 0) {

            if (ch == '\n' || ch == '\r') {
                line_buf[line_idx] = '\0';
                if (line_idx > 6) {
                    NMEA_ProcessLine(line_buf);
                }
                line_idx = 0;
            } else if (line_idx < (NMEA_MAX_LEN - 1U)) {
                line_buf[line_idx++] = (char)ch;
            } else {
                line_idx = 0;
            }

        }
    }

    if ((HAL_GetTick() - last_gps_tick) > GPS_TIMEOUT_MS) {
        sys_state.gps_online = false;
    	sys_state.gps_fix_valid = false;
    	sys_state.speed_kmh = 0.0f;
    	sys_state.satellites = 0;
    }
}





void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        uint16_t next = (uint16_t)((head + 1U) % GPS_RING_SIZE);
        if (next != tail) {
            ring_buf[head] = rx_byte;
            head = next;
        }
        HAL_UART_Receive_IT(huart, &rx_byte, 1U);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        uart_need_rearm = true;
        //HAL_UART_Receive_IT(huart, &rx_byte, 1U);
    }
}
