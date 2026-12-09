/*
 * Trabalho Final - Microcontroladores
 * Link optico FSO com laser e fototransistor TIL78
 * Protocolo serial 8-E-1 feito na mao (OOK) + LCD I2C 16x2
 *
 * Monitor Serial (115200):
 * - digita texto + Enter -> envia pelo laser
 * - digita CAL + Enter   -> recalibra o sensor
 */

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// pinos do ESP32
#define PIN_LASER     27    // modulo laser
#define PIN_TIL78     34    // fototransistor (ADC)
#define I2C_SDA       21
#define I2C_SCL       22

// configuracao do LCD
#define LCD_ADDR      0x27
#define LCD_COLS      16
#define LCD_ROWS      2

// velocidade do link em bps (50 bps da pra ver piscando e nao fica tao lento)
#define BAUD_RATE     50
const uint32_t BIT_DURATION_US = 1000000UL / BAUD_RATE;

LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);

// valores da calibracao do ADC
uint16_t adcFloor      = 150;   // luz ambiente (laser apagado)
uint16_t adcPeak       = 3000;  // laser batendo direto no sensor
uint16_t adcThreshold  = 1500;  // ponto medio entre 0 e 1
uint16_t adcThreshHigh = 1580;  // limiar de subida (histerese)
uint16_t adcThreshLow  = 1420;  // limiar de descida (histerese)
uint16_t latestAdc     = 0;

// fila circular e variaveis do transmissor
#define TX_BUF_SIZE 128
char     txBuffer[TX_BUF_SIZE];
uint8_t  txHead       = 0;
uint8_t  txTail       = 0;
uint8_t  txCount      = 0;

bool     txActive     = false;
uint8_t  txByte       = 0;
uint8_t  txParityBit  = 0;
int8_t   txBitIndex   = -1;     // -1 = start bit, 0..7 = dados, 8 = paridade, 9..11 = stop/guarda
uint32_t lastTxMicros = 0;

// maquina de estados do receptor
enum RxState {
  RX_IDLE,
  RX_START_BIT,
  RX_DATA_BITS,
  RX_PARITY_BIT,
  RX_STOP_BIT
};

RxState  rxState          = RX_IDLE;
uint32_t lastRxMicros     = 0;
uint8_t  rxBitIndex       = 0;
uint8_t  rxCurrentByte    = 0;
uint8_t  rxReceivedParity = 0;

uint32_t lowSignalStartMs = 0;
bool     beamObstructed   = false;
bool     lcdNeedsUpdate   = true;

String   rxTexto          = ""; // texto recebido pra mostrar no LCD

// calcula paridade par fazendo xor de todos os bits do byte
uint8_t calcularParidadePar(uint8_t b) {
  b ^= b >> 4;
  b ^= b >> 2;
  b ^= b >> 1;
  return b & 0x01;
}

// converte leitura do ADC pra 0..100%
int calcularRssi(uint16_t adc) {
  int topo = max((int)adcPeak, (int)adcFloor + 200);
  return constrain(map(adc, adcFloor, topo, 0, 100), 0, 100);
}

// define uma faixa de histerese em volta do limiar pra evitar ruido na transicao
void atualizarHisterese(uint16_t limiar, uint16_t amplitude) {
  uint16_t hist = max(35, (int)(amplitude / 16));
  adcThreshold  = limiar;
  adcThreshHigh = min(4095, (int)limiar + (int)hist);
  adcThreshLow  = max(0, (int)limiar - (int)hist);
}

// formata a linha com 16 chars fixos pra nao sobrar sujeira no LCD
void escreverLinhaLCD(uint8_t linha, const char *texto) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16.16s", texto);
  lcd.setCursor(0, linha);
  lcd.print(buf);
}

