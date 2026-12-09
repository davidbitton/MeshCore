#pragma once

#include <stddef.h>
#include <stdint.h>

// ExpressLRS power step 0 for the Nomad: dacWrite(26, 120) and LR1121 LP PA at -17 dBm.
// The external PA makes the watts. The chip must not be asked for more than this drive.
#ifndef NOMAD_CALLSIGN
#define NOMAD_CALLSIGN "KD2PBU"
#endif
#define NOMAD_CHIP_DBM (-17)
#define NOMAD_PA_DAC 120
#define NOMAD_FREQ_MHZ 916.0f
#define NOMAD_BW_KHZ 62.5f
#define NOMAD_SF 7
#define NOMAD_CR 5

// Module match is 903-927 MHz. The occupied signal has to stay inside that window.
#define NOMAD_BAND_LOW_MHZ 903.0f
#define NOMAD_BAND_HIGH_MHZ 927.0f

#define NOMAD_PAYLOAD_TXT_MSG 0x02
#define NOMAD_PAYLOAD_ADVERT 0x04
#define NOMAD_PAYLOAD_GRP_TXT 0x05

#define NOMAD_ADV_LATLON 0x10
#define NOMAD_ADV_FEAT1 0x20
#define NOMAD_ADV_FEAT2 0x40
#define NOMAD_ADV_NAME 0x80
#define NOMAD_ADVERT_PREFIX 100  // 32-byte pubkey, 4-byte timestamp, 64-byte signature

struct NomadTxDecision {
  bool allow;
  const char* reason;
};

inline bool nomadCallsignMatch(const char* name, size_t name_len) {
  const char* call = NOMAD_CALLSIGN;
  size_t n = 0;
  while (call[n] != '\0') n++;
  if (name_len != n) return false;
  for (size_t i = 0; i < n; i++) {
    if (name[i] != call[i]) return false;
  }
  return true;
}

// Center and bandwidth are in MHz and kHz. True when the whole signal sits in 903-927 MHz.
inline bool nomadSignalFits(float freq_mhz, float bw_khz) {
  if (!(bw_khz > 0.0f)) return false;
  float half_mhz = (bw_khz / 1000.0f) / 2.0f;
  float low = freq_mhz - half_mhz;
  float high = freq_mhz + half_mhz;
  return low >= NOMAD_BAND_LOW_MHZ && high <= NOMAD_BAND_HIGH_MHZ;
}

inline int8_t nomadClampChipDbm(int8_t requested) {
  (void)requested;
  return NOMAD_CHIP_DBM;
}

// Raw MeshCore frame. Allows only an advert whose name is exactly KD2PBU.
inline NomadTxDecision nomadEvaluateTx(const uint8_t* raw, int len) {
  NomadTxDecision refused;
  refused.allow = false;
  refused.reason = "short packet";
  if (raw == NULL || len < 2) return refused;

  uint8_t header = raw[0];
  uint8_t route = header & 0x03;
  uint8_t payload_type = (header >> 2) & 0x0F;
  bool transport = (route == 0x00 || route == 0x03);

  int i = 1;
  if (transport) {
    if (len < i + 4) return refused;
    i += 4;
  }
  if (len < i + 1) return refused;
  uint8_t path_meta = raw[i++];
  uint8_t hash_code = path_meta >> 6;
  uint8_t hops = path_meta & 63;
  if (hash_code > 2) {
    refused.reason = "bad path";
    return refused;
  }
  int path_bytes = (int)hops * (int)(hash_code + 1);
  if (len < i + path_bytes) return refused;
  i += path_bytes;

  if (payload_type != NOMAD_PAYLOAD_ADVERT) {
    if (payload_type == NOMAD_PAYLOAD_TXT_MSG) refused.reason = "direct message";
    else if (payload_type == NOMAD_PAYLOAD_GRP_TXT) refused.reason = "group text";
    else refused.reason = "payload type";
    return refused;
  }

  if (len < i + NOMAD_ADVERT_PREFIX + 1) {
    refused.reason = "advert has no name";
    return refused;
  }
  const uint8_t* app = raw + i + NOMAD_ADVERT_PREFIX;
  int app_len = len - (i + NOMAD_ADVERT_PREFIX);
  uint8_t flags = app[0];
  if ((flags & NOMAD_ADV_NAME) == 0) {
    refused.reason = "advert has no name";
    return refused;
  }
  int name_at = 1;
  if (flags & NOMAD_ADV_LATLON) name_at += 8;
  if (flags & NOMAD_ADV_FEAT1) name_at += 2;
  if (flags & NOMAD_ADV_FEAT2) name_at += 2;
  if (name_at >= app_len) {
    refused.reason = "advert has no name";
    return refused;
  }
  if (!nomadCallsignMatch((const char*)(app + name_at), (size_t)(app_len - name_at))) {
    refused.reason = "advert name";
    return refused;
  }

  NomadTxDecision ok;
  ok.allow = true;
  ok.reason = "KD2PBU advert";
  return ok;
}
