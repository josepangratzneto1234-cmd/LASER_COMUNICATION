#include "interface_comunicacao.h"
#include "interface_lcd.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const uint16_t BAUD_LEVELS[12] = {0, 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000, 2000};

static LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);
static portMUX_TYPE phyMux = portMUX_INITIALIZER_UNLOCKED;

// Parâmetros do canal óptico
static volatile uint8_t  currentSpeedLevel = 6; // 50 bps
static volatile uint32_t bitDurationUs     = 1000000UL / 50;
static volatile uint16_t adcNoiseFloor     = 150;
static volatile uint16_t adcPeakRef        = 3000;
static volatile uint16_t adcThreshold      = 1500;
static volatile uint16_t adcThreshHigh     = 1580;
static volatile uint16_t adcThreshLow      = 1420;
static volatile uint16_t latestAdcSample   = 0;

static volatile bool calRequested = false;
static volatile bool calDone      = false;
static volatile bool calOk        = false;

// Fila circular TX e modos de geração
static char     txRingBuf[TX_BUF_SIZE];
static volatile uint16_t txHead  = 0;
static volatile uint16_t txTail  = 0;
static volatile uint16_t txCount = 0;

static char     loopMessage[84]    = "SMART CITY FSO 2026 ";
static volatile bool     loopMode          = false;
static volatile bool     smartCityMode     = false;
static volatile bool     forceBeamCut      = false;
static volatile bool     alignMode         = false;
static volatile uint16_t loopIntervalMs    = 1500;
static uint32_t lastLoopTriggerMs          = 0;
static uint32_t smartCitySeq               = 1;

// Estado TX
static bool     txActive       = false;
static uint8_t  txByte         = 0;
static uint8_t  txParityBit    = 0;
static int8_t   txBitIndex     = -1;
static uint32_t lastTxMicros   = 0;
static volatile uint32_t txBytesCounter = 0;

// Teste BERT (0x55 = 01010101)
static volatile uint16_t bertRemaining  = 0;
static volatile bool     bertActive     = false;
static volatile uint32_t bertTotalBytes = 0;
static volatile uint32_t bertBitErrors  = 0;

// Estado RX e histórico
enum RxState { RX_IDLE, RX_START_BIT, RX_DATA_BITS, RX_PARITY_BIT, RX_STOP_BIT };
static RxState  rxState          = RX_IDLE;
static uint32_t lastRxMicros     = 0;
static uint8_t  rxBitIndex       = 0;
static uint8_t  rxCurrentByte    = 0;
static uint8_t  rxReceivedParity = 0;

static uint32_t lowSignalStartMs = 0;
static volatile bool beamObstructed = false;
static volatile bool lcdNeedsUpdate = false;

static LiveBitState liveState = {0, 0, 0, -1, -1, 0, 1};

static uint16_t scopeBuf[SCOPE_LEN];
static uint8_t  scopeHead       = 0;
static uint32_t lastScopeMicros = 0;

static FrameRecord frameHistory[MAX_FRAMES];
static uint8_t  frameCount          = 0;
static uint32_t totalFramesCounter  = 0;
static uint32_t parityErrorsCounter = 0;
static uint32_t stopErrorsCounter   = 0;

static char    rxTextBuf[RX_TEXT_MAX + 1] = "";
static uint8_t rxTextLen                  = 0;

// ------------------------------------------
// Helpers internos
// ------------------------------------------
static inline uint8_t calculateEvenParity(uint8_t b) {
  b ^= b >> 4;
  b ^= b >> 2;
  b ^= b >> 1;
  return b & 0x01;
}

static void updateHysteresis(uint16_t thresh, uint16_t span) {
  uint16_t hyst = max(35, (int)(span / 16));
  adcThreshold  = thresh;
  adcThreshHigh = min(4095, (int)thresh + (int)hyst);
  adcThreshLow  = max(0, (int)thresh - (int)hyst);
}

static void clearTxRingLocked() {
  txHead = 0;
  txTail = 0;
  txCount = 0;
}

