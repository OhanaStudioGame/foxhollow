#include "foxhollow_touch_model.hpp"
#include "foxhollow_touch.h"
#include "foxhollow_camera.h"
#include "foxhollow_cheats.h"
#include "foxhollow_zones.h"
#include "foxhollow_gyro.h"
#include "foxhollow_gamepad.h"
#include "foxhollow_progress.h"
#include "foxhollow_haptics.h"
#include "foxhollow_photo.h"
#include "foxhollow_quicksave.h"
#include "foxhollow_settings.h"
#include "foxhollow_cutscene.h"
#include "foxhollow_quit.h"
#include <aurora/imgui.h>
#include <aurora/event.h>
#include <dolphin/pad.h>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <cstdio>
#include <cfloat>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>

namespace {
auto controls = fh::touch::defaults;
auto menuControl = fh::touch::defaultMenu;
auto previousMenu = menuControl;
auto quick = fh::touch::defaultQuick;
auto previousQuick = quick;
constexpr int menuIndex = static_cast<int>(fh::touch::defaults.size());
constexpr int quickIndex = menuIndex + 1;
constexpr int controlCount = quickIndex + static_cast<int>(fh::touch::defaultQuick.size());
constexpr std::array<int, 3> quickFlags{FH_FUN_JUMP, FH_FUN_SPEED, FH_FUN_FLY};
bool quickShown(size_t index) { return (fhFunGet() & quickFlags[index]) != 0; }
bool editableShown(int index) { return index < quickIndex || quickShown(static_cast<size_t>(index - quickIndex)); }
fh::touch::Control& editableControl(int index) {
  if (index >= quickIndex) return quick[static_cast<size_t>(index - quickIndex)];
  return index == menuIndex ? menuControl : controls[index];
}
const fh::touch::Control& defaultControl(int index) {
  if (index >= quickIndex) return fh::touch::defaultQuick[static_cast<size_t>(index - quickIndex)];
  return index == menuIndex ? fh::touch::defaultMenu : fh::touch::defaults[index];
}
bool editing = false;
bool menuOpen = false;
enum class Page { Main, Cheats, Fun, Zones, Controls, Picture, Motion, Pad, Progress, Saves };
Page page = Page::Main;
int confirmZone = -1;
bool confirmLoad = false;
int confirmPlace = -1;
int confirmSeek = -1;
int previousRadar = 0;
bool padHides = true, previousPadHides = true;
bool padActive = false;
std::array<int, FH_PAD_COUNT> previousPad{};
bool touchHidden() { return padHides && padActive && fhPadConnected(); }
void openMenu();
void cancel();
void setFun(int flags) {
  fhFunSet(flags);
  fhZonesOpenAll(fhFunGet() & FH_FUN_ZONES);
}
bool gyro = true, gyroInvert = false;
float gyroSpeed = 1.f;
void applyGyro() { fhGyroConfigure(gyro, gyroSpeed, gyroInvert); }
int confirmAction = 0;
bool quitPrompt = false;
int selected = 0;
std::array<float, 4> hudBounds{};
bool enabled = true;
bool releaseGuard = false;
bool saveFailed = false;
float opacity = .45f, deadzone = .15f, sensitivity = 1.f;
std::array<bool, fh::touch::defaults.size()> pressed{};
bool french = false;
const char* text(const char* english, const char* translated) { return french ? translated : english; }
std::string path;
constexpr int cameraContact = -3;
constexpr int quickContact = -10;
std::array<bool, 3> quickPressed{};
struct Contact { SDL_TouchID device; SDL_FingerID finger; int control; float x, y; };
std::array<Contact, 16> contacts;
int contactCount = 0;
std::array<ImVec2, 2> thumbTargets{};
std::array<fh::touch::Thumb, 2> thumbs{};
auto previousControls = controls;
float previousOpacity = opacity, previousDeadzone = deadzone, previousSensitivity = sensitivity;
int previousRumble = 0, previousTaps = 0;
bool previousGyro = true, previousGyroInvert = false;
float previousGyroSpeed = 1.f;
std::array<int, FH_SET_COUNT> previousSettings{};
int previousCheats = 0, previousFun = 0, previousClock = 0, previousSize = 0;
void snapshot() {
  previousControls = controls;
  previousMenu = menuControl;
  previousOpacity = opacity;
  previousDeadzone = deadzone;
  previousSensitivity = sensitivity;
  previousCheats = fhCheatsGet();
  previousFun = fhFunGet();
  previousClock = fhFunGetClock();
  previousSize = fhFunGetSize();
  previousQuick = quick;
  previousRumble = fhHapticsRumble();
  previousTaps = fhHapticsButtons();
  previousGyro = gyro;
  previousPadHides = padHides;
  previousRadar = fhRadarEnabled();
  for (int i = 0; i < FH_PAD_COUNT; ++i) previousPad[static_cast<size_t>(i)] = fhPadStored(i);
  previousGyroInvert = gyroInvert;
  previousGyroSpeed = gyroSpeed;
  for (int i = 0; i < FH_SET_COUNT; ++i) previousSettings[static_cast<size_t>(i)] = fhSettingsGet(i);
}

bool save() {
  nlohmann::json data;
  data["menu"] = {menuControl.x, menuControl.y, menuControl.radius};
  data["opacity"] = opacity;
  data["deadzone"] = deadzone;
  data["sensitivity"] = sensitivity;
  data["cheats"] = fhCheatsGet();
  data["fun"] = fhFunGet();
  data["clock"] = fhFunGetClock();
  data["size"] = fhFunGetSize();
  data["rumble"] = fhHapticsRumble();
  data["taps"] = fhHapticsButtons();
  data["radar"] = fhRadarEnabled();
  data["padHides"] = padHides ? 1 : 0;
  data["pad"] = nlohmann::json::array();
  for (int i = 0; i < FH_PAD_COUNT; ++i) data["pad"].push_back(fhPadStored(i));
  data["gyro"] = gyro ? 1 : 0;
  data["gyroInvert"] = gyroInvert ? 1 : 0;
  data["gyroSpeed"] = gyroSpeed;
  data["quick"] = nlohmann::json::array();
  for (auto& c : quick) data["quick"].push_back({c.x, c.y, c.radius});
  data["controls"] = nlohmann::json::array();
  for (auto& c : controls) data["controls"].push_back({c.x, c.y, c.radius});
  std::ofstream file(path + ".tmp");
  file << data.dump();
  file.close();
  return file && std::rename((path + ".tmp").c_str(), path.c_str()) == 0;
}
}

extern "C" void fhTouchInit(const char* userPath) {
  const char* touch = std::getenv("FOXHOLLOW_TOUCH");
  enabled = !touch || std::string(touch) != "0";
  const char* editor = std::getenv("FOXHOLLOW_TOUCH_EDITOR");
  editing = editor && std::string(editor) == "1";
  const char* language = std::getenv("FOXHOLLOW_UI_LANGUAGE");
  french = language && std::string(language) == "fr";
  fhSettingsInit(userPath);
  fhQuickInit(userPath);
  applyGyro();
  snapshot();
  fhZonesInit(userPath);
  if (!userPath) return;
  path = std::string(userPath) + "/touch.json";
  try {
    std::ifstream file(path);
    if (!file) return;
    auto data = nlohmann::json::parse(file);
    auto loaded = controls;
    auto& items = data.at("controls");
    if (items.size() != controls.size()) return;
    for (size_t i = 0; i < loaded.size(); ++i) {
      float x = items.at(i).at(0).get<float>();
      float y = items.at(i).at(1).get<float>();
      float r = items.at(i).at(2).get<float>();
      if (!fh::touch::valid(x, y, r)) return;
      loaded[i].x = x; loaded[i].y = y; loaded[i].radius = r;
    }
    float a = data.at("opacity").get<float>();
    float d = data.at("deadzone").get<float>();
    float s = data.value("sensitivity", 1.f);
    if (!std::isfinite(a) || !std::isfinite(d) || !std::isfinite(s)) return;
    auto loadedMenu = fh::touch::defaultMenu;
    if (data.contains("menu")) {
      auto& menu = data.at("menu");
      if (menu.size() != 3) return;
      loadedMenu.x = menu.at(0).get<float>();
      loadedMenu.y = menu.at(1).get<float>();
      loadedMenu.radius = menu.at(2).get<float>();
      if (!fh::touch::valid(loadedMenu.x, loadedMenu.y, loadedMenu.radius)) return;
    }
    auto loadedQuick = fh::touch::defaultQuick;
    if (data.contains("quick")) {
      auto& saved = data.at("quick");
      if (saved.size() > loadedQuick.size()) return;
      for (size_t i = 0; i < saved.size(); ++i) {
        loadedQuick[i].x = saved.at(i).at(0).get<float>();
        loadedQuick[i].y = saved.at(i).at(1).get<float>();
        loadedQuick[i].radius = saved.at(i).at(2).get<float>();
        if (!fh::touch::valid(loadedQuick[i].x, loadedQuick[i].y, loadedQuick[i].radius)) return;
      }
    }
    const int loadedFun = data.value("fun", 0);
    const int loadedClock = data.value("clock", 0);
    const int loadedSize = data.value("size", 0);
    const int loadedRumble = data.value("rumble", static_cast<int>(FH_RUMBLE_NORMAL));
    const int loadedTaps = data.value("taps", 1);
    const bool loadedGyro = data.value("gyro", 1) != 0;
    const bool loadedGyroInvert = data.value("gyroInvert", 0) != 0;
    const float loadedGyroSpeed = data.value("gyroSpeed", 1.f);
    if (!std::isfinite(loadedGyroSpeed)) return;
    fhRadarEnable(data.value("radar", 0));
    padHides = data.value("padHides", 1) != 0;
    if (data.contains("pad") && data.at("pad").size() == FH_PAD_COUNT)
      for (int i = 0; i < FH_PAD_COUNT; ++i) fhPadStore(i, data.at("pad").at(static_cast<size_t>(i)).get<int>());
    fhHapticsConfigure(loadedRumble, loadedTaps);
    gyro = loadedGyro;
    gyroInvert = loadedGyroInvert;
    gyroSpeed = std::clamp(loadedGyroSpeed, .5f, 3.f);
    applyGyro();
    quick = loadedQuick;
    menuControl = loadedMenu;
    controls = loaded;
    opacity = std::clamp(a, .1f, 1.f);
    deadzone = std::clamp(d, 0.f, .5f);
    sensitivity = std::clamp(s, .5f, 2.f);
    fhCheatsSet(data.value("cheats", 0));
    setFun(loadedFun);
    fhFunSetClock(loadedClock);
    fhFunSetSize(loadedSize);
    snapshot();
  } catch (const nlohmann::json::exception&) {}
}

