#pragma once

#include <helpers/radiolib/CustomLR1121.h>
#include <helpers/radiolib/CustomLR1121Wrapper.h>
#include "nomad_tx_gate.h"

class NomadLR1121 : public CustomLR1121 {
public:
  explicit NomadLR1121(Module* mod) : CustomLR1121(mod) { }

  int16_t setOutputPower(int8_t power) override {
    if (power != NOMAD_CHIP_DBM) {
      Serial.printf("Nomad: clamped chip drive %d dBm to %d dBm\n", (int)power, NOMAD_CHIP_DBM);
    }
    return CustomLR1121::setOutputPower(NOMAD_CHIP_DBM);
  }
};

class NomadLR1121Wrapper : public CustomLR1121Wrapper {
public:
  NomadLR1121Wrapper(NomadLR1121& radio, mesh::MainBoard& board) : CustomLR1121Wrapper(radio, board) { }

  void setParams(float freq, float bw, uint8_t sf, uint8_t cr) override {
    if (!nomadSignalFits(freq, bw)) {
      Serial.printf("Nomad: refused radio %.3f MHz bw %.1f kHz\n", freq, bw);
      return;
    }
    CustomLR1121Wrapper::setParams(freq, bw, sf, cr);
  }

  bool startSendRaw(const uint8_t* bytes, int len) override {
    NomadTxDecision decision = nomadEvaluateTx(bytes, len);
    if (!decision.allow) {
      Serial.printf("Nomad: refused TX (%s)\n", decision.reason);
      return false;
    }
    Serial.printf("Nomad: TX %s at %d dBm chip, DAC %u\n", decision.reason, NOMAD_CHIP_DBM, NOMAD_PA_DAC);
    return CustomLR1121Wrapper::startSendRaw(bytes, len);
  }
};
