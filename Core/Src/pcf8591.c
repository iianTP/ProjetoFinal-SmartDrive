/*
 * pcf8591.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "pcf8591.h"
#include "app_fsm.h"
#include <math.h>

// Parâmetros do termistor NTC 10k (ajuste conforme o datasheet do seu componente)
#define NTC_R0_OHMS         10000.0f   // Resistência nominal a 25 °C
#define NTC_T0_KELVIN       298.15f    // 25 °C em Kelvin (25 + 273.15)
#define NTC_BETA            3950.0f    // Constante Beta do termistor
#define NTC_SERIES_OHMS     10000.0f   // Resistor fixo do divisor de tensão

/* --- Funções auxiliares internas --- */

// Seleciona o canal, descarta a conversão anterior e retorna a leitura atual (0-255)
static uint8_t PCF_ReadChannel(I2C_HandleTypeDef *hi2c, uint8_t channel, bool *ok) {
    // Bit 6 (0x40) = mantém a saída analógica (DAC) habilitada durante a leitura
    uint8_t ctrl_byte = 0x40U | (channel & 0x03U);
    uint8_t rx_buf[2] = {0};

    if (HAL_I2C_Master_Transmit(hi2c, PCF8591_ADDR, &ctrl_byte, 1, PCF8591_TIMEOUT_MS) != HAL_OK) {
        *ok = false;
        return 0;
    }

    // Lê 2 bytes: rx_buf[0] é a conversão anterior (descartada); rx_buf[1] é a nova
    if (HAL_I2C_Master_Receive(hi2c, PCF8591_ADDR, rx_buf, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        *ok = false;
        return 0;
    }

    *ok = true;
    return rx_buf[1];
}

// Converte o valor ADC de 8 bits do termistor em temperatura (°C) pela equação Beta
static float PCF_ConvertTempC(uint8_t adc_val) {
    // Proteção contra divisão por zero ou ln(0) caso o sensor abra ou entre em curto
    if (adc_val == 0U) {
        return -40.0f;
    }
    if (adc_val >= 255U) {
        return 125.0f;
    }

    // Divisor com resistor fixo no 3.3V e termistor NTC ligado ao GND:
    // (Se o NTC estiver no 3.3V e o resistor no GND, inverta para: (255.0f - adc_val) / adc_val)
    float r_therm = NTC_SERIES_OHMS * ((float)adc_val / (255.0f - (float)adc_val));

    float inv_t = (1.0f / NTC_T0_KELVIN) + (1.0f / NTC_BETA) * logf(r_therm / NTC_R0_OHMS);
    float temp_k = 1.0f / inv_t;

    return temp_k - 273.15f;
}

/* --- Interface Pública --- */

bool PCF8591_Init(I2C_HandleTypeDef *hi2c) {
    if (HAL_I2C_IsDeviceReady(hi2c, PCF8591_ADDR, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        sys_state.pcf_ok = false;
        return false;
    }

    // Inicializa a saída DAC em 0 V (sem alerta)
    PCF8591_SetDAC(hi2c, 0U);
    sys_state.pcf_ok = true;
    return true;
}

void PCF8591_Update(I2C_HandleTypeDef *hi2c) {
    bool ch_ok = false;

    // 1. Leitura do LDR (Luminosidade)
    uint8_t raw_ldr = PCF_ReadChannel(hi2c, PCF_CH_LDR, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return; // Aborta imediatamente se o módulo desconectar (RNF04)
    }

    // 2. Leitura do Termistor (Temperatura)
    uint8_t raw_therm = PCF_ReadChannel(hi2c, PCF_CH_THERM, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return;
    }

    // 3. Leitura do Potenciômetro (Ajuste / Limiar)
    uint8_t raw_pot = PCF_ReadChannel(hi2c, PCF_CH_POT, &ch_ok);
    if (!ch_ok) {
        sys_state.pcf_ok = false;
        return;
    }

    // Atualiza o estado global somente quando as três leituras tiverem sucesso
    sys_state.pcf_ok = true;
    sys_state.adc_ldr = raw_ldr;
    sys_state.adc_therm = raw_therm;
    sys_state.adc_pot = raw_pot;

    // Conversões para unidades interpretáveis (RF03)
    // Obs.: Se a tensão no LDR diminuir com o aumento de luz, use: 100.0f - ((raw_ldr / 255.0f) * 100.0f)
    sys_state.light_pct = ((float)raw_ldr / 255.0f) * 100.0f;
    sys_state.temp_c    = PCF_ConvertTempC(raw_therm);
    sys_state.pot_pct   = ((float)raw_pot / 255.0f) * 100.0f;
}

void PCF8591_SetDAC(I2C_HandleTypeDef *hi2c, uint8_t value) {
    uint8_t payload[2] = {0x40U, value};
    if (HAL_I2C_Master_Transmit(hi2c, PCF8591_ADDR, payload, 2, PCF8591_TIMEOUT_MS) != HAL_OK) {
        sys_state.pcf_ok = false;
    }
}
