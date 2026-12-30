#pragma once
#include "foxhollow_haptics.h"
#include "foxhollow_gyro.h"
#include "foxhollow_gamepad.h"
#include "foxhollow_config.h"
extern "C" {
int stubRumble = 2, stubButtons = 1, stubTaps = 0, stubWide = -1, stubGyro = -1;
void fhHapticsConfigure(int rumble, int buttons) { stubRumble = rumble; stubButtons = buttons; }
int fhHapticsRumble(void) { return stubRumble; }
int fhHapticsButtons(void) { return stubButtons; }
void fhHapticsApply(void) {}
int stubPad = 0, stubPadPressed = 0, stubPadUsed = 0, stubListen = -1;
int stubBindings[FH_PAD_COUNT] = {-2, -2, -2, -2, -2, -2, -2, -2, 9, 8, -1, 4};
void fhPadUpdate(void) {}
int fhPadConnected(void) { return stubPad; }
const char* fhPadLabel(int) { return "R1"; }
int fhPadStored(int action) { return stubBindings[action]; }
void fhPadStore(int action, int code) { stubBindings[action] = code; }
void fhPadApply(void) {}
void fhPadReset(void) {}
void fhPadListen(int action) { stubListen = action; }
int fhPadListening(void) { return stubListen; }
int fhPadTakePressed(void) { const int value = stubPadPressed; stubPadPressed = 0; return value; }
int fhPadUsed(void) { return stubPadUsed; }
void fhHapticsTap(void) { ++stubTaps; }
void fhHapticsStop(void) {}
void fhGyroConfigure(int enabled, float, int) { stubGyro = enabled; }
int setWidescreen(u8 value) { stubWide = value; return 0; }
void fhAudioApplyGain(void) {}
void fhMusyxApplyGain(void) {}
}
