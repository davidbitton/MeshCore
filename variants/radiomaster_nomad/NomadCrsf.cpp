#include "NomadCrsf.h"

#include <Arduino.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <soc/gpio_sig_map.h>

#include "target.h"

// Fastest rate EdgeTX keeps on this STM32F4. It rewrites a stored 5.25M
// down to 3.75M on model load (CRC errors above that). The model entry
// has to stay 3.75M or the bay frames do not sync.
// The bay wire is inverted once, in the GPIO matrix, the same way ExpressLRS does it.
static const uint32_t CRSF_BAUD = 3750000;
static const int CRSF_PIN = P_CRSF;
static const uint8_t CRSF_ADDR_RADIO = 0xEA;
static const uint8_t CRSF_TYPE_PASSTHROUGH = 0x80;
static const uint8_t CRSF_PT_STATUS_TEXT = 0xF1;
static const uint8_t CRSF_SEVERITY_INFO = 6;

static HardwareSerial crsfSerial(1);
static bool crsfReady = false;

static uint8_t crsfCrc(const uint8_t* data, int len) {
  uint8_t crc = 0;
  for (int i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
    }
  }
  return crc;
}

// Idle the bay wire as an input so the GX12 can drive it. Inverted CRSF idles low
// on the pin, which is why the pulldown matches ExpressLRS.
static void crsfListen() {
  gpio_set_pull_mode((gpio_num_t)CRSF_PIN, GPIO_FLOATING);
  gpio_set_direction((gpio_num_t)CRSF_PIN, GPIO_MODE_INPUT);
  gpio_matrix_in((gpio_num_t)CRSF_PIN, U1RXD_IN_IDX, true);
  gpio_pulldown_en((gpio_num_t)CRSF_PIN);
  gpio_pullup_dis((gpio_num_t)CRSF_PIN);
}

static void crsfDrive() {
  gpio_set_pull_mode((gpio_num_t)CRSF_PIN, GPIO_FLOATING);
  gpio_set_level((gpio_num_t)CRSF_PIN, 0);
  gpio_set_direction((gpio_num_t)CRSF_PIN, GPIO_MODE_OUTPUT);
  gpio_matrix_in(0x30, U1RXD_IN_IDX, false);
  gpio_matrix_out((gpio_num_t)CRSF_PIN, U1TXD_OUT_IDX, true, false);
}

static void crsfSend(uint8_t type, const uint8_t* payload, uint8_t payloadLen) {
  uint8_t frame[64];
  if (payloadLen > 50) return;
  frame[0] = CRSF_ADDR_RADIO;
  frame[1] = (uint8_t)(payloadLen + 2);
  frame[2] = type;
  for (uint8_t i = 0; i < payloadLen; i++) frame[3 + i] = payload[i];
  frame[3 + payloadLen] = crsfCrc(&frame[2], payloadLen + 1);

  crsfDrive();
  crsfSerial.write(frame, payloadLen + 4);
  crsfSerial.flush();
  crsfListen();
}

// Link statistics (0x14) and flight mode (0x21) belong to the aircraft's
// ExpressLRS module. MeshCore uses only the passthrough status-text frame,
// the same 0xF1 ArduPilot uses for a GCS line. No 0xF0 flight packets.
static void sendStatusText(const char* text) {
  uint8_t payload[48];
  payload[0] = CRSF_PT_STATUS_TEXT;
  payload[1] = CRSF_SEVERITY_INFO;
  uint8_t n = 2;
  for (uint8_t i = 0; text[i] != '\0' && n < sizeof(payload) - 1; i++) {
    payload[n++] = (uint8_t)text[i];
  }
  payload[n++] = 0;
  crsfSend(CRSF_TYPE_PASSTHROUGH, payload, n);
}

static void sendMeshLine() {
  float rssi = radio_driver.getLastRSSI();
  float snr = radio_driver.getLastSNR();
  int rssiI = (int)rssi;
  int snrI = (int)snr;
  const char* wifi = WiFi.status() == WL_CONNECTED ? "WIFI OK" : "WIFI LOST";
  char line[48];
  if (rssiI == 0) {
    snprintf(line, sizeof(line), "%s %s RSSI -- SNR --", NOMAD_CALLSIGN, wifi);
  } else {
    if (rssiI > 0) rssiI = -rssiI;
    snprintf(line, sizeof(line), "%s %s RSSI %d SNR %d", NOMAD_CALLSIGN, wifi, rssiI, snrI);
  }
  sendStatusText(line);
}

void nomadCrsfBegin() {
  crsfSerial.begin(CRSF_BAUD, SERIAL_8N1, CRSF_PIN, CRSF_PIN, false);
  crsfSerial.setTimeout(0);
  crsfListen();
  crsfReady = true;
  Serial.printf("CRSF %lu baud on GPIO %d, inverted, to the GX12 bay\n",
                (unsigned long)CRSF_BAUD, CRSF_PIN);
}

void nomadCrsfPoll() {
  if (!crsfReady) return;
  uint32_t now = millis();

  static uint32_t lastText = 0;
  if (now - lastText >= 1000) {
    lastText = now;
    sendMeshLine();
  }
}