namespace {
struct PhotoButton { const char* english; const char* french; float x, y, width, height; uint16_t button; };
constexpr std::array<PhotoButton, 6> photoButtons{{
    {"UP", "HAUT", .91f, .56f, .11f, .065f, PAD_TRIGGER_R}, {"DOWN", "BAS", .91f, .76f, .11f, .065f, PAD_TRIGGER_L},
    {"+", "+", .79f, .56f, .075f, .065f, PAD_BUTTON_UP}, {"-", "-", .79f, .76f, .075f, .065f, PAD_BUTTON_DOWN},
    {"HIDE", "CACHER", .70f, .10f, .14f, .06f, 0}, {"EXIT", "QUITTER", .89f, .10f, .14f, .06f, 0},
}};
constexpr int photoContact = -20;
std::array<bool, photoButtons.size()> photoPressed{};
struct PhotoTap { bool active; SDL_TouchID device; SDL_FingerID finger; float x, y; } photoTap{};
void release();
void updatePhoto(int w, int h) {
  PADStatus status{};
  const float unit = static_cast<float>(std::min(w, h));
  const auto old = contacts;
  const int oldCount = contactCount;
  bool tapHeld = false;
  bool leave = false;
  contactCount = 0;
  photoPressed = {};
  int deviceCount = 0;
  auto* devices = SDL_GetTouchDevices(&deviceCount);
  for (int d = 0; d < deviceCount; ++d) {
    int count = 0;
    auto** fingers = SDL_GetTouchFingers(devices[d], &count);
    for (int f = 0; f < count && contactCount < static_cast<int>(contacts.size()); ++f) {
      const auto& finger = *fingers[f];
      int control = -1;
      for (int i = 0; i < oldCount; ++i)
        if (old[static_cast<size_t>(i)].device == devices[d] && old[static_cast<size_t>(i)].finger == finger.id) {
          const auto& before = old[static_cast<size_t>(i)];
          control = before.control;
          if (control == cameraContact && !releaseGuard)
            fhPhotoDrag((finger.x - before.x) * static_cast<float>(w) / unit * (fhSettingsGet(FH_SET_INVERT_X) ? -1.f : 1.f),
                        (finger.y - before.y) * static_cast<float>(h) / unit * (fhSettingsGet(FH_SET_INVERT_Y) ? -1.f : 1.f));
        }
      if (photoTap.active && photoTap.device == devices[d] && photoTap.finger == finger.id) {
        tapHeld = true;
        if (std::hypot((finger.x - photoTap.x) * static_cast<float>(w), (finger.y - photoTap.y) * static_cast<float>(h)) >
            .04f * unit)
          photoTap.active = false;
      }
      if (control == -1) {
        control = cameraContact;
        if (fhPhotoHidden()) {
          if (!releaseGuard) {
            photoTap = {true, devices[d], finger.id, finger.x, finger.y};
            tapHeld = true;
          }
        } else {
          const auto& stick = controls[0];
          bool occupied = false;
          for (int i = 0; i < oldCount; ++i) occupied |= old[static_cast<size_t>(i)].control == 0;
          for (int i = 0; i < contactCount; ++i) occupied |= contacts[static_cast<size_t>(i)].control == 0;
          if (!occupied && std::hypot((finger.x - stick.x) * static_cast<float>(w),
                                      (finger.y - stick.y) * static_cast<float>(h)) < stick.radius * unit * 1.2f)
            control = 0;
          for (size_t i = 0; i < photoButtons.size(); ++i) {
            const auto& b = photoButtons[i];
            if (std::abs(finger.x - b.x) * static_cast<float>(w) < b.width * unit &&
                std::abs(finger.y - b.y) * static_cast<float>(h) < b.height * unit * 1.2f)
              control = photoContact - static_cast<int>(i);
          }
          if (control <= photoContact && !releaseGuard) {
            fhHapticsTap();
            if (control == photoContact - 4) fhPhotoHide(1);
            if (control == photoContact - 5) leave = true;
          }
        }
      }
      contacts[static_cast<size_t>(contactCount++)] = {devices[d], finger.id, control, finger.x, finger.y};
      if (releaseGuard) continue;
      if (control == 0) {
        const auto& stick = controls[0];
        const ImVec2 target((finger.x - stick.x) * static_cast<float>(w) / (stick.radius * unit),
                            (finger.y - stick.y) * static_cast<float>(h) / (stick.radius * unit));
        thumbTargets[0] = target;
        const auto axis = fh::touch::stick(target.x, target.y, deadzone, 1.f);
        status.stickX = axis[0];
        status.stickY = axis[1];
      } else if (control <= photoContact) {
        const auto index = static_cast<size_t>(photoContact - control);
        photoPressed[index] = true;
        status.button |= photoButtons[index].button;
      }
    }
    SDL_free(fingers);
  }
  SDL_free(devices);
  if (!tapHeld) {
    if (photoTap.active) fhPhotoHide(0);
    photoTap.active = false;
  }
  if (releaseGuard) {
    if (!contactCount) releaseGuard = false;
    PADClearVirtualStatus(0);
    return;
  }
  if (leave) {
    fhPhotoLeave();
    release();
    return;
  }
  status.triggerLeft = (status.button & PAD_TRIGGER_L) ? 255 : 0;
  status.triggerRight = (status.button & PAD_TRIGGER_R) ? 255 : 0;
  if (contactCount) PADSetVirtualStatus(0, &status);
  else PADClearVirtualStatus(0);
}
}

