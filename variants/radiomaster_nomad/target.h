#pragma once

#define RADIOLIB_STATIC_ONLY 1
#include <RadioLib.h>
#include "NomadRadio.h"
#include <helpers/AutoDiscoverRTCClock.h>
#include <helpers/SensorManager.h>
#include "NomadBoard.h"

extern NomadBoard board;
extern NomadLR1121Wrapper radio_driver;
extern AutoDiscoverRTCClock rtc_clock;
extern SensorManager sensors;

bool radio_init();
mesh::LocalIdentity radio_new_identity();