static void pushFrameAndChar(char ch, uint8_t rawByte, uint8_t parBit, uint8_t stopBit, uint8_t status) {
  portENTER_CRITICAL(&phyMux);
  totalFramesCounter++;
  if (status == 1) parityErrorsCounter++;
  else if (status == 2) stopErrorsCounter++;

  int limit = (frameCount < MAX_FRAMES) ? frameCount : (MAX_FRAMES - 1);
  for (int i = limit; i > 0; i--) {
    frameHistory[i] = frameHistory[i - 1];
  }

  FrameRecord &rec = frameHistory[0];
  rec.id = totalFramesCounter;
  rec.ch = ch;
  rec.rawByte = rawByte;
  for (int i = 7; i >= 0; i--) {
    rec.bits[7 - i] = ((rawByte >> i) & 0x01) ? '1' : '0';
  }
  rec.bits[8] = '\0';
  rec.parityBit = parBit;
  rec.stopBit = stopBit;
  rec.status = status;
  if (frameCount < MAX_FRAMES) frameCount++;

  char outCh = (status == 0) ? ch : '?';
  if (rxTextLen >= RX_TEXT_MAX) {
    memmove(rxTextBuf, rxTextBuf + 1, RX_TEXT_MAX - 1);
    rxTextBuf[RX_TEXT_MAX - 1] = outCh;
  } else {
    rxTextBuf[rxTextLen++] = outCh;
    rxTextBuf[rxTextLen] = '\0';
  }

  if (bertActive) {
    bertTotalBytes++;
    bertBitErrors += __builtin_popcount(rawByte ^ 0x55);
    if (bertTotalBytes >= BERT_TARGET_BYTES) bertActive = false;
  }

  liveState.phase = 5;
  liveState.stopBit = (int8_t)stopBit;
  liveState.frameStatus = status;
  lcdNeedsUpdate = true;
  portEXIT_CRITICAL(&phyMux);
}

// ------------------------------------------
// Calibração 2 pontos (executada no Core 1)
// ------------------------------------------
static void runDualPointCalibration() {
  txActive = false;
  rxState = RX_IDLE;
  forceBeamCut = false;
  portENTER_CRITICAL(&phyMux);
  clearTxRingLocked();
  portEXIT_CRITICAL(&phyMux);

  digitalWrite(PIN_LASER, LOW);
  delay(15);
  uint32_t sumFloor = 0;
  for (int i = 0; i < 20; i++) { sumFloor += analogRead(PIN_TIL78); delay(1); }
  uint16_t measuredFloor = sumFloor / 20;

  digitalWrite(PIN_LASER, HIGH);
  delay(15);
  uint32_t sumPeak = 0;
  for (int i = 0; i < 20; i++) { sumPeak += analogRead(PIN_TIL78); delay(1); }
  uint16_t measuredPeak = sumPeak / 20;

  int span = (int)measuredPeak - (int)measuredFloor;
  portENTER_CRITICAL(&phyMux);
  adcNoiseFloor = measuredFloor;
  adcPeakRef    = measuredPeak;
  if (span >= 250) {
    updateHysteresis((measuredFloor + measuredPeak) / 2, (uint16_t)span);
    calOk = true;
  } else {
    calOk = false;
  }
  beamObstructed = false;
  lowSignalStartMs = 0;
  liveState.phase = 0;
  lcdNeedsUpdate = true;
  calDone = true;
  portEXIT_CRITICAL(&phyMux);
}

