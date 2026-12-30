#include "foxhollow_gamepad.h"
#include "foxhollow_haptics.h"
#include <SDL3/SDL_gamepad.h>
#include <dolphin/pad.h>
#include <array>
#include <cassert>
#include <string>

namespace {
std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
std::array<Sint16, SDL_GAMEPAD_AXIS_COUNT> axes{};
const std::array<PADButtonMapping, PAD_BUTTON_COUNT> standard{{{0, PAD_BUTTON_A}, {1, PAD_BUTTON_B}, {2, PAD_BUTTON_X},
    {3, PAD_BUTTON_Y}, {6, PAD_BUTTON_START}, {10, PAD_TRIGGER_Z}, {PAD_NATIVE_BUTTON_INVALID, PAD_TRIGGER_L},
    {PAD_NATIVE_BUTTON_INVALID, PAD_TRIGGER_R}, {11, PAD_BUTTON_UP}, {12, PAD_BUTTON_DOWN}, {13, PAD_BUTTON_LEFT},
    {14, PAD_BUTTON_RIGHT}}};
auto mappings = standard;
PADAxisMapping lastAxis{};
bool connected = false;
auto* pad = reinterpret_cast<SDL_Gamepad*>(8);
}
extern "C" {
bool SDL_GetGamepadButton(SDL_Gamepad*, SDL_GamepadButton button) { return buttons[static_cast<size_t>(button)]; }
Sint16 SDL_GetGamepadAxis(SDL_Gamepad*, SDL_GamepadAxis axis) { return axes[static_cast<size_t>(axis)]; }
SDL_GamepadButtonLabel SDL_GetGamepadButtonLabel(SDL_Gamepad*, SDL_GamepadButton) { return SDL_GAMEPAD_BUTTON_LABEL_A; }
const char* SDL_GetGamepadName(SDL_Gamepad*) { return "Pad"; }
s32 PADGetIndexForPort(u32) { return connected ? 0 : -1; }
u32 PADCount() { return connected ? 1 : 0; }
void PADSetPortForIndex(u32, u32) {}
SDL_Gamepad* PADGetSDLGamepadForIndex(u32) { return connected ? pad : nullptr; }
PADButtonMapping* PADGetButtonMappings(u32, u32* count) { *count = PAD_BUTTON_COUNT; return mappings.data(); }
void PADRestoreDefaultMapping(u32) { mappings = standard; }
void PADSetButtonMapping(u32, PADButtonMapping mapping) {
  for (auto& item : mappings) if (item.padButton == mapping.padButton) item = mapping;
}
void PADSetAxisMapping(u32, PADAxisMapping mapping) { lastAxis = mapping; }
BOOL PADSetSensorEnabled(u32, PADSensorType, BOOL) { return TRUE; }
void fhHapticsRefresh(void) {}
}
static u32 native(PADButton button) {
  for (auto& item : mappings) if (item.padButton == button) return item.nativeButton;
  return 999;
}
int main() {
  fhPadUpdate();
  assert(!fhPadConnected() && !fhPadUsed());
  fhPadListen(FH_PAD_A);
  assert(fhPadListening() == -1);
  connected = true;
  fhPadUpdate();
  assert(fhPadConnected() && std::string(fhPadLabel(FH_PAD_Z)) == "R1" && std::string(fhPadLabel(FH_PAD_L)) == "L2");
  buttons[9] = true;
  fhPadUpdate();
  assert(fhPadUsed() && fhPadTakePressed() == 1 << FH_PAD_JUMP);
  fhPadUpdate();
  assert(fhPadTakePressed() == 0);
  fhPadListen(FH_PAD_A);
  fhPadUpdate();
  assert(fhPadListening() == FH_PAD_A);
  buttons[9] = false;
  fhPadUpdate();
  axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
  fhPadUpdate();
  assert(fhPadListening() == FH_PAD_A);
  axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 0;
  fhPadUpdate();
  buttons[1] = true;
  fhPadUpdate();
  assert(fhPadListening() == -1 && native(PAD_BUTTON_A) == 1 && native(PAD_BUTTON_B) == 0);
  buttons[1] = false;
  fhPadUpdate();
  fhPadListen(FH_PAD_JUMP);
  fhPadUpdate();
  axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 32767;
  fhPadUpdate();
  assert(fhPadStored(FH_PAD_JUMP) == (int)FH_PAD_TRIGGER + (int)SDL_GAMEPAD_AXIS_RIGHT_TRIGGER && fhPadStored(FH_PAD_R) == 9);
  assert(native(PAD_TRIGGER_R) == 9 && lastAxis.nativeButton == 9 && lastAxis.padAxis == PAD_AXIS_TRIGGER_R);
  fhPadUpdate();
  assert(fhPadTakePressed() == 0);
  fhPadStore(FH_PAD_A, (int)FH_PAD_TRIGGER + (int)SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
  fhPadStore(FH_PAD_MENU, 500);
  assert(fhPadStored(FH_PAD_A) == 1 && fhPadStored(FH_PAD_MENU) == SDL_GAMEPAD_BUTTON_BACK);
  fhPadReset();
  assert(native(PAD_BUTTON_A) == 0 && fhPadStored(FH_PAD_JUMP) == 9);
  connected = false;
  fhPadUpdate();
  assert(!fhPadConnected());
}
