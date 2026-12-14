/*
 * pcf8591.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "pcf8591.h"
#include "app_fsm.h"
#include <math.h>

#define NTC_R0_OHMS         100000.0f   // resistência nominal a 25 °C
#define NTC_T0_KELVIN       298.15f    // 25 °C em Kelvin (25 + 273.15)
#define NTC_BETA            3950.0f    // constante Beta do termistor
#define NTC_SERIES_OHMS     10000.0f   // resistor fixo do divisor de tensão



static uint8_t PCF_ReadChannel(I2C_HandleTypeDef *hi2c, uint8_t channel, bool *ok) {
    // bit 6 (0x40) = mantém a saída analógica (DAC) habilitada durante a leitura
    uint8_t ctrl_byte = 0x40U | (channel & 0x03U);
    uint8_t rx_buf[2] = {0};

    if (HAL_I2C_Master_Transmit(hi2c, PCF8591_ADDR, &ctrl_byte, 1, PCF8591_TIMEOUT_MS) != HAL_OK) {
        *ok = false;
        return 0;
    }

    // lê 2 bytes: rx_buf[0] é a conversão anterior (descartada); rx_buf[1] é a nova
    if (HAL_I2C_Master_Receive(hi2c, PCF8591_ADDR, rx_buf, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        *ok = false;
        return 0;
    }

    *ok = true;
    return rx_buf[1];
}

// converte o valor ADC de 8 bits do termistor em temperatura (°C) pela equação Beta
static float PCF_ConvertTempC(uint8_t adc_val) {

    if (adc_val == 0U) {
        return -40.0f;
    }
    if (adc_val >= 255U) {
        return 125.0f;
    }

    float r_therm = NTC_SERIES_OHMS * ((float)adc_val / (255.0f - (float)adc_val));

    float inv_t = (1.0f / NTC_T0_KELVIN) + (1.0f / NTC_BETA) * logf(r_therm / NTC_R0_OHMS);
    float temp_k = 1.0f / inv_t;

    return temp_k - 273.15f;
}


bool PCF8591_Init(I2C_HandleTypeDef *hi2c) {
    if (HAL_I2C_IsDeviceReady(hi2c, PCF8591_ADDR, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        sys_state.pcf_ok = false;
        return false;
    }

    PCF8591_SetDAC(hi2c, 0U);
    sys_state.pcf_ok = true;
    return true;
}

void PCF8591_Update(I2C_HandleTypeDef *hi2c) {
    bool ch_ok = false;

    // leitura do LDR (luminosidade)
    uint8_t raw_ldr = PCF_ReadChannel(hi2c, PCF_CH_LDR, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return;
    }

    // leitura do termistor (temperatura)
    uint8_t raw_therm = PCF_ReadChannel(hi2c, PCF_CH_THERM, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return;
    }

    // leitura do potenciômetro (ajuste / limiar)
    uint8_t raw_pot = PCF_ReadChannel(hi2c, PCF_CH_POT, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return;
    }

    // atualiza o estado global somente quando as três leituras tiverem sucesso
    sys_state.pcf_ok = true;
    sys_state.adc_ldr = raw_ldr;
    sys_state.adc_therm = raw_therm;
    sys_state.adc_pot = raw_pot;

    sys_state.light_pct = 100.0f - ((raw_ldr / 255.0f) * 100.0f);
    sys_state.temp_c    = PCF_ConvertTempC(raw_therm);
    sys_state.pot_pct   = ((float)raw_pot / 255.0f) * 100.0f;
}

void PCF8591_SetDAC(I2C_HandleTypeDef *hi2c, uint8_t value) {
    uint8_t payload[2] = {0x40U, value};
    if (HAL_I2C_Master_Transmit(hi2c, PCF8591_ADDR, payload, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        sys_state.pcf_ok = false;
    }
}