// ------------------------------------------
// Transmissor OOK 8-E-1
// ------------------------------------------
static void handleTransmitter() {
  if (forceBeamCut) {
    digitalWrite(PIN_LASER, LOW);
    txActive = false;
    portENTER_CRITICAL(&phyMux);
    clearTxRingLocked();
    portEXIT_CRITICAL(&phyMux);
    return;
  }

  if (!txActive && txCount == 0) {
    if (bertRemaining > 0) {
      char u = 'U'; // 0x55
      fsoEnqueueText(&u, 1);
      bertRemaining--;
    } else if (smartCityMode && (millis() - lastLoopTriggerMs >= loopIntervalMs)) {
      int rssi = fsoComputeRssi(latestAdcSample, adcNoiseFloor, adcPeakRef);
      int tempC = 24 + (smartCitySeq % 5);
      char pkt[40];
      int n = snprintf(pkt, sizeof(pkt), "[SC#%03lu T:%dC LUX:%d%%] ", (unsigned long)smartCitySeq++, tempC, rssi);
      if (n > 0) fsoEnqueueText(pkt, (size_t)n);
      lastLoopTriggerMs = millis();
    } else if (loopMode && (millis() - lastLoopTriggerMs >= loopIntervalMs)) {
      fsoEnqueueText(loopMessage, strlen(loopMessage));
      lastLoopTriggerMs = millis();
    }
  }

  if (!txActive) {
    uint8_t nextByte = 0;
    bool hasByte = false;
    portENTER_CRITICAL(&phyMux);
    if (txCount > 0) {
      nextByte = (uint8_t)txRingBuf[txTail];
      txTail = (txTail + 1) % TX_BUF_SIZE;
      txCount--;
      hasByte = true;
    }
    portEXIT_CRITICAL(&phyMux);

    if (hasByte) {
      txByte = nextByte;
      txParityBit = calculateEvenParity(txByte);
      txActive = true;
      txBitIndex = -1; // Start Bit
      lastTxMicros = micros();
      digitalWrite(PIN_LASER, LOW);
    } else {
      digitalWrite(PIN_LASER, HIGH); // Portadora ligada em repouso
    }
    return;
  }

  uint32_t now = micros();
  if (now - lastTxMicros >= bitDurationUs) {
    lastTxMicros += bitDurationUs;
    txBitIndex++;

    if (txBitIndex >= 0 && txBitIndex <= 7) {
      digitalWrite(PIN_LASER, ((txByte >> txBitIndex) & 0x01) ? HIGH : LOW);
    } else if (txBitIndex == 8) {
      digitalWrite(PIN_LASER, txParityBit ? HIGH : LOW);
    } else if (txBitIndex >= 9 && txBitIndex <= 11) {
      digitalWrite(PIN_LASER, HIGH); // Stop bit + 2 bits de guarda
    } else {
      txActive = false;
      txBytesCounter++;
      lastLoopTriggerMs = millis();
    }
  }
}

