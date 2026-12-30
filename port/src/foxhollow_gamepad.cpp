#include "foxhollow_gamepad.h"
#include "foxhollow_haptics.h"

#include <SDL3/SDL_gamepad.h>
#include <dolphin/pad.h>
#include <array>
#include <cstdlib>
#include <string>

namespace {
constexpr int firstExtra = FH_PAD_JUMP;
constexpr int triggerThreshold = 12000;
constexpr int stickThreshold = 12000;
constexpr std::array<PADButton, firstExtra> gameButtons{PAD_BUTTON_A, PAD_BUTTON_B, PAD_BUTTON_X, PAD_BUTTON_Y,
                                                        PAD_TRIGGER_Z, PAD_BUTTON_START, PAD_TRIGGER_L, PAD_TRIGGER_R};
constexpr std::array<int, FH_PAD_COUNT> initial{
    FH_PAD_DEFAULT, FH_PAD_DEFAULT, FH_PAD_DEFAULT, FH_PAD_DEFAULT, FH_PAD_DEFAULT, FH_PAD_DEFAULT,
    FH_PAD_DEFAULT, FH_PAD_DEFAULT, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
    FH_PAD_NONE, SDL_GAMEPAD_BUTTON_BACK};
std::array<int, FH_PAD_COUNT> bindings = initial;
std::array<bool, FH_PAD_COUNT> held{};
std::array<std::string, FH_PAD_COUNT> labels;
SDL_Gamepad* current = nullptr;
int listening = -1;
bool listenReady = false;
int pressed = 0;
bool used = false;

bool triggerAllowed(int action) { return action >= FH_PAD_L; }
bool validCode(int action, int code) {
  if (code == FH_PAD_NONE || (code == FH_PAD_DEFAULT && action < firstExtra)) return true;
  if (code >= 0 && code < SDL_GAMEPAD_BUTTON_COUNT) return true;
  return triggerAllowed(action) && (code == FH_PAD_TRIGGER + SDL_GAMEPAD_AXIS_LEFT_TRIGGER ||
                                    code == FH_PAD_TRIGGER + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
}
bool down(int code) {
  if (current == nullptr || code < 0) return false;
  if (code >= FH_PAD_TRIGGER)
    return SDL_GetGamepadAxis(current, static_cast<SDL_GamepadAxis>(code - FH_PAD_TRIGGER)) > triggerThreshold;
  return SDL_GetGamepadButton(current, static_cast<SDL_GamepadButton>(code));
}
int firstDown() {
  for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button)
    if (down(button)) return button;
  for (int axis : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER})
    if (down(FH_PAD_TRIGGER + axis)) return FH_PAD_TRIGGER + axis;
  return FH_PAD_NONE;
}
int resolved(int action) {
  const int code = bindings[static_cast<size_t>(action)];
  if (code != FH_PAD_DEFAULT) return code;
  if (action == FH_PAD_L || action == FH_PAD_R)
    return FH_PAD_TRIGGER + (action == FH_PAD_L ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
  u32 count = 0;
  const auto* mappings = PADGetButtonMappings(PAD_CHAN0, &count);
  for (u32 i = 0; mappings != nullptr && i < count; ++i)
    if (mappings[i].padButton == gameButtons[static_cast<size_t>(action)])
      return mappings[i].nativeButton < SDL_GAMEPAD_BUTTON_COUNT ? static_cast<int>(mappings[i].nativeButton) : FH_PAD_NONE;
  return FH_PAD_NONE;
}
void assign(int action, int code) {
  std::array<int, FH_PAD_COUNT> before{};
  for (int i = 0; i < FH_PAD_COUNT; ++i) before[static_cast<size_t>(i)] = resolved(i);
  for (int i = 0; i < FH_PAD_COUNT; ++i) {
    if (i == action || before[static_cast<size_t>(i)] != code) continue;
    const int swapped = before[static_cast<size_t>(action)];
    bindings[static_cast<size_t>(i)] = validCode(i, swapped) ? swapped : FH_PAD_NONE;
  }
  bindings[static_cast<size_t>(action)] = code;
  fhPadApply();
}
const char* faceLabel(SDL_GamepadButton button) {
  switch (SDL_GetGamepadButtonLabel(current, button)) {
  case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
  case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
  case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
  case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
  case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Croix";
  case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Rond";
  case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Carré";
  case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
  default: return nullptr;
  }
}
std::string describe(int code) {
  switch (code) {
  case FH_PAD_NONE: return "-";
  case FH_PAD_TRIGGER + SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return "L2";
  case FH_PAD_TRIGGER + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return "R2";
  case SDL_GAMEPAD_BUTTON_BACK: return "Select";
  case SDL_GAMEPAD_BUTTON_GUIDE: return "Home";
  case SDL_GAMEPAD_BUTTON_START: return "Start";
  case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
  case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
  case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "L1";
  case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R1";
  case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad ^";
  case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad v";
  case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad <";
  case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad >";
  default: break;
  }
  if (code <= SDL_GAMEPAD_BUTTON_NORTH)
    if (const char* name = faceLabel(static_cast<SDL_GamepadButton>(code))) return name;
  return "#" + std::to_string(code + 1);
}
bool moved() {
  for (int axis = SDL_GAMEPAD_AXIS_LEFTX; axis <= SDL_GAMEPAD_AXIS_RIGHTY; ++axis)
    if (std::abs(static_cast<int>(SDL_GetGamepadAxis(current, static_cast<SDL_GamepadAxis>(axis)))) > stickThreshold) return true;
  return false;
}
}