extern "C" void fhTouchUpdate(void) {
  PADStatus status{};
  thumbTargets = {};
  pressed = {};
  quickPressed = {};
  fhPadUpdate();
  fhHapticsApply();
  if (fhPadUsed()) padActive = true;
  const int padPressed = fhPadTakePressed();
  if ((padPressed & (1 << FH_PAD_MENU)) && fhPhotoActive()) {
    fhPhotoLeave();
    release();
  } else if (fhPhotoActive()) {
  } else if (padPressed & (1 << FH_PAD_MENU)) {
    if (menuOpen) cancel();
    else if (!editing && !quitPrompt) openMenu();
  } else if (!menuOpen && !editing && !quitPrompt) {
    if (padPressed & (1 << FH_PAD_JUMP)) fhCheatsRequest(FH_CHEAT_LEAP);
    if (padPressed & (1 << FH_PAD_SPEED)) fhFunCycleSpeed();
    if (padPressed & (1 << FH_PAD_SAVE)) fhQuickRequest(FH_QUICK_SAVE);
  }
  auto* window = SDL_GetKeyboardFocus();
  const bool photo = fhPhotoActive() != 0;
  if (!window || editing || menuOpen || quitPrompt || (!enabled && !photo)) {
    contactCount = 0;
    releaseGuard = true;
    fhFreeCameraTouchStick(0);
    PADClearVirtualStatus(0);
    return;
  }
  int w, h;
  SDL_GetWindowSize(window, &w, &h);
  if (w <= 0 || h <= 0) { PADClearVirtualStatus(0); return; }
  if (photo) { updatePhoto(w, h); return; }
  float unit = static_cast<float>(std::min(w, h));
  auto old = contacts;
  int oldCount = contactCount;
  contactCount = 0;
  int cameraStick = 0;
  int deviceCount = 0;
  auto* devices = SDL_GetTouchDevices(&deviceCount);
  for (int d = 0; d < deviceCount; ++d) {
    int count = 0;
    auto** fingers = SDL_GetTouchFingers(devices[d], &count);
    if (count > 0 && touchHidden()) {
      padActive = false;
      releaseGuard = true;
    }
    for (int f = 0; f < count && contactCount < static_cast<int>(contacts.size()); ++f) {
      auto& finger = *fingers[f];
      int selected = -1;
      for (int i = 0; i < oldCount; ++i)
        if (old[i].device == devices[d] && old[i].finger == finger.id) {
          selected = old[i].control;
          if (selected == cameraContact && !releaseGuard)
            fhFreeCameraDrag((finger.x - old[i].x) * w / unit, (finger.y - old[i].y) * h / unit);
        }
      if (selected == -1 && hudBounds[2] > hudBounds[0] &&
          finger.x >= hudBounds[0] && finger.x <= hudBounds[2] &&
          finger.y >= hudBounds[1] && finger.y <= hudBounds[3]) selected = -2;
      if (selected == -1) {
        float nearest = 1.f;
        for (size_t i = 0; i < controls.size(); ++i) {
          if (i < 2) {
            bool occupied = false;
            for (int j = 0; j < contactCount; ++j)
              occupied |= contacts[j].control == static_cast<int>(i);
            for (int j = 0; j < oldCount; ++j)
              occupied |= old[j].control == static_cast<int>(i) &&
                          (old[j].device != devices[d] || old[j].finger != finger.id);
            if (occupied) continue;
          }
          auto& c = controls[i];
          float distance = std::hypot((finger.x - c.x) * w, (finger.y - c.y) * h) / (c.radius * unit);
          if (distance < nearest) { nearest = distance; selected = static_cast<int>(i); }
        }
        for (size_t i = 0; i < quick.size(); ++i) {
          if (!quickShown(i)) continue;
          auto& c = quick[i];
          float distance = std::hypot((finger.x - c.x) * w, (finger.y - c.y) * h) / (c.radius * unit);
          if (distance < nearest) { nearest = distance; selected = quickContact - static_cast<int>(i); }
        }
        if (!releaseGuard && (selected >= 2 || selected <= quickContact)) fhHapticsTap();
        if (selected <= quickContact && !releaseGuard) {
          if (selected == quickContact) fhCheatsRequest(FH_CHEAT_LEAP);
          else if (selected == quickContact - 1) fhFunCycleSpeed();
          else fhCheatsRequest(FH_CHEAT_FLY);
        }
        if (selected == -1) selected = fhFreeCameraEnabled() && finger.x > .3f ? cameraContact : -2;
      }
      contacts[contactCount++] = {devices[d], finger.id, selected, finger.x, finger.y};
      cameraStick |= selected == 1;
      if (selected <= quickContact && !releaseGuard) quickPressed[static_cast<size_t>(quickContact - selected)] = true;
      if (selected < 0) continue;
      if (!releaseGuard) pressed[selected] = true;
      auto& c = editableControl(selected);
      if (selected < 2) {
        if (!releaseGuard) thumbTargets[selected] = ImVec2((finger.x - c.x) * w / (c.radius * unit),
                                                         (finger.y - c.y) * h / (c.radius * unit));
        auto axis = fh::touch::stick((finger.x - c.x) * w / (c.radius * unit),
                                    (finger.y - c.y) * h / (c.radius * unit), deadzone,
                                    selected == 0 ? sensitivity : 1.f);
        if (selected == 0) { status.stickX = axis[0]; status.stickY = axis[1]; }
        else { status.substickX = axis[0]; status.substickY = axis[1]; }
      } else if (std::hypot((finger.x - c.x) * w, (finger.y - c.y) * h) <= c.radius * unit * 1.4f) {
        status.button |= c.button;
      }
    }
    SDL_free(fingers);
  }
  SDL_free(devices);
  fhFreeCameraTouchStick(cameraStick);
  status.triggerLeft = (status.button & PAD_TRIGGER_L) ? 255 : 0;
  status.triggerRight = (status.button & PAD_TRIGGER_R) ? 255 : 0;
  status.analogA = (status.button & PAD_BUTTON_A) ? 255 : 0;
  status.analogB = (status.button & PAD_BUTTON_B) ? 255 : 0;
  if (releaseGuard) {
    if (!contactCount) releaseGuard = false;
    PADClearVirtualStatus(0);
    return;
  }
  if (contactCount) PADSetVirtualStatus(0, &status);
  else PADClearVirtualStatus(0);
}

