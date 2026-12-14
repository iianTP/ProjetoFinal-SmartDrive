/*
 * gyro.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "gyro.h"
#include "app_fsm.h"

// Registradores internos do L3G4200D (Datasheet STMicroelectronics)
#define GYRO_REG_WHO_AM_I       0x0FU
#define GYRO_REG_CTRL_REG1      0x20U
#define GYRO_REG_CTRL_REG4      0x23U
#define GYRO_REG_OUT_X_L        0x28U

#define GYRO_WHO_AM_I_EXPECTED  0xD3U
#define GYRO_AUTO_INCREMENT     0x80U    // Bit 7 (MSB) ativa auto-incremento no modo I2C
#define GYRO_SENSITIVITY_DPS    0.0175f  // Fator de escala para ±500 dps (17.50 mdps/digit)

// Variáveis internas de calibração, filtragem e estado do driver
static float bias_x = 0.0f;
static float bias_y = 0.0f;
static float bias_z = 0.0f;

static float filt_x = 0.0f;
static float filt_y = 0.0f;
static float filt_z = 0.0f;

static bool gyro_configured = false;

/* --- Funções auxiliares internas --- */

static HAL_StatusTypeDef Gyro_WriteReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t value) {
    return HAL_I2C_Mem_Write(hi2c, GYRO_I2C_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &value, 1U, GYRO_TIMEOUT_MS);
}

static HAL_StatusTypeDef Gyro_ReadReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t *value) {
    return HAL_I2C_Mem_Read(hi2c, GYRO_I2C_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                            value, 1U, GYRO_TIMEOUT_MS);
}

static HAL_StatusTypeDef Gyro_ReadRawAxes(I2C_HandleTypeDef *hi2c, int16_t *rx, int16_t *ry, int16_t *rz) {
    uint8_t raw[6] = {0};

    // Lê 6 bytes consecutivos (OUT_X_L até OUT_Z_H) em uma única transação I2C
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(hi2c, GYRO_I2C_ADDR,
                                                (uint8_t)(GYRO_REG_OUT_X_L | GYRO_AUTO_INCREMENT),
                                                I2C_MEMADD_SIZE_8BIT, raw, 6U, GYRO_TIMEOUT_MS);
    if (status == HAL_OK) {
        *rx = (int16_t)(((uint16_t)raw[1] << 8) | raw[0]);
        *ry = (int16_t)(((uint16_t)raw[3] << 8) | raw[2]);
        *rz = (int16_t)(((uint16_t)raw[5] << 8) | raw[4]);
    }
    return status;
}

static bool Gyro_ConfigureRegisters(I2C_HandleTypeDef *hi2c) {
    uint8_t who_am_i = 0U;

    if (Gyro_ReadReg(hi2c, GYRO_REG_WHO_AM_I, &who_am_i) != HAL_OK || who_am_i != GYRO_WHO_AM_I_EXPECTED) {
        return false;
    }

    // CTRL_REG1 = 0x0F: ODR = 100 Hz, Cut-off = 12.5 Hz, Modo Normal, eixos X, Y e Z habilitados
    if (Gyro_WriteReg(hi2c, GYRO_REG_CTRL_REG1, 0x0FU) != HAL_OK) {
        return false;
    }

    // CTRL_REG4 = 0x10: Escala Full-Scale de ±500 dps (0.0175 dps/digit)
    if (Gyro_WriteReg(hi2c, GYRO_REG_CTRL_REG4, 0x10U) != HAL_OK) {
        return false;
    }

    return true;
}

/* --- Interface Pública --- */

bool Gyro_Init(I2C_HandleTypeDef *hi2c) {
    if (!Gyro_ConfigureRegisters(hi2c)) {
        gyro_configured = false;
        sys_state.gyro_ok = false;
        return false;
    }

    gyro_configured = true;

    // Calibração inicial do bias com o sensor imóvel (RF02 - antes do loop principal)
    int32_t sum_x = 0;
    int32_t sum_y = 0;
    int32_t sum_z = 0;
    uint16_t valid_samples = 0U;

    for (uint16_t i = 0U; i < GYRO_CALIB_SAMPLES; i++) {
        int16_t rx = 0, ry = 0, rz = 0;
        if (Gyro_ReadRawAxes(hi2c, &rx, &ry, &rz) == HAL_OK) {
            sum_x += rx;
            sum_y += ry;
            sum_z += rz;
            valid_samples++;
        }
        HAL_Delay(5U); // Aguarda nova amostra disponível (permitido apenas na inicialização)
    }

    if (valid_samples > 0U) {
        bias_x = ((float)sum_x / (float)valid_samples) * GYRO_SENSITIVITY_DPS;
        bias_y = ((float)sum_y / (float)valid_samples) * GYRO_SENSITIVITY_DPS;
        bias_z = ((float)sum_z / (float)valid_samples) * GYRO_SENSITIVITY_DPS;
    }

    // Reinicia estado do filtro e ângulo acumulado
    filt_x = 0.0f;
    filt_y = 0.0f;
    filt_z = 0.0f;
    sys_state.angle_z_deg = 0.0f;
    sys_state.gyro_ok = true;

    return true;
}

void Gyro_Update(I2C_HandleTypeDef *hi2c) {
    // Reconfigura o sensor caso tenha sido reconectado após falha inicial ou queda de energia
    if (!gyro_configured) {
        if (!Gyro_ConfigureRegisters(hi2c)) {
            sys_state.gyro_ok = false;
            return;
        }
        gyro_configured = true;
    }

    int16_t rx = 0, ry = 0, rz = 0;
    if (Gyro_ReadRawAxes(hi2c, &rx, &ry, &rz) != HAL_OK) {
        sys_state.gyro_ok = false;
        sys_state.gyro_x_dps = 0.0f;
        sys_state.gyro_y_dps = 0.0f;
        sys_state.gyro_z_dps = 0.0f;
        return; // Aborta sem bloquear o loop principal (RNF04)
    }

    sys_state.gyro_ok = true;

    // 1. Conversão para graus/segundo (°/s) e remoção do bias estático
    float wx = ((float)rx * GYRO_SENSITIVITY_DPS) - bias_x;
    float wy = ((float)ry * GYRO_SENSITIVITY_DPS) - bias_y;
    float wz = ((float)rz * GYRO_SENSITIVITY_DPS) - bias_z;

    // 2. Filtro passa-baixas de primeira ordem: y[n] = alpha * x[n] + (1 - alpha) * y[n-1]
    const float one_minus_alpha = 1.0f - GYRO_FILTER_ALPHA;
    filt_x = (GYRO_FILTER_ALPHA * wx) + (one_minus_alpha * filt_x);
    filt_y = (GYRO_FILTER_ALPHA * wy) + (one_minus_alpha * filt_y);
    filt_z = (GYRO_FILTER_ALPHA * wz) + (one_minus_alpha * filt_z);

    sys_state.gyro_x_dps = filt_x;
    sys_state.gyro_y_dps = filt_y;
    sys_state.gyro_z_dps = filt_z;

    // 3. Integração numérica da variação angular em Z: theta[n] = theta[n-1] + w[n] * dt
    sys_state.angle_z_deg += filt_z * GYRO_DT_SEC;
}

void Gyro_ResetAngle(void) {
    sys_state.angle_z_deg = 0.0f;
}
