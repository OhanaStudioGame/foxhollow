#include "foxhollow_haptics.h"

#include "../../extern/aurora/lib/device.hpp"
#include <dolphin/pad.h>
#include <cstdint>

extern "C" float gRumbleTimer;

namespace {
constexpr uint16_t levels[FH_RUMBLE_COUNT] = {0, 16000, 32767, 65535};
int rumble = FH_RUMBLE_NORMAL;
int buttons = 1;
int applied = -1;
}

extern "C" void fhHapticsConfigure(int level, int taps) {
  rumble = level >= 0 && level < FH_RUMBLE_COUNT ? level : FH_RUMBLE_NORMAL;
  buttons = taps != 0;
}

extern "C" int fhHapticsRumble(void) { return rumble; }
extern "C" int fhHapticsButtons(void) { return buttons; }

extern "C" void fhHapticsApply(void) {
  if (applied == rumble) return;
  applied = rumble;
  PADSetRumbleIntensity(0, levels[rumble], levels[rumble]);
}

extern "C" void fhHapticsRefresh(void) { applied = -1; }

extern "C" void fhHapticsTap(void) {
  if (buttons && gRumbleTimer <= 0.f) aurora::device::rumble(26000, 26000, 14);
}

extern "C" void fhHapticsStop(void) { PADControlMotor(0, PAD_MOTOR_STOP_HARD); }