namespace {
void release() {
  releaseGuard = true;
  contactCount = 0;
  PADClearVirtualStatus(0);
}
void cancel() {
  controls = previousControls;
  menuControl = previousMenu;
  opacity = previousOpacity;
  deadzone = previousDeadzone;
  sensitivity = previousSensitivity;
  fhCheatsSet(previousCheats);
  setFun(previousFun);
  fhFunSetClock(previousClock);
  fhFunSetSize(previousSize);
  quick = previousQuick;
  fhHapticsConfigure(previousRumble, previousTaps);
  padHides = previousPadHides;
  fhRadarEnable(previousRadar);
  fhPadListen(-1);
  bool padChanged = false;
  for (int i = 0; i < FH_PAD_COUNT; ++i) {
    padChanged |= fhPadStored(i) != previousPad[static_cast<size_t>(i)];
    fhPadStore(i, previousPad[static_cast<size_t>(i)]);
  }
  if (padChanged) fhPadApply();
  gyro = previousGyro;
  gyroInvert = previousGyroInvert;
  gyroSpeed = previousGyroSpeed;
  applyGyro();
  for (int i = 0; i < FH_SET_COUNT; ++i) fhSettingsSet(i, previousSettings[static_cast<size_t>(i)]);
  menuOpen = editing = false;
  saveFailed = false;
  release();
}
void openMenu() {
  snapshot();
  menuOpen = true;
  page = Page::Main;
  confirmLoad = false;
  confirmPlace = confirmSeek = -1;
  fhHapticsStop();
  saveFailed = false;
  release();
}
void cheat(const char* name, int flag, float scale) {
  const bool on = (fhCheatsGet() & flag) != 0;
  ImGui::PushID(flag);
  if (on) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.50f, .89f, .84f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.50f, .89f, .84f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.02f, .08f, .10f, 1.f));
  }
  const std::string value = std::string(name) + (on ? text(": on", " : activé") : text(": off", " : désactivé"));
  if (ImGui::Button(value.c_str(), ImVec2(-FLT_MIN, 48 * scale))) fhCheatsSet(fhCheatsGet() ^ flag);
  if (on) ImGui::PopStyleColor(3);
  ImGui::PopID();
}
void toggled(bool on) {
  if (!on) return;
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.50f, .89f, .84f, 1.f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.50f, .89f, .84f, 1.f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.02f, .08f, .10f, 1.f));
}
void amber() {
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.f, .71f, .28f, 1.f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.f, .71f, .28f, 1.f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.10f, .07f, .02f, 1.f));
}
bool onOff(const char* name, bool on, float width, float scale) {
  toggled(on);
  const std::string value = std::string(name) + (on ? text(": on", " : oui") : text(": off", " : non"));
  const bool clicked = ImGui::Button(value.c_str(), ImVec2(width, 44 * scale));
  if (on) ImGui::PopStyleColor(3);
  return clicked;
}
void setting(const char* name, int key, float width, float scale) {
  if (onOff(name, fhSettingsGet(key) != 0, width, scale)) fhSettingsSet(key, !fhSettingsGet(key));
}
void choice(const char* name, int key, int value, float width, float scale) {
  const bool on = fhSettingsGet(key) == value;
  toggled(on);
  if (ImGui::Button(name, ImVec2(width, 40 * scale))) fhSettingsSet(key, value);
  if (on) ImGui::PopStyleColor(3);
}
float columns(int count) {
  const float gap = ImGui::GetStyle().ItemSpacing.x * static_cast<float>(count - 1);
  return (ImGui::GetContentRegionAvail().x - gap) / static_cast<float>(count);
}
void back(float scale) {
  if (ImGui::Button(text("Back", "Retour"), ImVec2(-FLT_MIN, 40 * scale))) page = Page::Main;
}
void fun(const char* name, int flag, float width, float scale) {
  const bool on = (fhFunGet() & flag) != 0;
  toggled(on);
  const std::string value = std::string(name) + (on ? text(": on", " : oui") : text(": off", " : non"));
  if (ImGui::Button(value.c_str(), ImVec2(width, 48 * scale))) setFun(fhFunGet() ^ flag);
  if (on) ImGui::PopStyleColor(3);
}
void clockChoice(const char* name, int clock, float width, float scale) {
  const bool on = fhFunGetClock() == clock;
  toggled(on);
  if (ImGui::Button(name, ImVec2(width, 48 * scale))) fhFunSetClock(clock);
  if (on) ImGui::PopStyleColor(3);
}
const char* quickLabel(size_t index) {
  if (index == 0) return text("JUMP", "SAUT");
  if (index == 2) return text("FLY", "VOL");
  const float speed = fhFunSpeed();
  return speed == 2.f ? "x2" : speed == .5f ? "x0.5" : "x1";
}
const char* editableLabel(int index) {
  if (index < quickIndex) return editableControl(index).label;
  return index == quickIndex ? text("Jump", "Saut") : index == quickIndex + 1 ? text("Speed", "Vitesse") : text("Fly", "Vol");
}
void oneShot(const char* name, int action, float width, float scale) {
  const bool armed = confirmAction == action;
  ImGui::PushID(action);
  if (armed) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.f, .71f, .28f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.f, .71f, .28f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.10f, .07f, .02f, 1.f));
  }
  if (ImGui::Button(armed ? text("Confirm: no undo", "Confirmer (définitif)") : name, ImVec2(width, 48 * scale))) {
    if (armed) fhCheatsRequest(action);
    confirmAction = armed ? 0 : action;
  }
  if (armed) ImGui::PopStyleColor(3);
  ImGui::PopID();
}
void percentage(const char* label, float& value, float low, float high) {
  ImGui::PushID(label);
  ImGui::TextUnformatted(label);
  ImGui::SetNextItemWidth(-FLT_MIN);
  float percent = value * 100.f;
  if (ImGui::SliderFloat("##value", &percent, low * 100.f, high * 100.f, "%.0f%%", ImGuiSliderFlags_NoInput))
    value = percent / 100.f;
  ImGui::PopID();
}
const char* zoneName(int zone) {
  if (french && zone == fhZonesFind(7)) return "Vallée ThornTail";
  if (french && zone == fhZonesFind(29)) return "Cap Claw";
  return fhZonesName(zone);
}
std::string placeName(int place) {
  FhQuickInfo info;
  fhQuickInfo(place, &info);
  if (!info.exists) return text("Empty", "Vide");
  const int zone = fhZonesFind(info.map);
  std::string value = zone >= 0 ? zoneName(zone) : info.map >= 0 ? text("Passage", "Passage") : text("Save", "Sauvegarde");
  const std::time_t stamp = static_cast<std::time_t>(info.time);
  std::tm local{};
  char when[32] = "";
  if (info.time > 0 && localtime_r(&stamp, &local))
    std::strftime(when, sizeof(when), french ? "%d/%m  %H:%M" : "%m/%d  %H:%M", &local);
  return value + "  " + when;
}
void sizeChoice(const char* name, int value, float width, float scale) {
  const bool on = fhFunGetSize() == value;
  toggled(on);
  if (ImGui::Button(name, ImVec2(width, 42 * scale))) fhFunSetSize(value);
  if (on) ImGui::PopStyleColor(3);
}
void saveAndClose() {
  if (!path.empty()) {
    save();
    fhSettingsSave();
  }
  menuOpen = editing = false;
  saveFailed = false;
  release();
}
void footer(float scale) {
  if (saveFailed) ImGui::TextColored(ImVec4(1, .3f, .3f, 1), "touch.json: I/O error");
  float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.f;
  if (ImGui::Button(text("Save controls", "Enregistrer"), ImVec2(width, 44 * scale))) {
    saveFailed = path.empty() || !save() || !fhSettingsSave();
    if (!saveFailed) menuOpen = editing = false;
    release();
  }
  ImGui::SameLine();
  if (ImGui::Button(text("Cancel", "Annuler"), ImVec2(width, 44 * scale))) cancel();
}
ImU32 color(int r, int g, int b, float alpha) {
  return IM_COL32(r, g, b, static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 255.f + .5f));
}
void label(ImDrawList* draw, const char* value, ImVec2 center, float height, ImU32 tint) {
  auto* font = ImGui::GetFont();
  const auto extent = font->CalcTextSizeA(height, FLT_MAX, 0.f, value);
  draw->AddText(font, height, ImVec2(center.x - extent.x / 2, center.y - extent.y / 2), tint, value);
}
void arrow(ImDrawList* draw, ImVec2 center, float dx, float dy, float length, float width, ImU32 tint) {
  draw->AddTriangleFilled(ImVec2(center.x + dx * length, center.y + dy * length),
                          ImVec2(center.x - dx * length * .6f - dy * width, center.y - dy * length * .6f + dx * width),
                          ImVec2(center.x - dx * length * .6f + dy * width, center.y - dy * length * .6f - dx * width), tint);
}
void drawStick(ImDrawList* draw, ImVec2 center, float r, const fh::touch::Thumb& thumb, const char* name, bool active,
               float alpha) {
  const bool secondary = name != nullptr;
  const float strong = std::min(1.f, alpha + .35f);
  const auto accent = [&](float a) { return secondary ? color(255, 181, 71, a) : color(127, 227, 214, a); };
  draw->AddCircleFilled(center, r, color(6, 20, 25, alpha * .8f), 64);
  draw->AddCircle(center, r, accent(active ? strong : strong * .6f), 64, std::max(1.5f, r * .025f));
  constexpr std::array<ImVec2, 4> directions{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
  for (const auto& d : directions)
    arrow(draw, ImVec2(center.x + d.x * r * .82f, center.y + d.y * r * .82f), d.x, d.y, r * .06f, r * .08f, accent(strong * .7f));
  const ImVec2 knob(center.x + thumb.x * r * .5f, center.y + thumb.y * r * .5f);
  draw->AddCircleFilled(ImVec2(knob.x, knob.y + r * .05f), r * .44f, color(0, 0, 0, alpha * .6f), 48);
  draw->AddCircleFilled(knob, r * .42f, secondary ? color(92, 58, 18, strong) : color(18, 74, 80, strong), 48);
  draw->AddCircleFilled(ImVec2(knob.x, knob.y - r * .05f), r * .31f,
                        secondary ? color(132, 86, 30, strong) : color(32, 108, 112, strong), 48);
  draw->AddCircle(knob, r * .42f, accent(strong), 48, std::max(1.5f, r * .03f));
  if (name) label(draw, name, knob, r * .42f, color(238, 247, 245, strong));
}
void drawPill(ImDrawList* draw, ImVec2 center, float x, float y, bool active, bool warm, float alpha) {
  const float strong = std::min(1.f, alpha + .35f);
  const ImVec2 low(center.x - x, center.y - y), high(center.x + x, center.y + y);
  draw->AddRectFilled(low, high, active ? color(127, 227, 214, strong * .75f) : color(10, 34, 41, std::min(1.f, alpha + .1f)), y);
  draw->AddRect(low, high, warm ? color(255, 181, 71, strong) : color(127, 227, 214, strong), y, 0, std::max(1.5f, y * .07f));
}
void drawMenu(ImDrawList* draw, ImVec2 low, ImVec2 high, bool active, float alpha) {
  const float height = high.y - low.y;
  const ImVec2 center((low.x + high.x) / 2, (low.y + high.y) / 2);
  drawPill(draw, center, (high.x - low.x) / 2 - 2, height / 2 - 2, active, true, alpha);
  for (int line = -1; line <= 1; ++line) {
    const float y = center.y + static_cast<float>(line) * height * .16f;
    draw->AddRectFilled(ImVec2(center.x - height * .22f, y - height * .035f),
                        ImVec2(center.x + height * .22f, y + height * .035f), color(238, 247, 245, alpha + .35f), height * .035f);
  }
}
void drawControls(ImDrawList* draw, ImVec2 origin, ImVec2 size, bool preview) {
  const float unit = std::min(size.x, size.y);
  const float alpha = preview ? .85f : opacity;
  const float strong = std::min(1.f, alpha + .35f);
  for (size_t i = 0; i < controls.size(); ++i) {
    const auto& c = controls[i];
    const ImVec2 center(origin.x + c.x * size.x, origin.y + c.y * size.y);
    const bool chosen = preview && selected == static_cast<int>(i);
    const bool active = chosen || (!preview && pressed[i]);
    const float r = c.radius * unit;
    if (chosen) draw->AddCircle(center, r * 1.12f, color(255, 181, 71, 1.f), 64, 3.f);
    if (i < 2) {
      const auto target = preview ? ImVec2() : thumbTargets[i];
      thumbs[i].follow(target.x, target.y, ImGui::GetIO().DeltaTime);
      drawStick(draw, center, r, thumbs[i], i == 1 ? c.label : nullptr, active, alpha);
    } else if (i < 6) {
      const bool filled = i < 4;
      const float shown = active ? r * .94f : r;
      const ImU32 accent = i == 3 ? color(255, 181, 71, strong) : color(127, 227, 214, strong);
      draw->AddCircleFilled(center, shown, color(6, 20, 25, alpha), 48);
      draw->AddCircleFilled(center, shown * .84f, active ? color(238, 247, 245, strong)
                            : i == 2 ? color(58, 167, 156, alpha + .1f) : i == 3 ? color(214, 140, 38, alpha + .1f)
                                     : color(16, 52, 60, alpha + .1f), 48);
      draw->AddCircle(center, shown, accent, 48, std::max(1.5f, r * (filled ? .06f : .045f)));
      label(draw, c.label, center, r * .95f, active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong));
    } else if (i < 9) {
      drawPill(draw, center, r, r * .66f, active, i == 8, alpha);
      label(draw, c.label, center, r * .85f, active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong));
    } else if (i == 9) {
      drawPill(draw, center, r, r * .62f, active, false, alpha);
      const ImU32 tint = active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong);
      arrow(draw, ImVec2(center.x - r * .28f, center.y), 1, 0, r * .24f, r * .24f, tint);
      for (float offset : {.18f, .42f})
        draw->AddRectFilled(ImVec2(center.x + r * offset, center.y - r * .24f),
                            ImVec2(center.x + r * (offset + .12f), center.y + r * .24f), tint);
    } else {
      constexpr std::array<ImVec2, 4> directions{{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
      const auto d = directions[i - 10];
      const ImVec2 low(center.x - r * .86f, center.y - r * .86f), high(center.x + r * .86f, center.y + r * .86f);
      draw->AddRectFilled(low, high, active ? color(127, 227, 214, strong * .75f) : color(10, 34, 41, alpha + .1f), r * .3f);
      draw->AddRect(low, high, color(127, 227, 214, strong * .7f), r * .3f, 0, std::max(1.5f, r * .05f));
      arrow(draw, center, d.x, d.y, r * .42f, r * .42f, active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong));
    }
  }
}
void drawQuick(ImDrawList* draw, ImVec2 origin, ImVec2 size, bool preview) {
  const float unit = std::min(size.x, size.y);
  const float alpha = preview ? .85f : opacity;
  const float strong = std::min(1.f, alpha + .35f);
  for (size_t i = 0; i < quick.size(); ++i) {
    if (!quickShown(i)) continue;
    const auto& c = quick[i];
    const float r = c.radius * unit;
    const ImVec2 center(origin.x + c.x * size.x, origin.y + c.y * size.y);
    const bool chosen = preview && selected == quickIndex + static_cast<int>(i);
    const bool active = chosen || (!preview && quickPressed[i]) || (!preview && i == 1 && fhFunSpeed() != 1.f) ||
                        (!preview && i == 2 && fhFunFlying());
    if (chosen) draw->AddCircle(center, r * 1.2f, color(255, 181, 71, 1.f), 64, 3.f);
    drawPill(draw, center, r, r * .66f, active, true, alpha);
    label(draw, quickLabel(i), center, r * .62f, active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong));
  }
}
constexpr ImGuiWindowFlags panelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoMove;
}

