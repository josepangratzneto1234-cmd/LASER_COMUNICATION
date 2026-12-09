#pragma once
#include "pinout.h"

struct FrameRecord {
  uint32_t id;
  char ch;
  uint8_t rawByte;
  char bits[9];
  uint8_t parityBit;
  uint8_t stopBit;
  uint8_t status; // 0 = OK, 1 = Erro Paridade, 2 = Erro Stop/Obstrução
};

struct LiveBitState {
  uint8_t phase;       // 0:Idle, 1:Start, 2:Data, 3:Paridade, 4:Stop, 5:Concluído
  uint8_t bitsCount;   // 0..8
  uint8_t byteSoFar;
  int8_t  parityBit;   // -1 = pendente
  int8_t  stopBit;     // -1 = pendente
  uint8_t frameStatus; // 0:OK, 1:Paridade, 2:Stop
  uint8_t opticalBit;  // Nível instantâneo (0 ou 1)
};

struct FsoSnapshot {
  uint16_t adc;
  uint16_t floor;
  uint16_t peak;
  uint16_t threshold;
  uint8_t  speedLvl;
  bool     obstructed;
  bool     forceCut;
  bool     loopMode;
  bool     smartCity;
  bool     alignMode;
  bool     txBusy;
  uint32_t totalFrames;
  uint32_t txTotalBytes;
  uint32_t parityErrors;
  uint32_t stopErrors;
  bool     bertActive;
  uint32_t bertBytes;
  uint32_t bertBitErrors;
  LiveBitState live;
  char     rxText[RX_TEXT_MAX + 1];
  uint16_t scope[SCOPE_LEN];
  FrameRecord frames[MAX_FRAMES];
  uint8_t  frameCount;
};

struct CalResult {
  bool     ok;
  uint16_t floor;
  uint16_t peak;
  uint16_t threshold;
};

// Ciclo da camada física óptica (Core 1)
void fsoInit();
void fsoTick();

// API thread-safe para a interface Web
void fsoGetSnapshot(FsoSnapshot &out);
int  fsoComputeRssi(uint16_t adc, uint16_t floorVal, uint16_t peakVal);

void fsoSetSpeed(uint8_t level);
void fsoSetThreshold(uint16_t val);
void fsoSetLoopInterval(uint16_t ms);
bool fsoEnqueueText(const char *data, size_t len);
bool fsoIsBeamCut();

void fsoToggleLoop(const char *msg);
void fsoToggleSmartCity();
void fsoToggleBlock();
void fsoToggleAlign();
void fsoStartBert();
CalResult fsoRunCalibrationBlocking();
void fsoClearStats();