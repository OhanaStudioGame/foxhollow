#include <SDL3/SDL.h>
#include "foxhollow_touch.h"
#include "foxhollow_camera.h"
#include "foxhollow_cheats.h"
#include "foxhollow_photo.h"
#include "comfort_stubs.h"
#include <dolphin/pad.h>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <vector>

extern "C" void fhTouchUpdate(void);
namespace {
std::vector<SDL_Finger> fingers;
bool focused = true;
bool active = false;
PADStatus result{};
}
extern "C" {
SDL_Window* SDL_GetKeyboardFocus(void) { return focused ? reinterpret_cast<SDL_Window*>(1) : nullptr; }
bool SDL_GetWindowSize(SDL_Window*, int* w, int* h) { *w = 1000; *h = 1000; return true; }
SDL_TouchID* SDL_GetTouchDevices(int* count) {
  *count = 1;
  auto* ids = static_cast<SDL_TouchID*>(std::malloc(sizeof(SDL_TouchID) * 2));
  ids[0] = 1; ids[1] = 0;
  return ids;
}
SDL_Finger** SDL_GetTouchFingers(SDL_TouchID, int* count) {
  *count = static_cast<int>(fingers.size());
  auto** out = static_cast<SDL_Finger**>(std::malloc(sizeof(SDL_Finger*) * (fingers.size() + 1)));
  for (size_t i = 0; i < fingers.size(); ++i) out[i] = &fingers[i];
  out[fingers.size()] = nullptr;
  return out;
}
void SDL_free(void* p) { std::free(p); }
void PADSetVirtualStatus(u32 port, const PADStatus* status) { assert(port == 0); result = *status; active = true; }
void PADClearVirtualStatus(u32 port) { assert(port == 0); result = {}; active = false; }
}
int main() {
  setenv("FOXHOLLOW_FREE_CAMERA", "1", 1);
  fhTouchUpdate(); assert(!active);
  fingers = {{1, .89f, .67f, 1}, {2, .80f, .81f, 1}};
  fhTouchUpdate(); assert(active && result.button == (PAD_BUTTON_A | PAD_BUTTON_B));
  fingers.erase(fingers.begin());
  fhTouchUpdate(); assert(result.button == PAD_BUTTON_B);
  fingers.clear(); fhTouchUpdate(); assert(!active);
  fingers = {{3, .16f, .72f, 1}};
  fhTouchUpdate(); assert(result.stickX == 0 && result.stickY == 0);
  fingers[0].x = .40f; fhTouchUpdate(); assert(result.stickX == 100 && result.stickY == 0);
  fingers[0].y = .48f; fhTouchUpdate(); assert(result.stickX == 71 && result.stickY == 71);
  fingers.push_back({8, .16f, .72f, 1});
  fhTouchUpdate(); assert(result.stickX == 71 && result.stickY == 71);
  focused = false; fhTouchUpdate(); assert(!active);
  focused = true; fhTouchUpdate(); assert(!active);
  fingers.clear(); fhTouchUpdate(); assert(!active);
  fingers = {{4, .10f, .18f, 1}, {5, .90f, .18f, 1}};
  fhTouchUpdate(); assert(result.triggerLeft == 255 && result.triggerRight == 255);
  assert(result.button == (PAD_TRIGGER_L | PAD_TRIGGER_R));
  fingers.clear(); fhTouchUpdate(); assert(!active);
  fingers = {{6, .50f, .95f, 1}};
  fhTouchUpdate(); assert(result.button == 0);
  fingers[0].x = .89f; fingers[0].y = .67f;
  fhTouchUpdate(); assert(result.button == 0);
  fingers.clear(); fhTouchUpdate(); assert(!active);
  fingers = {{7, .89f, .67f, 1}}; fhTouchUpdate(); assert(result.button == PAD_BUTTON_A);
  SDL_Event back{};
  back.type = SDL_EVENT_KEY_DOWN;
  back.key.key = SDLK_AC_BACK;
  fhTouchHandleEvent(&back);
  assert(fhTouchMenuOpen());
  fhTouchUpdate(); assert(!active);
  fhTouchHandleEvent(&back);
  assert(!fhTouchMenuOpen());
  fhTouchUpdate(); assert(!active);
  fingers.clear(); fhTouchUpdate();
  fingers = {{7, .89f, .67f, 1}}; fhTouchUpdate(); assert(result.button == PAD_BUTTON_A);
  fingers[0].x = .1f; fhTouchUpdate(); assert(result.button == 0);
  fingers.clear(); fhTouchUpdate(); assert(!active);
  const float offset[3] = {0, 40, 100};
  float moved[3];
  assert(!fhFreeCameraUpdate(offset, 150, 1, 0, moved));
  fingers = {{9, .60f, .35f, 1}}; fhTouchUpdate();
  assert(result.button == 0 && !fhFreeCameraUpdate(offset, 150, 1, 0, moved));
  fingers[0].x = .65f; fhTouchUpdate();
  assert(result.button == 0 && result.substickX == 0 && fhFreeCameraUpdate(offset, 150, 1, 0, moved));
  assert(moved[0] < 0);
  fingers.push_back({10, .70f, .73f, 1}); fhTouchUpdate();
  assert(!fhFreeCameraFilterStick(80, 0, 0, 0));
  fingers.clear(); fhTouchUpdate();
  assert(fhFreeCameraFilterStick(80, 0, 0, 0));
  fingers = {{11, .92f, .88f, 1}}; fhTouchUpdate();
  assert(fhCheatsTakeRequest() == 0);
  fingers.clear(); fhTouchUpdate();
  stubTaps = 0;
  fhFunSet(FH_FUN_JUMP | FH_FUN_SPEED);
  fingers = {{12, .16f, .64f, 1}, {13, .92f, .88f, 1}}; fhTouchUpdate();
  assert(result.stickY > 50 && result.button == 0 && fhCheatsTakeRequest() == FH_CHEAT_LEAP);
  fhTouchUpdate(); assert(fhCheatsTakeRequest() == 0);
  fingers.clear(); fhTouchUpdate();
  fingers = {{14, .63f, .12f, 1}}; fhTouchUpdate(); fhTouchUpdate();
  assert(fhFunSpeed() == 2.f && fhCheatsTakeRequest() == 0 && stubTaps == 2);
  fingers.clear(); fhTouchUpdate();
  stubPad = 1;
  stubPadUsed = 1;
  stubPadPressed = 1 << FH_PAD_JUMP;
  fhTouchUpdate(); assert(fhCheatsTakeRequest() == FH_CHEAT_LEAP);
  stubPadUsed = 0;
  fingers = {{15, .89f, .67f, 1}}; fhTouchUpdate(); assert(!active);
  fhTouchUpdate(); assert(!active);
  fingers.clear(); fhTouchUpdate();
  fingers = {{16, .89f, .67f, 1}}; fhTouchUpdate(); assert(result.button == PAD_BUTTON_A);
  fingers.clear(); fhTouchUpdate();
  stubPadPressed = 1 << FH_PAD_MENU;
  fhTouchUpdate(); assert(fhTouchMenuOpen());
  stubPadPressed = 1 << FH_PAD_MENU;
  fhTouchUpdate(); assert(!fhTouchMenuOpen());
  fingers.clear(); fhTouchUpdate();
  fhFunSet(FH_FUN_FLY);
  fingers = {{17, .37f, .12f, 1}}; fhTouchUpdate(); assert(fhCheatsTakeRequest() == FH_CHEAT_FLY);
  fingers.clear(); fhTouchUpdate();
  const FhPhotoView view{{0, 0, 0}, 0, 0, 60};
  const float focus[3] = {0, 0, 0};
  fhPhotoBegin(&view, focus);
  fingers = {{18, .16f, .64f, 1}, {19, .91f, .56f, 1}}; fhTouchUpdate();
  assert(result.stickY > 50 && result.triggerRight == 255);
  fingers.clear(); fhTouchUpdate(); assert(!active);
  fingers = {{20, .70f, .10f, 1}}; fhTouchUpdate(); assert(fhPhotoHidden());
  fingers.clear(); fhTouchUpdate(); assert(fhPhotoHidden());
  fingers = {{21, .5f, .5f, 1}}; fhTouchUpdate();
  fingers[0].x = .6f; fhTouchUpdate();
  fingers.clear(); fhTouchUpdate(); assert(fhPhotoHidden());
  fingers = {{22, .89f, .10f, 1}}; fhTouchUpdate(); assert(fhPhotoActive());
  fingers.clear(); fhTouchUpdate(); assert(!fhPhotoHidden());
  fingers = {{23, .89f, .10f, 1}}; fhTouchUpdate(); assert(!fhPhotoActive());
  fingers.clear(); fhTouchUpdate();
  fingers = {{24, .89f, .67f, 1}}; fhTouchUpdate(); assert(result.button == PAD_BUTTON_A);
}