namespace {
void beginPanel(const char* id, const char* title, float width, ImVec2 size, float scale) {
  ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
  ImGui::SetNextWindowSize(ImVec2(std::min(width * scale, size.x * .94f), std::min(460 * scale, size.y * .96f)));
  ImGui::Begin(id, nullptr, panelFlags);
  ImGui::TextUnformatted(title);
  ImGui::BeginChild("Fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale), ImGuiChildFlags_NavFlattened);
}
void endPanel(float scale) {
  ImGui::EndChild();
  footer(scale);
  ImGui::End();
}
void drawNotice(ImDrawList* draw, ImVec2 size, float scale) {
  const char* message = nullptr;
  switch (fhQuickTick(ImGui::GetIO().DeltaTime)) {
  case FH_NOTICE_SAVED: message = text("Quick save done", "Sauvegarde rapide effectuée"); break;
  case FH_NOTICE_LOADED: message = text("Quick save loaded", "Sauvegarde rapide reprise"); break;
  case FH_NOTICE_REFUSED: message = text("Not possible right now", "Impossible pour le moment"); break;
  case FH_NOTICE_FAILED: message = text("Quick save error", "Erreur de sauvegarde rapide"); break;
  case FH_NOTICE_NO_GROUND: message = text("No ground below", "Pas de sol en dessous"); break;
  case FH_NOTICE_NOTHING_LEFT: message = text("Nothing reachable right now", "Rien d'accessible pour le moment"); break;
  default: return;
  }
  const float height = 17 * scale;
  const auto extent = ImGui::GetFont()->CalcTextSizeA(height, FLT_MAX, 0.f, message);
  const ImVec2 center(size.x / 2, size.y * .27f);
  drawPill(draw, center, extent.x / 2 + 18 * scale, 18 * scale, false, true, .75f);
  label(draw, message, center, height, color(238, 247, 245, 1.f));
}
}

namespace {
void drawPhoto(ImDrawList* draw, ImVec2 size, float scale) {
  const float unit = std::min(size.x, size.y);
  const auto& stick = controls[0];
  thumbs[0].follow(thumbTargets[0].x, thumbTargets[0].y, ImGui::GetIO().DeltaTime);
  drawStick(draw, ImVec2(stick.x * size.x, stick.y * size.y), stick.radius * unit, thumbs[0], nullptr, false, .45f);
  for (size_t i = 0; i < photoButtons.size(); ++i) {
    const auto& b = photoButtons[i];
    const ImVec2 center(b.x * size.x, b.y * size.y);
    drawPill(draw, center, b.width * unit, b.height * unit, photoPressed[i], i > 3, .5f);
    label(draw, text(b.english, b.french), center, b.height * unit * .8f,
          photoPressed[i] ? color(6, 20, 25, 1.f) : color(238, 247, 245, 1.f));
  }
  label(draw, text("Slide to look around. After hiding, tap the screen to show the buttons again.",
                   "Glisse pour tourner. Après CACHER, touche l'écran pour revoir les boutons."),
        ImVec2(size.x / 2, size.y - 16 * scale), 13 * scale, color(238, 247, 245, .9f));
}
void drawRadar(ImDrawList* draw, ImVec2 size, float scale) {
  const FhRadar* radar = fhRadarGet();
  if (!radar) return;
  const char* name = radar->category == FH_FIND_CELL ? text("Fuel cell", "Cellule d'énergie")
                     : radar->category == FH_FIND_BAFOM ? "BafomDad" : text("Magic cave", "Grotte magique");
  std::string value = std::string(name) + "  " + std::to_string(static_cast<int>(radar->distance / 10.f));
  if (radar->height > 60.f) value += text(" (above)", " (au-dessus)");
  if (radar->height < -60.f) value += text(" (below)", " (en dessous)");
  const float height = 15 * scale;
  const float width = ImGui::GetFont()->CalcTextSizeA(height, FLT_MAX, 0.f, value.c_str()).x;
  const ImVec2 center(size.x / 2, size.y * .20f);
  const float half = width / 2 + 30 * scale;
  drawPill(draw, center, half, 16 * scale, false, false, .7f);
  arrow(draw, ImVec2(center.x - half + 20 * scale, center.y), std::sin(radar->angle), -std::cos(radar->angle), 12 * scale,
        5 * scale, color(255, 181, 71, 1.f));
  label(draw, value.c_str(), ImVec2(center.x + 12 * scale, center.y), height, color(238, 247, 245, 1.f));
}
void progressCell(int category, int group) {
  int found, total;
  fhProgressCount(category, group, &found, &total);
  ImGui::TableNextColumn();
  if (total == 0) ImGui::TextDisabled("-");
  else if (found == total) ImGui::TextColored(ImVec4(.50f, .89f, .84f, 1.f), "%d/%d", found, total);
  else ImGui::Text("%d/%d", found, total);
}
void progressLine(int category, const char* name) {
  int found, total;
  char missing[512];
  fhProgressCount(category, -1, &found, &total);
  fhProgressMissing(category, french, missing, sizeof(missing));
  if (missing[0]) ImGui::TextWrapped("%s : %d/%d", name, found, total);
  else ImGui::TextColored(ImVec4(.50f, .89f, .84f, 1.f), "%s : %d/%d", name, found, total);
  if (missing[0] && category < FH_FIND_SPIRIT) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.62f, .72f, .71f, 1.f));
    ImGui::TextWrapped("%s : %s", text("Missing", "Il manque"), missing);
    ImGui::PopStyleColor();
  }
}
}

extern "C" int fhTouchMenuOpen(void) { return menuOpen || editing || quitPrompt; }

extern "C" void fhTouchHandleEvent(const SDL_Event* event) {
  if (!event || event->type != SDL_EVENT_KEY_DOWN || event->key.repeat ||
      (event->key.key != SDLK_ESCAPE && event->key.key != SDLK_AC_BACK)) return;
  if (quitPrompt) {
    quitPrompt = false;
    release();
  } else if (editing) {
    editing = false;
    menuOpen = true;
    release();
  } else if (menuOpen) cancel();
  else if (fhPhotoActive()) {
    fhPhotoLeave();
    release();
  } else openMenu();
}

