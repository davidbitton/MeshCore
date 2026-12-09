#pragma once

#include <helpers/ESP32Board.h>
#include "nomad_tx_gate.h"
#include "NomadCrsf.h"

// Radio 2 shares SPI with radio 1. It stays in reset so its MISO pin is released.
// The ESP32-C3 backpack enable is active-high in ExpressLRS; holding it low keeps that MCU off.
class NomadBoard : public ESP32Board {
public:
  void begin() {
    pinMode(P_LORA2_NSS, OUTPUT);
    digitalWrite(P_LORA2_NSS, HIGH);
    // Both reset lines are active-low and must be left high. Holding GPIO 21
    // low also stops radio 1 from answering on the shared SPI bus.
    pinMode(P_LORA2_RST, OUTPUT);
    digitalWrite(P_LORA2_RST, LOW);
    delay(2);
    digitalWrite(P_LORA2_RST, HIGH);

    pinMode(NOMAD_FAN_PIN, OUTPUT);
    digitalWrite(NOMAD_FAN_PIN, LOW);

    pinMode(NOMAD_BACKPACK_BOOT_PIN, OUTPUT);
    digitalWrite(NOMAD_BACKPACK_BOOT_PIN, LOW);
    pinMode(NOMAD_BACKPACK_EN_PIN, OUTPUT);
    digitalWrite(NOMAD_BACKPACK_EN_PIN, LOW);

    dacWrite(NOMAD_PA_DAC_PIN, NOMAD_PA_DAC);
    ESP32Board::begin();
  }

  void loop() override { nomadCrsfPoll(); }

  void onBeforeTransmit() override {
    dacWrite(NOMAD_PA_DAC_PIN, NOMAD_PA_DAC);
  }

  void onAfterTransmit() override {
    dacWrite(NOMAD_PA_DAC_PIN, NOMAD_PA_DAC);
  }
};