// calibracao em 2 pontos: mede com laser desligado e depois ligado
void calibrarSensor() {
  txActive = false;
  rxState = RX_IDLE;

  escreverLinhaLCD(0, "Calibrando...");
  escreverLinhaLCD(1, "Aguarde...");

  // mede piso de ruido (laser desligado)
  digitalWrite(PIN_LASER, LOW);
  delay(20);
  uint32_t somaFloor = 0;
  for (int i = 0; i < 20; i++) {
    somaFloor += analogRead(PIN_TIL78);
    delay(2);
  }
  adcFloor = somaFloor / 20;

  // mede pico de sinal (laser ligado)
  digitalWrite(PIN_LASER, HIGH);
  delay(20);
  uint32_t somaPeak = 0;
  for (int i = 0; i < 20; i++) {
    somaPeak += analogRead(PIN_TIL78);
    delay(2);
  }
  adcPeak = somaPeak / 20;

  int span = (int)adcPeak - (int)adcFloor;
  if (span >= 250) {
    atualizarHisterese((adcFloor + adcPeak) / 2, (uint16_t)span);
    Serial.printf("[CAL OK] Piso=%u | Pico=%u | Limiar=%u\n", adcFloor, adcPeak, adcThreshold);
  } else {
    Serial.printf("[CAL AVISO] Feixe desalinhado! Piso=%u | Pico=%u\n", adcFloor, adcPeak);
  }

  beamObstructed = false;
  lowSignalStartMs = 0;
  lcdNeedsUpdate = true;
}

void enfileirarTexto(const char *texto) {
  while (*texto) {
    if (txCount >= TX_BUF_SIZE) break;
    txBuffer[txHead] = *texto++;
    txHead = (txHead + 1) % TX_BUF_SIZE;
    txCount++;
  }
}

// transmissor 8-E-1 usando micros() pra nao travar a recepcao
void transmissorTick() {
  if (!txActive) {
    if (txCount > 0) {
      txByte = (uint8_t)txBuffer[txTail];
      txTail = (txTail + 1) % TX_BUF_SIZE;
      txCount--;

      txParityBit  = calcularParidadePar(txByte);
      txActive     = true;
      txBitIndex   = -1;
      lastTxMicros = micros();
      digitalWrite(PIN_LASER, LOW); // start bit vai pra 0
    } else {
      // em repouso o laser fica aceso (portadora em 1)
      digitalWrite(PIN_LASER, HIGH);
    }
    return;
  }

  uint32_t agora = micros();
  if (agora - lastTxMicros >= BIT_DURATION_US) {
    lastTxMicros += BIT_DURATION_US;
    txBitIndex++;

    if (txBitIndex >= 0 && txBitIndex <= 7) {
      // manda os 8 bits de dados comecando pelo menos significativo (LSB)
      digitalWrite(PIN_LASER, ((txByte >> txBitIndex) & 0x01) ? HIGH : LOW);
    } else if (txBitIndex == 8) {
      // bit de paridade
      digitalWrite(PIN_LASER, txParityBit ? HIGH : LOW);
    } else if (txBitIndex >= 9 && txBitIndex <= 11) {
      // stop bit + 2 bits de guarda em HIGH pro receptor sincronizar o proximo byte
      digitalWrite(PIN_LASER, HIGH);
    } else {
      txActive = false;
    }
  }
}

