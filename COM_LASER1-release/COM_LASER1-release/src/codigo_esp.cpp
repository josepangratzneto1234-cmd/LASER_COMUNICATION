#include <Arduino.h>
#include "interface_comunicacao.h"
#include "interface_lcd.h"
#include "interface_web.h"

// Tarefa dedicada no Core 0: Wi-Fi, Servidor HTTP e Display LCD
static void webLcdTask(void *pvParameters) {
  (void)pvParameters;
  for (;;) {
    webHandleClient();
    lcdUpdate();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void setup() {
  Serial.begin(115200);

  fsoInit();
  lcdInit();
  webInit();

  xTaskCreatePinnedToCore(
    webLcdTask,
    "WebLcdTask",
    8192,
    NULL,
    1,
    NULL,
    0
  );
}

// Core 1 dedicado exclusivamente ao link óptico (modulação e leitura ADC)
void loop() {
  fsoTick();
}