// ------------------------------------------
// Receptor OOK 8-E-1 (Schmitt + Maioria 3x)
// ------------------------------------------
static void handleReceiver() {
  uint32_t now = micros();
  uint16_t adcRaw = analogRead(PIN_TIL78);
  latestAdcSample = adcRaw;

  uint32_t scopeStepUs = constrain(bitDurationUs / 2, 2500UL, 40000UL);
  if (now - lastScopeMicros >= scopeStepUs) {
    lastScopeMicros = now;
    scopeBuf[scopeHead] = adcRaw;
    scopeHead = (scopeHead + 1) % SCOPE_LEN;
  }

  static uint8_t rawLevel = 1, s0 = 1, s1 = 1, s2 = 1;
  if (adcRaw >= adcThreshHigh) rawLevel = 1;
  else if (adcRaw <= adcThreshLow) rawLevel = 0;

  s2 = s1; s1 = s0; s0 = rawLevel;
  uint8_t signal = (s0 + s1 + s2 >= 2) ? 1 : 0;
  liveState.opticalBit = signal;

  uint32_t maxFrameMs = (bitDurationUs * 13UL) / 1000UL + 80UL;
  if (signal == 0) {
    if (lowSignalStartMs == 0) lowSignalStartMs = millis();
    if (millis() - lowSignalStartMs > maxFrameMs && !beamObstructed) {
      beamObstructed = true;
      lcdNeedsUpdate = true;
    }
  } else {
    lowSignalStartMs = 0;
    if (beamObstructed) {
      beamObstructed = false;
      lcdNeedsUpdate = true;
    }
  }

  switch (rxState) {
    case RX_IDLE:
      if (signal == 0 && !beamObstructed) {
        rxState = RX_START_BIT;
        lastRxMicros = now;
        portENTER_CRITICAL(&phyMux);
        liveState.phase = 1;
        liveState.bitsCount = 0;
        liveState.byteSoFar = 0;
        liveState.parityBit = -1;
        liveState.stopBit = -1;
        liveState.frameStatus = 0;
        portEXIT_CRITICAL(&phyMux);
      }
      break;

    case RX_START_BIT:
      if (now - lastRxMicros >= (bitDurationUs / 2)) {
        if (signal == 0) {
          rxState = RX_DATA_BITS;
          lastRxMicros = now;
          rxBitIndex = 0;
          rxCurrentByte = 0;
          portENTER_CRITICAL(&phyMux);
          liveState.phase = 2;
          portEXIT_CRITICAL(&phyMux);
        } else {
          rxState = RX_IDLE;
          portENTER_CRITICAL(&phyMux);
          liveState.phase = 0;
          portEXIT_CRITICAL(&phyMux);
        }
      }
      break;

    case RX_DATA_BITS:
      if (now - lastRxMicros >= bitDurationUs) {
        lastRxMicros += bitDurationUs;
        if (signal == 1) rxCurrentByte |= (1 << rxBitIndex);
        rxBitIndex++;
        portENTER_CRITICAL(&phyMux);
        liveState.byteSoFar = rxCurrentByte;
        liveState.bitsCount = rxBitIndex;
        if (rxBitIndex >= 8) liveState.phase = 3;
        portEXIT_CRITICAL(&phyMux);
        if (rxBitIndex >= 8) rxState = RX_PARITY_BIT;
      }
      break;

    case RX_PARITY_BIT:
      if (now - lastRxMicros >= bitDurationUs) {
        lastRxMicros += bitDurationUs;
        rxReceivedParity = signal;
        rxState = RX_STOP_BIT;
        portENTER_CRITICAL(&phyMux);
        liveState.parityBit = (int8_t)signal;
        liveState.phase = 4;
        portEXIT_CRITICAL(&phyMux);
      }
      break;

    case RX_STOP_BIT:
      if (now - lastRxMicros >= bitDurationUs) {
        uint8_t stopBit = signal;
        uint8_t expectedParity = calculateEvenParity(rxCurrentByte);
        uint8_t frameStatus = (stopBit == 0) ? 2 : ((rxReceivedParity != expectedParity) ? 1 : 0);
        char displayChar = (rxCurrentByte >= 32 && rxCurrentByte <= 126) ? (char)rxCurrentByte : '?';
        pushFrameAndChar(displayChar, rxCurrentByte, rxReceivedParity, stopBit, frameStatus);
        rxState = RX_IDLE;
      }
      break;
  }
}

static void printLcdLine(uint8_t row, const char *text) {
  char line[17];
  snprintf(line, sizeof(line), "%-16.16s", text);
  lcd.setCursor(0, row);
  lcd.print(line);
}

// ------------------------------------------
// Interface LCD (interface_lcd.h)
// ------------------------------------------
void lcdInit() {
  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  printLcdLine(0, "Link FSO v2.1");
  printLcdLine(1, "AP 192.168.4.1");
  lcdNeedsUpdate = false;
}

