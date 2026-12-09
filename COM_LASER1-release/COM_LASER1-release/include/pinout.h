#pragma once
#include <Arduino.h>

// ==========================================
// HARDWARE E PINOUT (BANCADA VALIDADA)
// ==========================================
#define PIN_LASER     27
#define PIN_TIL78     34
#define I2C_SDA       21
#define I2C_SCL       22
#define LCD_ADDR      0x27
#define LCD_COLS      16
#define LCD_ROWS      2

// ==========================================
// REDE WI-FI (ACCESS POINT)
// ==========================================
#define AP_SSID       "Link_Optico_FSO"
#define AP_PASS       "12345678"

// ==========================================
// CONSTANTES DO PROTOCOLO ÓPTICO (8-E-1)
// ==========================================
#define TX_BUF_SIZE       256
#define RX_TEXT_MAX       120
#define MAX_FRAMES        15
#define SCOPE_LEN         48
#define BERT_TARGET_BYTES 40

// Níveis 1..2: Demo lenta | 3..6: Visual/Padrão | 7..11: Alta taxa
extern const uint16_t BAUD_LEVELS[12];