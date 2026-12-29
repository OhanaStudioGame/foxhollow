#pragma once
#include "foxhollow_haptics.h"
#include "foxhollow_gyro.h"
#include "foxhollow_config.h"
extern "C" {
int stubRumble = 2, stubButtons = 1, stubTaps = 0, stubWide = -1, stubGyro = -1;
void fhHapticsConfigure(int rumble, int buttons) { stubRumble = rumble; stubButtons = buttons; }
int fhHapticsRumble(void) { return stubRumble; }
int fhHapticsButtons(void) { return stubButtons; }
void fhHapticsApply(void) {}
void fhHapticsTap(void) { ++stubTaps; }
void fhHapticsStop(void) {}
void fhGyroConfigure(int enabled, float, int) { stubGyro = enabled; }
int setWidescreen(u8 value) { stubWide = value; return 0; }
void fhAudioApplyGain(void) {}
void fhMusyxApplyGain(void) {}
}