void lcdUpdate() {
  static uint32_t lastLcdMs = 0;
  uint32_t now = millis();

  if (alignMode) {
    if (now - lastLcdMs < 160) return;
    lastLcdMs = now;

    uint16_t adc = latestAdcSample;
    int rssi = fsoComputeRssi(adc, adcNoiseFloor, adcPeakRef);
    int bars = (rssi * 14 + 50) / 100;

    char l0[17], l1[17];
    snprintf(l0, sizeof(l0), "ALINHAR ADC:%4u", adc);
    l1[0] = '[';
    for (int i = 0; i < 14; i++) l1[1 + i] = (i < bars) ? '#' : ' ';
    l1[15] = ']';
    l1[16] = '\0';

    printLcdLine(0, l0);
    printLcdLine(1, l1);
    return;
  }

  if (!lcdNeedsUpdate && (now - lastLcdMs < 1000)) return;
  lastLcdMs = now;
  lcdNeedsUpdate = false;

  char l0[17], l1[17];
  if (forceBeamCut) {
    snprintf(l0, sizeof(l0), "!FEIXE CORTADO!");
  } else if (beamObstructed) {
    snprintf(l0, sizeof(l0), "!FEIXE OBSTRUIDO");
  } else {
    int rssi = fsoComputeRssi(latestAdcSample, adcNoiseFloor, adcPeakRef);
    snprintf(l0, sizeof(l0), "FSO %4ubps %3d%%", BAUD_LEVELS[currentSpeedLevel], rssi);
  }

  char rxCopy[RX_TEXT_MAX + 1];
  uint8_t lenCopy = 0;
  portENTER_CRITICAL(&phyMux);
  lenCopy = rxTextLen;
  memcpy(rxCopy, rxTextBuf, lenCopy + 1);
  portEXIT_CRITICAL(&phyMux);

  if (lenCopy == 0) {
    snprintf(l1, sizeof(l1), "v2.1 192.168.4.1");
  } else {
    const char *tail = (lenCopy > 16) ? (rxCopy + lenCopy - 16) : rxCopy;
    snprintf(l1, sizeof(l1), "%s", tail);
  }

  printLcdLine(0, l0);
  printLcdLine(1, l1);
}

// ------------------------------------------
// Interface Comunicação (interface_comunicacao.h)
// ------------------------------------------
void fsoInit() {
  pinMode(PIN_LASER, OUTPUT);
  digitalWrite(PIN_LASER, HIGH);
  pinMode(PIN_TIL78, INPUT);
  analogReadResolution(12);

  uint16_t initAdc = analogRead(PIN_TIL78);
  latestAdcSample = initAdc;
  for (int i = 0; i < SCOPE_LEN; i++) scopeBuf[i] = initAdc;

  fsoSetSpeed(6); // Padrão: 50 bps
}

void fsoTick() {
  if (calRequested) {
    calRequested = false;
    runDualPointCalibration();
  }
  handleTransmitter();
  handleReceiver();
}

int fsoComputeRssi(uint16_t adc, uint16_t floorVal, uint16_t peakVal) {
  int top = max((int)peakVal, (int)floorVal + 200);
  return constrain(map(adc, floorVal, top, 0, 100), 0, 100);
}

void fsoGetSnapshot(FsoSnapshot &out) {
  portENTER_CRITICAL(&phyMux);
  out.adc           = latestAdcSample;
  out.floor         = adcNoiseFloor;
  out.peak          = adcPeakRef;
  out.threshold     = adcThreshold;
  out.speedLvl      = currentSpeedLevel;
  out.obstructed    = beamObstructed;
  out.forceCut      = forceBeamCut;
  out.loopMode      = loopMode;
  out.smartCity     = smartCityMode;
  out.alignMode     = alignMode;
  out.txBusy        = txActive;
  out.totalFrames   = totalFramesCounter;
  out.txTotalBytes  = txBytesCounter;
  out.parityErrors  = parityErrorsCounter;
  out.stopErrors    = stopErrorsCounter;
  out.bertActive    = bertActive;
  out.bertBytes     = bertTotalBytes;
  out.bertBitErrors = bertBitErrors;
  out.live          = liveState;

  memcpy(out.rxText, rxTextBuf, rxTextLen + 1);
  out.frameCount = frameCount;
  memcpy(out.frames, frameHistory, frameCount * sizeof(FrameRecord));
  for (uint8_t i = 0; i < SCOPE_LEN; i++) {
    out.scope[i] = scopeBuf[(scopeHead + i) % SCOPE_LEN];
  }
  portEXIT_CRITICAL(&phyMux);
}

