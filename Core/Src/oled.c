/*
 * oled.c
 *
 *  Created on: 13 de dez. de 2026
 *      Author: iante
 */


#include "oled.h"
#include "app_fsm.h"
#include <stdio.h>
#include <string.h>

// Framebuffer em RAM: 128 colunas x 8 páginas (64 pixels de altura / 8 bits por página)
static uint8_t oled_buf[OLED_WIDTH * (OLED_HEIGHT / 8U)];
static bool oled_ready = false;

// Fonte ASCII 5x7 compacta (caracteres de 0x20 ' ' até 0x5F '_')
static const uint8_t font5x7[64][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // ' ' (0x20)
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // '!'
    {0x00, 0x07, 0x00, 0x07, 0x00}, // '"'
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // '#'
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // '$'
    {0x23, 0x13, 0x08, 0x64, 0x62}, // '%'
    {0x36, 0x49, 0x55, 0x22, 0x50}, // '&'
    {0x00, 0x05, 0x03, 0x00, 0x00}, // '''
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // '('
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // ')'
    {0x14, 0x08, 0x3E, 0x08, 0x14}, // '*'
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // '+'
    {0x00, 0x50, 0x30, 0x00, 0x00}, // ','
    {0x08, 0x08, 0x08, 0x08, 0x08}, // '-'
    {0x00, 0x60, 0x60, 0x00, 0x00}, // '.'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // '/'
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // '0' (0x30)
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // '1'
    {0x42, 0x61, 0x51, 0x49, 0x46}, // '2'
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // '3'
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // '4'
    {0x27, 0x45, 0x45, 0x45, 0x39}, // '5'
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // '6'
    {0x01, 0x71, 0x09, 0x05, 0x03}, // '7'
    {0x36, 0x49, 0x49, 0x49, 0x36}, // '8'
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // '9'
    {0x00, 0x36, 0x36, 0x00, 0x00}, // ':'
    {0x00, 0x56, 0x36, 0x00, 0x00}, // ';'
    {0x08, 0x14, 0x22, 0x41, 0x00}, // '<'
    {0x14, 0x14, 0x14, 0x14, 0x14}, // '='
    {0x00, 0x41, 0x22, 0x14, 0x08}, // '>'
    {0x02, 0x01, 0x51, 0x09, 0x06}, // '?'
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // '@' (0x40)
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 'A'
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 'B'
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 'C'
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 'D'
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 'E'
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 'F'
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 'G'
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 'H'
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // 'I'
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // 'J'
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // 'K'
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // 'L'
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 'M'
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 'N'
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 'O'
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 'P' (0x50)
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 'Q'
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // 'R'
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 'S'
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // 'T'
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 'U'
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 'V'
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 'W'
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 'X'
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 'Y'
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 'Z'
    {0x00, 0x7F, 0x41, 0x41, 0x00}, // '['
    {0x02, 0x04, 0x08, 0x10, 0x20}, // '\'
    {0x00, 0x41, 0x41, 0x7F, 0x00}, // ']'
    {0x04, 0x02, 0x01, 0x02, 0x04}, // '^'
    {0x40, 0x40, 0x40, 0x40, 0x40}  // '_' (0x5F)
};

/* --- Funções auxiliares internas --- */

static HAL_StatusTypeDef OLED_WriteCmd(I2C_HandleTypeDef *hi2c, uint8_t cmd) {
    // Control byte 0x00 indica envio de comando ao SSD1315
    return HAL_I2C_Mem_Write(hi2c, OLED_I2C_ADDR, 0x00U, I2C_MEMADD_SIZE_8BIT,
                             &cmd, 1, OLED_TIMEOUT_MS);
}

static void OLED_ClearBuffer(void) {
    memset(oled_buf, 0x00, sizeof(oled_buf));
}

// Escreve uma string na página (0..7) e coluna inicial x (0..127)
static void OLED_DrawString(uint8_t page, uint8_t x, const char *str) {
    if (page >= 8U) return;

    while (*str != '\0' && (x + 5U) <= OLED_WIDTH) {
        char c = *str++;
        // Converte letras minúsculas para maiúsculas automaticamente
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (c < 0x20 || c > 0x5F) {
            c = '?';
        }

        uint8_t idx = (uint8_t)(c - 0x20);
        uint16_t offset = (uint16_t)page * OLED_WIDTH + x;

        for (uint8_t col = 0; col < 5U; col++) {
            oled_buf[offset + col] = font5x7[idx][col];
        }
        oled_buf[offset + 5U] = 0x00; // 1 pixel de espaçamento entre letras
        x += 6U;
    }
}

// Transfere o framebuffer de 1024 bytes para a GDDRAM do display página por página
static bool OLED_Flush(I2C_HandleTypeDef *hi2c) {
    for (uint8_t page = 0; page < 8U; page++) {
        if (OLED_WriteCmd(hi2c, (uint8_t)(0xB0U + page)) != HAL_OK) return false;
        if (OLED_WriteCmd(hi2c, 0x00U) != HAL_OK) return false; // Coluna baixa = 0
        if (OLED_WriteCmd(hi2c, 0x10U) != HAL_OK) return false; // Coluna alta = 0

        // Control byte 0x40 indica envio de dados gráficos (pixels)
        if (HAL_I2C_Mem_Write(hi2c, OLED_I2C_ADDR, 0x40U, I2C_MEMADD_SIZE_8BIT,
                              &oled_buf[page * OLED_WIDTH], OLED_WIDTH,
                              OLED_TIMEOUT_MS) != HAL_OK) {
            return false;
        }
    }
    return true;
}

