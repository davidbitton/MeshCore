#include <gtest/gtest.h>
#include <string.h>
#include <vector>
#include "../../variants/radiomaster_nomad/nomad_tx_gate.h"

static std::vector<uint8_t> frame(uint8_t payload_type, const std::vector<uint8_t>& payload) {
  std::vector<uint8_t> raw;
  raw.push_back((uint8_t)((payload_type << 2) | 0x01));  // flood, version 1
  raw.push_back(0x00);  // zero hops
  raw.insert(raw.end(), payload.begin(), payload.end());
  return raw;
}

static std::vector<uint8_t> advert(uint8_t flags, const char* name, bool with_latlon) {
  std::vector<uint8_t> payload(NOMAD_ADVERT_PREFIX, 0x11);
  uint8_t f = flags | NOMAD_ADV_NAME;
  if (with_latlon) f = (uint8_t)(f | NOMAD_ADV_LATLON);
  payload.push_back(f);
  if (with_latlon) {
    for (int i = 0; i < 8; i++) payload.push_back(0);
  }
  if (name != NULL) {
    payload.insert(payload.end(), name, name + strlen(name));
  }
  return payload;
}

TEST(NomadTxGate, AllowsExactCallsignAdvert) {
  auto raw = frame(NOMAD_PAYLOAD_ADVERT, advert(0x01, "KD2PBU", false));
  NomadTxDecision d = nomadEvaluateTx(raw.data(), (int)raw.size());
  EXPECT_TRUE(d.allow);
  EXPECT_STREQ(d.reason, "KD2PBU advert");
}

TEST(NomadTxGate, AllowsCallsignAfterLocationFields) {
  auto raw = frame(NOMAD_PAYLOAD_ADVERT, advert(0x01, "KD2PBU", true));
  EXPECT_TRUE(nomadEvaluateTx(raw.data(), (int)raw.size()).allow);
}

TEST(NomadTxGate, RefusesOtherAdvertName) {
  auto raw = frame(NOMAD_PAYLOAD_ADVERT, advert(0x01, "KD2PBU-1", false));
  NomadTxDecision d = nomadEvaluateTx(raw.data(), (int)raw.size());
  EXPECT_FALSE(d.allow);
  EXPECT_STREQ(d.reason, "advert name");
}

TEST(NomadTxGate, RefusesAdvertWithoutName) {
  std::vector<uint8_t> payload(NOMAD_ADVERT_PREFIX + 1, 0);
  payload[NOMAD_ADVERT_PREFIX] = 0x01;
  auto raw = frame(NOMAD_PAYLOAD_ADVERT, payload);
  NomadTxDecision d = nomadEvaluateTx(raw.data(), (int)raw.size());
  EXPECT_FALSE(d.allow);
  EXPECT_STREQ(d.reason, "advert has no name");
}

TEST(NomadTxGate, RefusesDirectMessage) {
  auto raw = frame(NOMAD_PAYLOAD_TXT_MSG, std::vector<uint8_t>{1, 2, 3, 4});
  NomadTxDecision d = nomadEvaluateTx(raw.data(), (int)raw.size());
  EXPECT_FALSE(d.allow);
  EXPECT_STREQ(d.reason, "direct message");
}

TEST(NomadTxGate, RefusesGroupText) {
  auto raw = frame(NOMAD_PAYLOAD_GRP_TXT, std::vector<uint8_t>{9, 9});
  NomadTxDecision d = nomadEvaluateTx(raw.data(), (int)raw.size());
  EXPECT_FALSE(d.allow);
  EXPECT_STREQ(d.reason, "group text");
}

TEST(NomadTxGate, ClampsEveryRequestedDriveToStep0) {
  EXPECT_EQ(nomadClampChipDbm(22), NOMAD_CHIP_DBM);
  EXPECT_EQ(nomadClampChipDbm(5), NOMAD_CHIP_DBM);
  EXPECT_EQ(nomadClampChipDbm(-9), NOMAD_CHIP_DBM);
  EXPECT_EQ(nomadClampChipDbm(NOMAD_CHIP_DBM), NOMAD_CHIP_DBM);
  EXPECT_EQ(NOMAD_CHIP_DBM, -17);
  EXPECT_EQ(NOMAD_PA_DAC, 120);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(NomadTxGate, KeepsTheSignalInsideTheModuleMatch) {
  EXPECT_TRUE(nomadSignalFits(916.0f, 62.5f));
  EXPECT_FALSE(nomadSignalFits(902.0f, 62.5f));
  EXPECT_FALSE(nomadSignalFits(2400.0f, 62.5f));
  EXPECT_FALSE(nomadSignalFits(903.0f, 500.0f));
  EXPECT_FALSE(nomadSignalFits(NOMAD_FREQ_MHZ, 0.0f));
}