void fsoSetSpeed(uint8_t level) {
  uint8_t clamped = constrain(level, 1, 11);
  portENTER_CRITICAL(&phyMux);
  currentSpeedLevel = clamped;
  bitDurationUs = 1000000UL / BAUD_LEVELS[clamped];
  lcdNeedsUpdate = true;
  portEXIT_CRITICAL(&phyMux);
}

void fsoSetThreshold(uint16_t val) {
  uint16_t clamped = constrain(val, 50, 4000);
  portENTER_CRITICAL(&phyMux);
  uint16_t span = (adcPeakRef > adcNoiseFloor) ? (adcPeakRef - adcNoiseFloor) : 1000;
  updateHysteresis(clamped, span);
  portEXIT_CRITICAL(&phyMux);
}

void fsoSetLoopInterval(uint16_t ms) {
  loopIntervalMs = constrain(ms, 300, 10000);
}

bool fsoEnqueueText(const char *data, size_t len) {
  bool added = false;
  portENTER_CRITICAL(&phyMux);
  for (size_t i = 0; i < len; i++) {
    if (txCount >= TX_BUF_SIZE) break;
    txRingBuf[txHead] = data[i];
    txHead = (txHead + 1) % TX_BUF_SIZE;
    txCount++;
    added = true;
  }
  portEXIT_CRITICAL(&phyMux);
  return added;
}

bool fsoIsBeamCut() {
  return forceBeamCut;
}

void fsoToggleLoop(const char *msg) {
  portENTER_CRITICAL(&phyMux);
  loopMode = !loopMode;
  if (loopMode) {
    smartCityMode = false;
    if (msg && msg[0] != '\0') {
      snprintf(loopMessage, sizeof(loopMessage), "%s ", msg);
    }
    lastLoopTriggerMs = 0;
  }
  portEXIT_CRITICAL(&phyMux);
}

void fsoToggleSmartCity() {
  smartCityMode = !smartCityMode;
  if (smartCityMode) {
    loopMode = false;
    lastLoopTriggerMs = 0;
  }
}

void fsoToggleBlock() {
  forceBeamCut = !forceBeamCut;
  if (!forceBeamCut) {
    beamObstructed = false;
    lowSignalStartMs = 0;
  }
  lcdNeedsUpdate = true;
}

void fsoToggleAlign() {
  alignMode = !alignMode;
  lcdNeedsUpdate = true;
}

void fsoStartBert() {
  if (forceBeamCut) return;
  portENTER_CRITICAL(&phyMux);
  bertTotalBytes = 0;
  bertBitErrors = 0;
  bertRemaining = BERT_TARGET_BYTES;
  bertActive = true;
  portEXIT_CRITICAL(&phyMux);
}

CalResult fsoRunCalibrationBlocking() {
  calDone = false;
  calRequested = true;
  uint32_t t0 = millis();
  while (!calDone && (millis() - t0 < 250)) {
    delay(5);
  }
  CalResult res;
  portENTER_CRITICAL(&phyMux);
  res.ok        = calOk;
  res.floor     = adcNoiseFloor;
  res.peak      = adcPeakRef;
  res.threshold = adcThreshold;
  portEXIT_CRITICAL(&phyMux);
  return res;
}

void fsoClearStats() {
  portENTER_CRITICAL(&phyMux);
  rxTextLen = 0;
  rxTextBuf[0] = '\0';
  frameCount = 0;
  totalFramesCounter = 0;
  parityErrorsCounter = 0;
  stopErrorsCounter = 0;
  txBytesCounter = 0;
  bertTotalBytes = 0;
  bertBitErrors = 0;
  bertActive = false;
  bertRemaining = 0;
  liveState = {0, 0, 0, -1, -1, 0, liveState.opticalBit};
  lcdNeedsUpdate = true;
  portEXIT_CRITICAL(&phyMux);
}