extern "C" void fhTouchDraw(void) {
  auto& io = ImGui::GetIO();
  const ImVec2 size = io.DisplaySize;
  const float unit = std::min(size.x, size.y);
  if (unit <= 0) return;
  const float scale = std::clamp(unit / 480.f, .75f, 3.f);
  if (menuOpen && fhPadListening() < 0) io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
  else io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
  static const ImGuiStyle baseStyle = [] {
    ImGuiStyle style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14, 14);
    style.FramePadding = ImVec2(12, 10);
    style.ItemSpacing = ImVec2(10, 10);
    style.WindowRounding = 12;
    style.FrameRounding = 8;
    style.GrabRounding = 8;
    style.GrabMinSize = 24;
    style.ScrollbarSize = 26;
    auto* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(.03f, .10f, .13f, .97f);
    colors[ImGuiCol_PopupBg] = ImVec4(.04f, .13f, .16f, 1.f);
    colors[ImGuiCol_Border] = ImVec4(.36f, .56f, .55f, .6f);
    colors[ImGuiCol_Button] = ImVec4(.09f, .26f, .30f, 1.f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(.12f, .36f, .40f, 1.f);
    colors[ImGuiCol_ButtonActive] = ImVec4(.18f, .50f, .52f, 1.f);
    colors[ImGuiCol_FrameBg] = ImVec4(.07f, .20f, .23f, 1.f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(.09f, .26f, .30f, 1.f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(.11f, .32f, .36f, 1.f);
    colors[ImGuiCol_SliderGrab] = ImVec4(1.f, .71f, .28f, 1.f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(1.f, .82f, .50f, 1.f);
    return style;
  }();
  ImGui::GetStyle() = baseStyle;
  ImGui::GetStyle().ScaleAllSizes(scale);
  const ImFont* font = io.FontDefault ? io.FontDefault : io.Fonts->Fonts[0];
  io.FontGlobalScale = scale * 16.25f / font->FontSize;
  auto* background = ImGui::GetBackgroundDrawList();
  if (fhPhotoActive() && !fhTouchMenuOpen()) {
    hudBounds = {};
    if (!fhPhotoHidden()) drawPhoto(background, size, scale);
    return;
  }
  if (fhTouchMenuOpen()) background->AddRectFilled(ImVec2(0, 0), size, IM_COL32(10, 17, 28, 255));
  else if (enabled && !touchHidden()) {
    drawControls(background, ImVec2(0, 0), size, false);
    drawQuick(background, ImVec2(0, 0), size, false);
  }
  if (!fhTouchMenuOpen()) {
    drawRadar(background, size, scale);
    drawNotice(background, size, scale);
  }
  if (fhSettingsGet(FH_SET_FPS) && !fhTouchMenuOpen()) {
    ImGui::SetNextWindowPos(ImVec2(12 * scale, 12 * scale), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(.65f);
    ImGui::Begin("FPS", nullptr, panelFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
    ImGui::Text("%.1f FPS | %.2f ms", io.Framerate, io.Framerate > 0 ? 1000.f / io.Framerate : 0.f);
    ImGui::End();
  }
  hudBounds = {};
  if (!fhTouchMenuOpen()) {
    fh::touch::constrainMenu(menuControl, size.x, size.y);
    auto extent = fh::touch::menuSize(menuControl, size.x, size.y);
    ImGui::SetNextWindowPos(ImVec2(size.x * menuControl.x, size.y * menuControl.y), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("Touch toolbar", nullptr, panelFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground);
    if (ImGui::InvisibleButton("Menu", ImVec2(extent[0], extent[1]))) openMenu();
    drawMenu(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::IsItemActive(), opacity);
    const auto pos = ImGui::GetWindowPos();
    const auto bounds = ImGui::GetWindowSize();
    hudBounds = {pos.x / size.x, pos.y / size.y, (pos.x + bounds.x) / size.x, (pos.y + bounds.y) / size.y};
    ImGui::End();
    ImGui::PopStyleVar(2);
  }
  if (editing) {
    float panelWidth = std::min(320 * scale, size.x * .44f);
    ImVec2 space(size.x - panelWidth - 28 * scale, size.y - 28 * scale);
    float fit = std::min(space.x / size.x, space.y / size.y);
    ImVec2 canvas(size.x * fit, size.y * fit);
    ImVec2 origin((size.x - panelWidth - canvas.x) / 2, (size.y - canvas.y) / 2);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(size.x - panelWidth, size.y));
    ImGui::Begin("Layout preview", nullptr, panelFlags | ImGuiWindowFlags_NoBackground |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("##layout", canvas);
    static bool dragging = false;
    if (ImGui::IsItemClicked()) {
      dragging = false;
      float nearest = FLT_MAX;
      for (int i = 0; i < controlCount; ++i) {
        if (i == menuIndex || !editableShown(i)) continue;
        const auto& c = editableControl(i);
        float radius = std::max(c.radius * std::min(canvas.x, canvas.y), 22 * scale);
        float distance = std::hypot(io.MousePos.x - origin.x - c.x * canvas.x,
                                    io.MousePos.y - origin.y - c.y * canvas.y) / radius;
        if (distance <= 1.f && distance < nearest) {
          selected = i;
          nearest = distance;
          dragging = true;
        }
      }
      auto extent = fh::touch::menuSize(menuControl, size.x, size.y);
      if (std::abs(io.MousePos.x - origin.x - menuControl.x * canvas.x) <= extent[0] * fit / 2 &&
          std::abs(io.MousePos.y - origin.y - menuControl.y * canvas.y) <= extent[1] * fit / 2) {
        selected = static_cast<int>(controls.size());
        dragging = true;
      }
    }
    if (dragging && ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
      auto& c = editableControl(selected);
      c.x += io.MouseDelta.x / canvas.x;
      c.y += io.MouseDelta.y / canvas.y;
      if (selected == static_cast<int>(controls.size())) fh::touch::constrainMenu(c, size.x, size.y);
      else fh::touch::constrain(c, size.x / size.y);
    }
    auto* draw = ImGui::GetWindowDrawList();
    ImVec2 corner(origin.x + canvas.x, origin.y + canvas.y);
    draw->AddRectFilled(origin, corner, IM_COL32(18, 30, 46, 255), 8 * scale);
    draw->AddRect(origin, corner, IM_COL32(60, 90, 115, 255), 8 * scale);
    drawControls(draw, origin, canvas, true);
    drawQuick(draw, origin, canvas, true);
    auto menuExtent = fh::touch::menuSize(menuControl, size.x, size.y);
    ImVec2 menuCenter(origin.x + menuControl.x * canvas.x, origin.y + menuControl.y * canvas.y);
    ImVec2 menuMin(menuCenter.x - menuExtent[0] * fit / 2, menuCenter.y - menuExtent[1] * fit / 2);
    ImVec2 menuMax(menuCenter.x + menuExtent[0] * fit / 2, menuCenter.y + menuExtent[1] * fit / 2);
    drawMenu(draw, menuMin, menuMax, selected == static_cast<int>(controls.size()), .85f);
    ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(size.x - panelWidth, 0));
    ImGui::SetNextWindowSize(ImVec2(panelWidth, size.y));
    ImGui::Begin("Control layout", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Edit controls", "Modifier les boutons"));
    if (ImGui::BeginChild("Layout fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale), ImGuiChildFlags_NavFlattened)) {
      ImGui::SetNextItemWidth(-FLT_MIN);
      if (ImGui::BeginCombo("##Control", editableLabel(selected))) {
        for (int i = 0; i < controlCount; ++i)
          if (editableShown(i) && ImGui::Selectable(editableLabel(i), selected == i, 0, ImVec2(0, 32 * scale)))
            selected = i;
        ImGui::EndCombo();
      }
      auto& c = editableControl(selected);
      percentage(text("Position X", "Position horizontale"), c.x, 0.f, 1.f);
      percentage(text("Position Y", "Position verticale"), c.y, 0.f, 1.f);
      percentage(text("Size", "Taille"), c.radius, .025f, .20f);
      if (selected == static_cast<int>(controls.size())) fh::touch::constrainMenu(c, size.x, size.y);
      else fh::touch::constrain(c, size.x / size.y);
      if (ImGui::Button(text("Reset selected", "Réinitialiser ce bouton"), ImVec2(-FLT_MIN, 44 * scale))) c = defaultControl(selected);
      if (ImGui::Button(text("Settings", "Réglages"), ImVec2(-FLT_MIN, 44 * scale))) { editing = false; menuOpen = true; }
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen && page == Page::Cheats) {
    ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(440 * scale, size.x * .94f), std::min(460 * scale, size.y * .94f)));
    ImGui::Begin("Cheat settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Cheats", "Triches"));
    if (ImGui::BeginChild("Cheat fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale), ImGuiChildFlags_NavFlattened)) {
      cheat(text("Infinite health", "Vie infinie"), FH_CHEAT_HEALTH, scale);
      cheat(text("Infinite magic", "Magie infinie"), FH_CHEAT_MAGIC, scale);
      cheat(text("Unlimited items", "Objets illimités"), FH_CHEAT_ITEMS, scale);
      ImGui::PushTextWrapPos(0.f);
      ImGui::TextDisabled("%s", text("Items: consumables and scarabs. You need at least one.",
                                     "Objets : consommables et scarabées. Il faut en avoir au moins un."));
      ImGui::PopTextWrapPos();
      const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.f;
      oneShot(text("Max everything", "Tout au max"), FH_CHEAT_FILL, half, scale);
      ImGui::SameLine();
      oneShot(text("Unlock everything", "Tout débloquer"), FH_CHEAT_UNLOCK, half, scale);
      if (ImGui::Button(text("Settings", "Réglages"), ImVec2(-FLT_MIN, 44 * scale))) page = Page::Main;
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen && page == Page::Fun) {
    ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(660 * scale, size.x * .94f), std::min(470 * scale, size.y * .97f)));
    ImGui::Begin("Fun settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Fun", "S'amuser"));
    if (ImGui::BeginChild("Fun fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale), ImGuiChildFlags_NavFlattened)) {
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * scale, 6 * scale));
      const float third = columns(3);
      const float quarter = columns(4);
      fun(text("Super jump", "Super saut"), FH_FUN_JUMP, third, scale);
      ImGui::SameLine();
      fun(text("Fast run", "Course rapide"), FH_FUN_RUN, third, scale);
      ImGui::SameLine();
      fun(text("One-hit kills", "Coups puissants"), FH_FUN_STRIKE, third, scale);
      fun(text("Speed button", "Bouton vitesse"), FH_FUN_SPEED, third, scale);
      ImGui::SameLine();
      fun(text("Free flight", "Vol libre"), FH_FUN_FLY, third, scale);
      ImGui::SameLine();
      if (ImGui::Button(text("Photo mode", "Mode photo"), ImVec2(third, 48 * scale))) {
        fhPhotoRequest();
        saveAndClose();
      }
      ImGui::PushTextWrapPos(0.f);
      ImGui::TextDisabled("%s", text("Flight: tap FLY to take off or land. A goes up, B goes down.",
                                     "Vol : VOL pour décoller ou se poser, A pour monter, B pour descendre."));
      ImGui::PopTextWrapPos();
      ImGui::TextUnformatted(text("Fox size", "Taille de Fox"));
      sizeChoice(text("Mini", "Mini"), FH_SIZE_MINI, quarter, scale);
      ImGui::SameLine();
      sizeChoice(text("Regular", "D'origine"), FH_SIZE_NORMAL, quarter, scale);
      ImGui::SameLine();
      sizeChoice(text("Big", "Grand"), FH_SIZE_BIG, quarter, scale);
      ImGui::SameLine();
      sizeChoice(text("Giant", "Géant"), FH_SIZE_GIANT, quarter, scale);
      ImGui::TextUnformatted(text("Time of day", "Heure du jour"));
      clockChoice(text("Normal", "Normale"), FH_CLOCK_NORMAL, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Morning", "Matin"), FH_CLOCK_MORNING, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Noon", "Soleil"), FH_CLOCK_NOON, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Night", "Nuit"), FH_CLOCK_NIGHT, quarter, scale);
      const float half = columns(2);
      if (ImGui::Button(text("Teleport", "Téléportation"), ImVec2(half, 44 * scale))) {
        page = Page::Zones;
        confirmZone = -1;
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Settings", "Réglages"), ImVec2(half, 44 * scale))) page = Page::Main;
      ImGui::PopStyleVar();
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen && page == Page::Saves) {
    beginPanel("Saves settings", text("Quick saves", "Sauvegardes rapides"), 660, size, scale);
    const float wide = columns(4);
    for (int place = 0; place < FH_QUICK_PLACES; ++place) {
      FhQuickInfo info;
      fhQuickInfo(place, &info);
      ImGui::PushID(place);
      ImGui::AlignTextToFramePadding();
      const std::string name = std::to_string(place + 1) + ".  " + placeName(place);
      if (info.exists) ImGui::TextUnformatted(name.c_str());
      else ImGui::TextDisabled("%s", name.c_str());
      ImGui::SameLine(wide * 2.f + ImGui::GetStyle().ItemSpacing.x * 2.f);
      const bool replacing = confirmPlace == place * 2;
      if (replacing) amber();
      const std::string keep = std::string(replacing ? text("Replace?", "Remplacer ?") : text("Save", "Sauver")) + "###save" + std::to_string(place);
      if (ImGui::Button(keep.c_str(), ImVec2(wide, 56 * scale))) {
        if (!info.exists || replacing) {
          fhQuickSelect(place);
          fhQuickRequest(FH_QUICK_SAVE);
          saveAndClose();
        } else confirmPlace = place * 2;
      }
      if (replacing) ImGui::PopStyleColor(3);
      ImGui::SameLine();
      ImGui::BeginDisabled(!info.exists);
      const bool loading = confirmPlace == place * 2 + 1;
      if (loading) amber();
      const std::string resume = std::string(loading ? text("Confirm", "Confirmer") : text("Load", "Reprendre")) + "###load" + std::to_string(place);
      if (ImGui::Button(resume.c_str(), ImVec2(wide, 56 * scale))) {
        if (loading) {
          fhQuickSelect(place);
          fhQuickRequest(FH_QUICK_LOAD);
          saveAndClose();
        } else confirmPlace = place * 2 + 1;
      }
      if (loading) ImGui::PopStyleColor(3);
      ImGui::EndDisabled();
      ImGui::PopID();
    }
    back(scale);
    endPanel(scale);
  } else if (menuOpen && page == Page::Zones) {
    ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(660 * scale, size.x * .94f), std::min(460 * scale, size.y * .94f)));
    ImGui::Begin("Teleport settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Teleport", "Téléportation"));
    if (ImGui::BeginChild("Zone fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale), ImGuiChildFlags_NavFlattened)) {
      const float third = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2) / 3.f;
      ImGui::PushTextWrapPos(0.f);
      ImGui::TextDisabled("%s", text("Quick save first. Bad spot? Pick the same zone again.",
                                     "Mal arrivé ? Choisis encore la même zone pour un autre endroit."));
      ImGui::PopTextWrapPos();
      for (int zone = 0; zone < FH_ZONE_COUNT; ++zone) {
        const bool armed = confirmZone == zone;
        if (zone % 3 != 0) ImGui::SameLine();
        ImGui::PushID(zone);
        ImGui::BeginDisabled(!fhZonesAvailable(zone));
        if (armed) {
          ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.f, .71f, .28f, 1.f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.f, .71f, .28f, 1.f));
          ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.10f, .07f, .02f, 1.f));
        }
        if (ImGui::Button(armed ? text("Go!", "C'est parti !") : zoneName(zone), ImVec2(third, 40 * scale))) {
          if (armed) {
            fhZonesRequest(zone);
            saveAndClose();
          }
          confirmZone = armed ? -1 : zone;
        }
        if (armed) ImGui::PopStyleColor(3);
        ImGui::EndDisabled();
        ImGui::PopID();
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Back to fun", "Retour"), ImVec2(third, 40 * scale))) page = Page::Fun;
      const bool every = (fhFunGet() & FH_FUN_ZONES) != 0;
      if (onOff(text("Open every zone", "Débloquer toutes les zones"), every, -FLT_MIN, scale)) setFun(fhFunGet() ^ FH_FUN_ZONES);
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen && page == Page::Controls) {
    beginPanel("Touch settings", text("Controls", "Commandes"), 440, size, scale);
    const float half = columns(2);
    if (ImGui::Button(text("Edit controls", "Modifier les boutons"), ImVec2(half, 48 * scale))) {
      menuOpen = false;
      editing = true;
      if (!editableShown(selected)) selected = 0;
      release();
    }
    ImGui::SameLine();
    if (ImGui::Button(text("Reset controls", "Réinitialiser"), ImVec2(half, 48 * scale))) {
      controls = fh::touch::defaults;
      menuControl = fh::touch::defaultMenu;
      quick = fh::touch::defaultQuick;
      opacity = .45f;
      deadzone = .15f;
      sensitivity = 1.f;
    }
    percentage(text("Opacity", "Opacité"), opacity, .1f, 1.f);
    percentage(text("Left stick sensitivity", "Sensibilité du joystick gauche"), sensitivity, .5f, 2.f);
    percentage(text("Deadzone", "Zone morte des joysticks"), deadzone, 0.f, .5f);
    back(scale);
    endPanel(scale);
  } else if (menuOpen && page == Page::Picture) {
    beginPanel("Picture settings", text("Camera, picture and sound", "Caméra, image et son"), 460, size, scale);
    const float half = columns(2);
    const float third = columns(3);
    const float fifth = columns(5);
    setting(text("Free camera", "Caméra libre"), FH_SET_FREE_CAMERA, half, scale);
    ImGui::SameLine();
    setting(text("Show FPS", "Afficher les FPS"), FH_SET_FPS, half, scale);
    setting(text("Invert left/right", "Inverser gauche/droite"), FH_SET_INVERT_X, half, scale);
    ImGui::SameLine();
    setting(text("Invert up/down", "Inverser haut/bas"), FH_SET_INVERT_Y, half, scale);
    ImGui::TextUnformatted(text("Camera speed", "Vitesse de la caméra"));
    constexpr std::array<const char*, 5> speeds{"0.5x", "0.75x", "1x", "1.5x", "2x"};
    for (int i = 0; i < 5; ++i) {
      if (i) ImGui::SameLine();
      choice(speeds[static_cast<size_t>(i)], FH_SET_CAMERA_SPEED, i, fifth, scale);
    }
    ImGui::TextUnformatted(text("Screen shape", "Format de l'image"));
    choice("4:3", FH_SET_ASPECT, 0, third, scale);
    ImGui::SameLine();
    choice("16:9", FH_SET_ASPECT, 1, third, scale);
    ImGui::SameLine();
    choice(text("Full screen", "Plein écran"), FH_SET_ASPECT, 2, third, scale);
    int volume = fhSettingsGet(FH_SET_VOLUME);
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(width - third - ImGui::GetStyle().ItemSpacing.x);
    if (ImGui::SliderInt("##volume", &volume, 0, 100, text("Volume: %d%%", "Volume : %d%%"), ImGuiSliderFlags_NoInput))
      fhSettingsSet(FH_SET_VOLUME, volume);
    ImGui::SameLine();
    if (ImGui::Button(text("Back", "Retour"), ImVec2(third, 40 * scale))) page = Page::Main;
    endPanel(scale);
  } else if (menuOpen && page == Page::Progress) {
    int found, total;
    fhProgressCount(-1, -1, &found, &total);
    const bool ready = fhProgressReady() != 0;
    const std::string title = std::string(text("Progress", "Progression")) +
                              (ready ? " : " + std::to_string(total ? found * 100 / total : 0) + " %  (" + std::to_string(found) +
                                           "/" + std::to_string(total) + ")" : "");
    beginPanel("Progress settings", title.c_str(), 760, size, scale);
    const float half = columns(2);
    const float room = ImGui::GetContentRegionAvail().y - 54 * scale;
    if (!ready) {
      ImGui::BeginChild("Progress wait", ImVec2(0, room), ImGuiChildFlags_NavFlattened);
      ImGui::TextWrapped("%s", text("Load your save, play a few seconds, then come back here.",
                                    "Charge ta partie, joue quelques secondes, puis reviens ici."));
      ImGui::EndChild();
    } else {
      ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(4 * scale, 1.2f * scale));
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6 * scale, 3 * scale));
      ImGui::BeginChild("Progress zones", ImVec2(half, room), ImGuiChildFlags_NavFlattened);
      ImGui::SetWindowFontScale(.86f);
      if (ImGui::BeginTable("zones", 4, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("zone", 0, 2.6f);
        for (const char* name : {"cells", "bafom", "caves"}) ImGui::TableSetupColumn(name, 0, 1.1f);
        ImGui::TableNextRow();
        for (const char* name : {text("Zone", "Zone"), text("Cells", "Cellules"), "Bafom", text("Caves", "Grottes")}) {
          ImGui::TableNextColumn();
          ImGui::TextDisabled("%s", name);
        }
        for (int group = 0; group < FH_FIND_GROUPS; ++group) {
          int zoneFound, zoneTotal;
          fhProgressCount(-2, group, &zoneFound, &zoneTotal);
          for (int category = 0; category < FH_FIND_PLACED; ++category) {
            int partFound, partTotal;
            fhProgressCount(category, group, &partFound, &partTotal);
            zoneTotal += partTotal;
          }
          if (zoneTotal == 0) continue;
          ImGui::TableNextRow();
          ImGui::TableNextColumn();
          ImGui::TextUnformatted(group == FH_FIND_OTHER ? text("Passages", "Passages") : zoneName(group));
          for (int category = 0; category < FH_FIND_PLACED; ++category) progressCell(category, group);
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Total");
        for (int category = 0; category < FH_FIND_PLACED; ++category) progressCell(category, -1);
        ImGui::EndTable();
      }
      ImGui::EndChild();
      ImGui::SameLine();
      ImGui::BeginChild("Progress lists", ImVec2(0, room), ImGuiChildFlags_NavFlattened);
      ImGui::SetWindowFontScale(.86f);
      progressLine(FH_FIND_SPIRIT, text("Krazoa spirits", "Esprits Krazoa"));
      progressLine(FH_FIND_STONE, text("SpellStones", "Pierres magiques"));
      progressLine(FH_FIND_STAFF, text("Staff powers", "Pouvoirs du bâton"));
      progressLine(FH_FIND_TOKEN, text("Cheat tokens", "Jetons secrets"));
      progressLine(FH_FIND_MAP, text("Maps", "Cartes"));
      progressLine(FH_FIND_GEAR, text("Gear", "Équipement"));
      ImGui::EndChild();
      ImGui::PopStyleVar(2);
    }
    const float fifth = columns(5);
    if (onOff(text("Item finder", "Détecteur"), fhRadarEnabled() != 0, fifth, scale)) fhRadarEnable(!fhRadarEnabled());
    const std::array<const char*, FH_FIND_PLACED> targets{text("To a cell", "Vers cellule"), text("To a Bafom", "Vers Bafom"),
                                                          text("To a cave", "Vers grotte")};
    for (int category = 0; category < FH_FIND_PLACED; ++category) {
      const bool armed = confirmSeek == category;
      ImGui::SameLine();
      ImGui::BeginDisabled(!ready);
      if (armed) amber();
      ImGui::PushID(category);
      if (ImGui::Button(armed ? text("Go!", "Y aller !") : targets[static_cast<size_t>(category)], ImVec2(fifth, 44 * scale))) {
        if (armed) {
          fhProgressSeek(category);
          saveAndClose();
        }
        confirmSeek = armed ? -1 : category;
      }
      ImGui::PopID();
      if (armed) ImGui::PopStyleColor(3);
      ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button(text("Back", "Retour"), ImVec2(fifth, 44 * scale))) page = Page::Main;
    endPanel(scale);
  } else if (menuOpen && page == Page::Pad) {
    beginPanel("Pad settings", text("Gamepad", "Manette"), 660, size, scale);
    const bool connected = fhPadConnected() != 0;
    const int listening = fhPadListening();
    ImGui::PushTextWrapPos(0.f);
    if (!connected) ImGui::TextDisabled("%s", text("Connect a Bluetooth or USB gamepad.", "Connecte une manette en Bluetooth ou en USB."));
    else if (listening >= 0) ImGui::TextColored(ImVec4(1.f, .71f, .28f, 1.f), "%s", text("Press the button to use.", "Appuie sur la touche à utiliser."));
    else ImGui::TextDisabled("%s", text("Tap an action, then press a gamepad button.", "Touche une action, puis appuie sur une touche de la manette."));
    ImGui::PopTextWrapPos();
    const std::array<const char*, FH_PAD_COUNT> names{"A", "B", "X", "Y", "Z", "Start", "L", "R", text("Jump", "Saut"),
                                                      text("Speed", "Vitesse"), text("Quick save", "Sauv. rapide"), "Menu"};
    const float third = columns(3);
    ImGui::BeginDisabled(!connected);
    for (int i = 0; i < FH_PAD_COUNT; ++i) {
      if (i % 3) ImGui::SameLine();
      const bool armed = listening == i;
      if (armed) amber();
      const std::string value = std::string(names[static_cast<size_t>(i)]) + " : " + (armed ? "..." : fhPadLabel(i)) + "##pad" + std::to_string(i);
      if (ImGui::Button(value.c_str(), ImVec2(third, 44 * scale))) fhPadListen(armed ? -1 : i);
      if (armed) ImGui::PopStyleColor(3);
    }
    if (ImGui::Button(text("Default buttons", "Touches d'origine"), ImVec2(third, 44 * scale))) fhPadReset();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (onOff(text("Hide touch buttons", "Cacher le tactile"), padHides, third, scale)) padHides = !padHides;
    ImGui::SameLine();
    if (ImGui::Button(text("Back", "Retour"), ImVec2(third, 44 * scale))) {
      fhPadListen(-1);
      page = Page::Main;
    }
    endPanel(scale);
  } else if (menuOpen && page == Page::Motion) {
    beginPanel("Motion settings", text("Vibration and gyroscope", "Vibrations et gyroscope"), 460, size, scale);
    const float half = columns(2);
    const float quarter = columns(4);
    ImGui::TextUnformatted(text("Game vibration", "Vibrations du jeu"));
    const std::array<const char*, FH_RUMBLE_COUNT> levels{text("None", "Aucune"), text("Soft", "Douce"),
                                                          text("Medium", "Normale"), text("Strong", "Forte")};
    for (int i = 0; i < FH_RUMBLE_COUNT; ++i) {
      if (i) ImGui::SameLine();
      const bool on = fhHapticsRumble() == i;
      toggled(on);
      if (ImGui::Button(levels[static_cast<size_t>(i)], ImVec2(quarter, 44 * scale))) fhHapticsConfigure(i, fhHapticsButtons());
      if (on) ImGui::PopStyleColor(3);
    }
    if (onOff(text("Button vibration", "Vibration des boutons"), fhHapticsButtons() != 0, -FLT_MIN, scale))
      fhHapticsConfigure(fhHapticsRumble(), !fhHapticsButtons());
    if (onOff(text("Gyro aiming", "Visée gyro"), gyro, half, scale)) gyro = !gyro;
    ImGui::SameLine();
    if (onOff(text("Invert gyro", "Gyro inversé"), gyroInvert, half, scale)) gyroInvert = !gyroInvert;
    percentage(text("Gyro sensitivity", "Sensibilité du gyroscope"), gyroSpeed, .5f, 3.f);
    applyGyro();
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextDisabled("%s", text("Tilt the phone in first person (Z) or while aiming the staff.",
                                   "Incline le téléphone en vue subjective (Z) ou en visant au bâton."));
    ImGui::PopTextWrapPos();
    back(scale);
    endPanel(scale);
  } else if (menuOpen) {
    beginPanel("Main settings", "Menu", 460, size, scale);
    const float half = columns(2);
    const float third = columns(3);
    if (ImGui::Button(text("Quick save", "Sauver"), ImVec2(third, 60 * scale))) {
      fhQuickRequest(FH_QUICK_SAVE);
      saveAndClose();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!fhQuickExists());
    const bool armed = confirmLoad;
    if (armed) amber();
    if (ImGui::Button(armed ? text("Confirm load", "Confirmer") : text("Quick load", "Reprendre"), ImVec2(third, 60 * scale))) {
      confirmLoad = !armed;
      if (armed) {
        fhQuickRequest(FH_QUICK_LOAD);
        saveAndClose();
      }
    }
    if (armed) ImGui::PopStyleColor(3);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(text("All saves", "Mes 4 saves"), ImVec2(third, 60 * scale))) {
      page = Page::Saves;
      confirmPlace = -1;
    }
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextDisabled("%s", (std::string(text("Slot ", "Emplacement ")) + std::to_string(fhQuickSelected() + 1) + " : " +
                               placeName(fhQuickSelected())).c_str());
    ImGui::TextDisabled("%s", text("Loading loses later progress.", "Reprendre efface ce que tu as fait depuis."));
    ImGui::PopTextWrapPos();
    struct Entry { const char* name; Page target; };
    const std::array<Entry, 7> entries{{{text("Cheats", "Triches"), Page::Cheats}, {text("Fun", "S'amuser"), Page::Fun},
                                        {text("Controls", "Commandes"), Page::Controls},
                                        {text("Camera and picture", "Caméra, image, son"), Page::Picture},
                                        {text("Motion", "Vibrations et gyro"), Page::Motion},
                                        {text("Gamepad", "Manette"), Page::Pad},
                                        {text("Progress", "Progression 100 %"), Page::Progress}}};
    for (size_t i = 0; i < entries.size(); ++i) {
      if (i % 2) ImGui::SameLine();
      if (ImGui::Button(entries[i].name, ImVec2(half, 48 * scale))) {
        page = entries[i].target;
        confirmAction = 0;
        confirmLoad = false;
        confirmSeek = -1;
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(text("Launcher", "Launcher"), ImVec2(half, 48 * scale))) quitPrompt = true;
    endPanel(scale);
  }
  if (quitPrompt && !ImGui::IsPopupOpen("Return to launcher?")) ImGui::OpenPopup("Return to launcher?");
  ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
  ImGui::SetNextWindowSize(ImVec2(std::min(360 * scale, size.x * .94f), 0));
  if (ImGui::BeginPopupModal("Return to launcher?", nullptr, panelFlags | ImGuiWindowFlags_AlwaysAutoResize)) {
    if (!quitPrompt) ImGui::CloseCurrentPopup();
    ImGui::TextUnformatted(text("Return to launcher?", "Revenir au launcher ?"));
    float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (ImGui::Button(text("Exit game", "Quitter le jeu"), ImVec2(width, 48 * scale))) {
      quitPrompt = false;
      cancel();
      fhRequestQuit();
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(text("Back", "Retour"), ImVec2(width, 48 * scale))) {
      quitPrompt = false;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
}

extern "C" int fhTouchConfigure(void) {
  while (fhTouchMenuOpen()) {
    if (fhQuitRequested()) return 0;
    for (const AuroraEvent* event = aurora_update(); event && event->type != AURORA_NONE; ++event) {
      if (event->type == AURORA_EXIT) return 0;
      if (event->type == AURORA_SDL_EVENT) fhTouchHandleEvent(&event->sdl);
    }
    fhTouchUpdate();
    if (aurora_begin_frame()) {
      fhTouchDraw();
      aurora_end_frame();
    }
    SDL_Delay(16);
  }
  return !fhQuitRequested();
}