/* --- Interface Pública --- */

bool OLED_Init(I2C_HandleTypeDef *hi2c) {
    if (HAL_I2C_IsDeviceReady(hi2c, OLED_I2C_ADDR, 2, OLED_TIMEOUT_MS) != HAL_OK) {
        oled_ready = false;
        return false;
    }

    // Sequência de inicialização padrão para OLED 128x64 (SSD1315 / SSD1306)
    const uint8_t init_cmds[] = {
        0xAE,       // Display OFF
        0x20, 0x02, // Page Addressing Mode
        0xB0,       // Page Start Address = 0
        0xC8,       // COM Output Scan Direction remapped (orientação normal)
        0x00,       // Low Column Address = 0
        0x10,       // High Column Address = 0
        0x40,       // Display Start Line = 0
        0x81, 0x7F, // Contraste médio (0x7F)
        0xA1,       // Segment Re-map (coluna 127 mapeada em SEG0)
        0xA6,       // Normal Display (não invertido)
        0xA8, 0x3F, // Multiplex Ratio = 64 (0x3F)
        0xA4,       // Output follows RAM content
        0xD3, 0x00, // Display Offset = 0
        0xD5, 0x80, // Display Clock Divide Ratio / Oscillator Frequency
        0xD9, 0xF1, // Pre-charge Period
        0xDA, 0x12, // COM Pins Hardware Configuration (128x64)
        0xDB, 0x40, // VCOMH Deselect Level
        0x8D, 0x14, // Habilita Charge Pump interno
        0xAF        // Display ON
    };

    for (uint8_t i = 0; i < sizeof(init_cmds); i++) {
        if (OLED_WriteCmd(hi2c, init_cmds[i]) != HAL_OK) {
            oled_ready = false;
            return false;
        }
    }

    OLED_ClearBuffer();
    oled_ready = OLED_Flush(hi2c);
    return oled_ready;
}

void OLED_Update(I2C_HandleTypeDef *hi2c) {
    char line[24];

    // Tenta reinicializar caso o OLED tenha sido reconectado após falha I2C (RNF04)
    if (!oled_ready) {
        if (!OLED_Init(hi2c)) {
            return;
        }
    }

    OLED_ClearBuffer();

    switch (sys_state.active_screen) {
        case 0: // TELA 1: Localização, Velocidade e Status do Fix (RF04)
            OLED_DrawString(0, 0, "SMARTDRIVE [1/3] GPS");

            if (!sys_state.gps_online) {
                OLED_DrawString(2, 0, "STATUS: SEM SINAL");
                OLED_DrawString(4, 0, "LAT: ---");
                OLED_DrawString(5, 0, "LON: ---");
            } else if (!sys_state.gps_fix_valid) {
                OLED_DrawString(2, 0, "STATUS: SEM FIX");
                OLED_DrawString(4, 0, "LAT: AGUARDANDO...");
                OLED_DrawString(5, 0, "LON: AGUARDANDO...");
            } else {
                OLED_DrawString(2, 0, "STATUS: FIX VALIDO");
                snprintf(line, sizeof(line), "LAT: %.5f", sys_state.latitude);
                OLED_DrawString(4, 0, line);
                snprintf(line, sizeof(line), "LON: %.5f", sys_state.longitude);
                OLED_DrawString(5, 0, line);
            }

            snprintf(line, sizeof(line), "VEL:%5.1fKM/H SAT:%u",
                     sys_state.speed_kmh, sys_state.satellites);
            OLED_DrawString(7, 0, line);
            break;

        case 1: // TELA 2: Velocidades Angulares e Eventos (RF04)
            OLED_DrawString(0, 0, "SMARTDRIVE [2/3] GYRO");

            if (!sys_state.gyro_ok) {
                OLED_DrawString(2, 0, "ERRO I2C GIROSCOPIO");
            } else {
                snprintf(line, sizeof(line), "GX:%6.1f GY:%6.1f",
                         sys_state.gyro_x_dps, sys_state.gyro_y_dps);
                OLED_DrawString(2, 0, line);

                snprintf(line, sizeof(line), "GZ:%6.1f DPS", sys_state.gyro_z_dps);
                OLED_DrawString(4, 0, line);

                snprintf(line, sizeof(line), "ANG Z:%6.1f DEG", sys_state.angle_z_deg);
                OLED_DrawString(5, 0, line);
            }

            snprintf(line, sizeof(line), "EVT: %s",
                     sys_state.active_event_str ? sys_state.active_event_str : "NONE");
            OLED_DrawString(7, 0, line);
            break;

        case 2: // TELA 3: Temperatura, Luminosidade e Potenciômetro (RF04)
        default:
            OLED_DrawString(0, 0, "SMARTDRIVE [3/3] AMB");

            if (!sys_state.pcf_ok) {
                OLED_DrawString(3, 0, "ERRO I2C PCF8591");
            } else {
                snprintf(line, sizeof(line), "TEMP: %5.1f C", sys_state.temp_c);
                OLED_DrawString(2, 0, line);

                snprintf(line, sizeof(line), "LUZ:  %5.1f %%", sys_state.light_pct);
                OLED_DrawString(4, 0, line);

                snprintf(line, sizeof(line), "POT:  %5.1f %%", sys_state.pot_pct);
                OLED_DrawString(6, 0, line);
            }
            break;
    }

    if (!OLED_Flush(hi2c)) {
        oled_ready = false; // Sinaliza perda do display sem travar o loop principal
    }
}