// receptor 8-E-1 com schmitt trigger + filtro de maioria
void receptorTick() {
  uint32_t agora = micros();
  uint16_t adcRaw = analogRead(PIN_TIL78);
  latestAdc = adcRaw;

  // schmitt trigger simples com histerese
  static uint8_t nivelBruto = 1;
  if (adcRaw >= adcThreshHigh)      nivelBruto = 1;
  else if (adcRaw <= adcThreshLow)  nivelBruto = 0;

  // pega as 3 ultimas leituras e decide pela maioria (segura pico de ruido)
  static uint8_t s0 = 1, s1 = 1, s2 = 1;
  s2 = s1; s1 = s0; s0 = nivelBruto;
  uint8_t sinal = (s0 + s1 + s2 >= 2) ? 1 : 0;

  // se ficar em 0 por mais tempo que 1 byte inteiro, alguem bloqueou o feixe
  uint32_t tempoMaxQuadroMs = (BIT_DURATION_US * 13UL) / 1000UL + 80UL;
  if (sinal == 0) {
    if (lowSignalStartMs == 0) lowSignalStartMs = millis();
    if (millis() - lowSignalStartMs > tempoMaxQuadroMs && !beamObstructed) {
      beamObstructed = true;
      lcdNeedsUpdate = true;
      Serial.println("\n[ALERTA] Feixe obstruido!");
    }
  } else {
    lowSignalStartMs = 0;
    if (beamObstructed) {
      beamObstructed = false;
      lcdNeedsUpdate = true;
      Serial.println("\n[OK] Feixe voltou.");
    }
  }

  switch (rxState) {
    case RX_IDLE:
      // borda de descida = comeco do start bit
      if (sinal == 0 && !beamObstructed) {
        rxState = RX_START_BIT;
        lastRxMicros = agora;
      }
      break;

    case RX_START_BIT:
      // espera meio bit pra amostrar bem no centro do pulso
      if (agora - lastRxMicros >= (BIT_DURATION_US / 2)) {
        if (sinal == 0) {
          rxState = RX_DATA_BITS;
          lastRxMicros = agora;
          rxBitIndex = 0;
          rxCurrentByte = 0;
        } else {
          // era so ruido, volta pro idle
          rxState = RX_IDLE;
        }
      }
      break;

    case RX_DATA_BITS:
      if (agora - lastRxMicros >= BIT_DURATION_US) {
        lastRxMicros += BIT_DURATION_US;
        if (sinal == 1) rxCurrentByte |= (1 << rxBitIndex);
        rxBitIndex++;
        if (rxBitIndex >= 8) {
          rxState = RX_PARITY_BIT;
        }
      }
      break;

    case RX_PARITY_BIT:
      if (agora - lastRxMicros >= BIT_DURATION_US) {
        lastRxMicros += BIT_DURATION_US;
        rxReceivedParity = sinal;
        rxState = RX_STOP_BIT;
      }
      break;

    case RX_STOP_BIT:
      if (agora - lastRxMicros >= BIT_DURATION_US) {
        uint8_t stopBit = sinal;
        uint8_t paridadeEsperada = calcularParidadePar(rxCurrentByte);

        if (stopBit == 0) {
          Serial.print("[ERRO STOP] ");
          rxTexto += '?';
        } else if (rxReceivedParity != paridadeEsperada) {
          Serial.print("[ERRO PARIDADE] ");
          rxTexto += '?';
        } else {
          char c = (rxCurrentByte >= 32 && rxCurrentByte <= 126) ? (char)rxCurrentByte : '?';
          Serial.print(c);
          rxTexto += c;
        }

        // guarda so os ultimos 16 caracteres pra caber no display
        if (rxTexto.length() > 16) {
          rxTexto = rxTexto.substring(rxTexto.length() - 16);
        }

        lcdNeedsUpdate = true;
        rxState = RX_IDLE;
      }
      break;
  }
}

void atualizarLCD() {
  static uint32_t ultimoLcdMs = 0;
  uint32_t agora = millis();

  if (!lcdNeedsUpdate && (agora - ultimoLcdMs < 500)) return;
  ultimoLcdMs = agora;
  lcdNeedsUpdate = false;

  char linha0[17];
  if (beamObstructed) {
    snprintf(linha0, sizeof(linha0), "!FEIXE OBSTRUIDO");
  } else {
    int rssi = calcularRssi(latestAdc);
    snprintf(linha0, sizeof(linha0), "FSO %3dbps %3d%%", BAUD_RATE, rssi);
  }

  escreverLinhaLCD(0, linha0);
  if (rxTexto.length() == 0) {
    escreverLinhaLCD(1, "Aguardando RX...");
  } else {
    escreverLinhaLCD(1, rxTexto.c_str());
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LASER, OUTPUT);
  digitalWrite(PIN_LASER, HIGH); // ja liga o laser em repouso
  pinMode(PIN_TIL78, INPUT);
  analogReadResolution(12);      // ADC do ESP32 em 12 bits (0..4095)

  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  escreverLinhaLCD(0, "Link Optico FSO");
  escreverLinhaLCD(1, "Iniciando...");

  delay(300);
  calibrarSensor();

  Serial.println("\n=== LINK OPTICO FSO PRONTO ===");
  Serial.println("Digite uma mensagem para enviar pelo laser ou CAL para recalibrar.");
}

void loop() {
  // le o que foi digitado no Monitor Serial
  if (Serial.available() > 0) {
    String entrada = Serial.readStringUntil('\n');
    entrada.trim();

    if (entrada.equalsIgnoreCase("CAL")) {
      calibrarSensor();
    } else if (entrada.length() > 0) {
      Serial.print("\n[TX] Enviando: ");
      Serial.println(entrada);
      enfileirarTexto(entrada.c_str());
    }
  }

  transmissorTick();
  receptorTick();
  atualizarLCD();
}