extern "C" void fhPadApply(void) {
  if (current == nullptr) return;
  PADRestoreDefaultMapping(PAD_CHAN0);
  for (int action = 0; action < firstExtra; ++action) {
    const int code = bindings[static_cast<size_t>(action)];
    const auto button = gameButtons[static_cast<size_t>(action)];
    if (code == FH_PAD_DEFAULT) continue;
    const bool native = code >= 0 && code < FH_PAD_TRIGGER;
    PADSetButtonMapping(PAD_CHAN0, PADButtonMapping{native ? static_cast<u32>(code) : PAD_NATIVE_BUTTON_INVALID, button});
    if (action == FH_PAD_L || action == FH_PAD_R) {
      const s32 axis = code >= FH_PAD_TRIGGER ? code - FH_PAD_TRIGGER : static_cast<s32>(SDL_GAMEPAD_AXIS_INVALID);
      const s32 fallback = native ? code : static_cast<s32>(SDL_GAMEPAD_BUTTON_INVALID);
      PADSetAxisMapping(PAD_CHAN0, PADAxisMapping{{axis, AXIS_SIGN_POSITIVE}, fallback,
                                                  action == FH_PAD_L ? PAD_AXIS_TRIGGER_L : PAD_AXIS_TRIGGER_R});
    }
  }
}

extern "C" void fhPadUpdate(void) {
  s32 index = PADGetIndexForPort(PAD_CHAN0);
  if (index < 0 && PADCount() > 0) {
    PADSetPortForIndex(0, PAD_CHAN0);
    index = PADGetIndexForPort(PAD_CHAN0);
  }
  auto* pad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
  if (pad != current) {
    current = pad;
    held = {};
    listening = -1;
    pressed = 0;
    if (current != nullptr) {
      u32 count = 0;
      PADGetButtonMappings(PAD_CHAN0, &count);
      fhPadApply();
      PADSetSensorEnabled(PAD_CHAN0, PAD_SENSOR_GYRO, TRUE);
    }
    fhHapticsRefresh();
  }
  used = false;
  if (current == nullptr) return;
  const int first = firstDown();
  used = first != FH_PAD_NONE || moved();
  if (listening >= 0) {
    if (first == FH_PAD_NONE) listenReady = true;
    else if (listenReady && validCode(listening, first)) {
      const int action = listening;
      listening = -1;
      assign(action, first);
      for (int i = firstExtra; i < FH_PAD_COUNT; ++i) held[static_cast<size_t>(i)] = down(bindings[static_cast<size_t>(i)]);
    }
    return;
  }
  for (int i = firstExtra; i < FH_PAD_COUNT; ++i) {
    const bool now = down(bindings[static_cast<size_t>(i)]);
    if (now && !held[static_cast<size_t>(i)]) pressed |= 1 << i;
    held[static_cast<size_t>(i)] = now;
  }
}

extern "C" int fhPadConnected(void) { return current != nullptr; }

extern "C" const char* fhPadName(void) {
  const char* name = current != nullptr ? SDL_GetGamepadName(current) : nullptr;
  return name != nullptr ? name : "";
}

extern "C" const char* fhPadLabel(int action) {
  if (action < 0 || action >= FH_PAD_COUNT) return "";
  auto& value = labels[static_cast<size_t>(action)];
  value = current != nullptr ? describe(resolved(action)) : "-";
  return value.c_str();
}

extern "C" int fhPadStored(int action) {
  return action >= 0 && action < FH_PAD_COUNT ? bindings[static_cast<size_t>(action)] : FH_PAD_NONE;
}

extern "C" void fhPadStore(int action, int code) {
  if (action >= 0 && action < FH_PAD_COUNT && validCode(action, code)) bindings[static_cast<size_t>(action)] = code;
}

extern "C" void fhPadReset(void) {
  bindings = initial;
  listening = -1;
  fhPadApply();
}

extern "C" void fhPadListen(int action) {
  listening = current != nullptr && action >= 0 && action < FH_PAD_COUNT ? action : -1;
  listenReady = false;
}

extern "C" int fhPadListening(void) { return listening; }

extern "C" int fhPadTakePressed(void) {
  const int value = pressed;
  pressed = 0;
  return value;
}

extern "C" int fhPadUsed(void) { return used; }
