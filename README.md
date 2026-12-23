# Link Óptico FSO com ESP32 (OOK 8-E-1)

Projeto de comunicação óptica em espaço livre (*Free Space Optics* — FSO) desenvolvido para a disciplina de Microcontroladores. O sistema transmite e recebe mensagens de texto através de um feixe de laser modulado por OOK (*On-Off Keying*) com protocolo serial **8-E-1** implementado manualmente no ESP32.

---

## Hardware utilizado

- **Microcontrolador:** ESP32 DevKit v1 (`esp32doit-devkit-v1`)
- **Transmissor:** Módulo Laser 5V/3.3V
- **Receptor:** Fototransistor TIL78 (leitura analógica via ADC de 12 bits)
- **Display:** LCD 16x2 com módulo I2C (`0x27`)

### Pinagem (Pinout)

| Componente | Pino no ESP32 | Função |
| :--- | :---: | :--- |
| Laser (TX) | `GPIO 27` | Saída digital OOK |
| Fototransistor TIL78 (RX) | `GPIO 34` | Entrada analógica (ADC) |
| LCD I2C SDA | `GPIO 21` | Barramento I2C (dados) |
| LCD I2C SCL | `GPIO 22` | Barramento I2C (clock) |

---

## Como o protocolo funciona

- **Enquadramento 8-E-1 feito manualmente:** `1 Start Bit (LOW)` + `8 Data Bits (LSB first)` + `1 Bit de Paridade Par` + `1 Stop Bit (HIGH)` (+ 2 bits de guarda).
- **Calibração em 2 pontos:** mede a luz ambiente (laser desligado) e o pico do feixe (laser ligado) para definir o limiar de decisão e a histerese.
- **Filtro de recepção:** *Schmitt Trigger* com histerese + filtro de maioria com 3 amostras para reduzir ruído.
- **Detecção de obstrução:** identifica quando o feixe é interrompido por mais tempo que um quadro completo e alerta no LCD e no Serial.

---

## Versões no repositório

### 1. Versão Simples — Arduino IDE (`Link_Optico_FSO_Simples/`)
Versão enxuta em arquivo único (`.ino`), sem interface web ou FreeRTOS, ideal para estudo, apresentação e compilação direta na **Arduino IDE**.

- Taxa padrão: **50 bps** (permite visualizar o chaveamento do laser).
- Controle pelo **Monitor Serial (`115200 bps`)**:
  - Digite qualquer mensagem e pressione `Enter` para transmitir pelo laser.
  - Digite `CAL` e pressione `Enter` para recalibrar o sensor.

### 2. Versão Completa — PlatformIO (`src/` e `include/`)
Versão completa com divisão nos dois núcleos do ESP32 (FreeRTOS), servidor web embarcado em modo Access Point (`Link_Optico_FSO`, IP `192.168.4.1`), ajuste dinâmico de baud rate, osciloscópio em tempo real, modo Smart City e teste BERT.

---

## Dependências

- Biblioteca **`LiquidCrystal_I2C`** (disponível no Gerenciador de Bibliotecas da Arduino IDE e configurada no `platformio.ini`).
- Suporte à placa **ESP32** instalado na Arduino IDE ou PlatformIO.
