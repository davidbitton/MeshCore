#include <Arduino.h>
#include "target.h"

NomadBoard board;

static SPIClass spi(VSPI);
static NomadLR1121 radio(new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, spi));
NomadLR1121Wrapper radio_driver(radio, board);

ESP32RTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);
SensorManager sensors;

// ExpressLRS default LR1121 switch, bit0 = DIO5. The table has to start at DIO5
// because RadioLib packs mode bits by position in this array.
static const uint32_t rfswitch_dios[Module::RFSWITCH_MAX_PINS] = {
  RADIOLIB_LR11X0_DIO5,
  RADIOLIB_LR11X0_DIO6,
  RADIOLIB_LR11X0_DIO7,
  RADIOLIB_LR11X0_DIO8,
  RADIOLIB_NC
};

static const Module::RfSwitchMode_t rfswitch_table[] = {
  // mode                  DIO5  DIO6  DIO7  DIO8
  { LR11x0::MODE_STBY,   { LOW,  LOW,  LOW,  LOW  } },
  { LR11x0::MODE_RX,     { LOW,  LOW,  HIGH, LOW  } },
  { LR11x0::MODE_TX,     { LOW,  LOW,  LOW,  HIGH } },
  { LR11x0::MODE_TX_HP,  { LOW,  LOW,  LOW,  HIGH } },
  { LR11x0::MODE_TX_HF,  { LOW,  HIGH, LOW,  LOW  } },
  { LR11x0::MODE_GNSS,   { LOW,  LOW,  LOW,  LOW  } },
  { LR11x0::MODE_WIFI,   { HIGH, LOW,  LOW,  LOW  } },
  END_OF_MODE_TABLE,
};

bool radio_init() {
  fallback_clock.begin();
  // GPIO 21 is the second radio's reset. Leave it high or radio 1 stops answering.
  // Do not start Wire. Its default pins are 21 and 22.

  pinMode(P_LORA2_NSS, OUTPUT);
  digitalWrite(P_LORA2_NSS, HIGH);
  pinMode(P_LORA2_RST, OUTPUT);
  digitalWrite(P_LORA2_RST, HIGH);
  pinMode(P_LORA_MISO, INPUT);

  spi.begin(P_LORA_SCLK, P_LORA_MISO, P_LORA_MOSI, P_LORA_NSS);
  // 0 V TCXO: ExpressLRS never sends SET_TCXO on this module.
  int status = radio.begin(LORA_FREQ, LORA_BW, LORA_SF, LORA_CR, RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE,
                           NOMAD_CHIP_DBM, 16, 0);
  if (status != RADIOLIB_ERR_NONE) {
    Serial.print("ERROR: radio init failed: ");
    Serial.println(status);
    return false;
  }

  radio.setCRC(2);
  radio.explicitHeader();
  radio.setRfSwitchTable(rfswitch_dios, rfswitch_table);
  radio.setOutputPower(NOMAD_CHIP_DBM);

  LR11x0VersionInfo_t ver;
  if (radio.getVersionInfo(&ver) == RADIOLIB_ERR_NONE) {
    Serial.printf("LR1121 use-case 0x%02X (expect 0x03), fw %u.%u\n",
                  ver.device, ver.fwMajor, ver.fwMinor);
  }
  Serial.printf("Nomad: %s %.3f MHz bw %.1f SF%d CR%d, chip %d dBm, DAC %u\n",
                NOMAD_CALLSIGN, (double)LORA_FREQ, (double)LORA_BW, LORA_SF, LORA_CR,
                NOMAD_CHIP_DBM, NOMAD_PA_DAC);
  nomadCrsfBegin();
  return true;
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);
}
