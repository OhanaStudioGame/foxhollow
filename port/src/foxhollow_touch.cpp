#include "foxhollow_touch_model.hpp"
#include "foxhollow_touch.h"
#include "foxhollow_camera.h"
#include "foxhollow_cheats.h"
#include "foxhollow_zones.h"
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
constexpr std::array<int, 2> quickFlags{FH_FUN_JUMP, FH_FUN_SPEED};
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
enum class Page { Main, Cheats, Fun, Zones };
Page page = Page::Main;
int confirmZone = -1;
int confirmAction = 0;
bool quitPrompt = false;
int selected = 0;
std::array<float, 4> hudBounds{};
bool enabled = true;
bool showFps = false;
bool releaseGuard = false;
bool saveFailed = false;
float opacity = .45f, deadzone = .15f, sensitivity = 1.f;
std::array<bool, fh::touch::defaults.size()> pressed{};
bool french = false;
const char* text(const char* english, const char* translated) { return french ? translated : english; }
std::string path;
constexpr int cameraContact = -3;
constexpr int quickContact = -10;
std::array<bool, 2> quickPressed{};
struct Contact { SDL_TouchID device; SDL_FingerID finger; int control; float x, y; };
std::array<Contact, 16> contacts;
int contactCount = 0;
std::array<ImVec2, 2> thumbTargets{};
std::array<fh::touch::Thumb, 2> thumbs{};
auto previousControls = controls;
float previousOpacity = opacity, previousDeadzone = deadzone, previousSensitivity = sensitivity;
int previousCheats = 0, previousFun = 0, previousClock = 0;
void snapshot() {
  previousControls = controls;
  previousMenu = menuControl;
  previousOpacity = opacity;
  previousDeadzone = deadzone;
  previousSensitivity = sensitivity;
  previousCheats = fhCheatsGet();
  previousFun = fhFunGet();
  previousClock = fhFunGetClock();
  previousQuick = quick;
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
  const char* fps = std::getenv("FOXHOLLOW_SHOW_FPS");
  showFps = fps && std::string(fps) == "1";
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
      if (saved.size() != loadedQuick.size()) return;
      for (size_t i = 0; i < loadedQuick.size(); ++i) {
        loadedQuick[i].x = saved.at(i).at(0).get<float>();
        loadedQuick[i].y = saved.at(i).at(1).get<float>();
        loadedQuick[i].radius = saved.at(i).at(2).get<float>();
        if (!fh::touch::valid(loadedQuick[i].x, loadedQuick[i].y, loadedQuick[i].radius)) return;
      }
    }
    const int loadedFun = data.value("fun", 0);
    const int loadedClock = data.value("clock", 0);
    quick = loadedQuick;
    menuControl = loadedMenu;
    controls = loaded;
    opacity = std::clamp(a, .1f, 1.f);
    deadzone = std::clamp(d, 0.f, .5f);
    sensitivity = std::clamp(s, .5f, 2.f);
    fhCheatsSet(data.value("cheats", 0));
    fhFunSet(loadedFun);
    fhFunSetClock(loadedClock);
    snapshot();
  } catch (const nlohmann::json::exception&) {}
}

extern "C" void fhTouchUpdate(void) {
  PADStatus status{};
  thumbTargets = {};
  pressed = {};
  quickPressed = {};
  auto* window = SDL_GetKeyboardFocus();
  if (!window || editing || menuOpen || quitPrompt || !enabled) {
    contactCount = 0;
    releaseGuard = true;
    fhFreeCameraTouchStick(0);
    PADClearVirtualStatus(0);
    return;
  }
  int w, h;
  SDL_GetWindowSize(window, &w, &h);
  if (w <= 0 || h <= 0) { PADClearVirtualStatus(0); return; }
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
        if (selected <= quickContact && !releaseGuard) {
          if (selected == quickContact) fhCheatsRequest(FH_CHEAT_LEAP);
          else fhFunCycleSpeed();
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
  fhFunSet(previousFun);
  fhFunSetClock(previousClock);
  quick = previousQuick;
  menuOpen = editing = false;
  saveFailed = false;
  release();
}
void openMenu() {
  snapshot();
  menuOpen = true;
  page = Page::Main;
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
void fun(const char* name, int flag, float width, float scale) {
  const bool on = (fhFunGet() & flag) != 0;
  toggled(on);
  const std::string value = std::string(name) + (on ? text(": on", " : oui") : text(": off", " : non"));
  if (ImGui::Button(value.c_str(), ImVec2(width, 48 * scale))) fhFunSet(fhFunGet() ^ flag);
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
  const float speed = fhFunSpeed();
  return speed == 2.f ? "x2" : speed == .5f ? "x0.5" : "x1";
}
const char* editableLabel(int index) {
  if (index < quickIndex) return editableControl(index).label;
  return index == quickIndex ? text("Jump", "Saut") : text("Speed", "Vitesse");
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
void footer(float scale) {
  if (saveFailed) ImGui::TextColored(ImVec4(1, .3f, .3f, 1), "touch.json: I/O error");
  float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.f;
  if (ImGui::Button(text("Save controls", "Enregistrer"), ImVec2(width, 44 * scale))) {
    saveFailed = path.empty() || !save();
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
    const bool active = chosen || (!preview && quickPressed[i]) || (!preview && i == 1 && fhFunSpeed() != 1.f);
    if (chosen) draw->AddCircle(center, r * 1.2f, color(255, 181, 71, 1.f), 64, 3.f);
    drawPill(draw, center, r, r * .66f, active, true, alpha);
    label(draw, quickLabel(i), center, r * .62f, active ? color(6, 20, 25, 1.f) : color(238, 247, 245, strong));
  }
}
constexpr ImGuiWindowFlags panelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoMove;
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
  else openMenu();
}

extern "C" void fhTouchDraw(void) {
  auto& io = ImGui::GetIO();
  const ImVec2 size = io.DisplaySize;
  const float unit = std::min(size.x, size.y);
  if (unit <= 0) return;
  const float scale = std::clamp(unit / 480.f, .75f, 3.f);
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
  if (fhTouchMenuOpen()) background->AddRectFilled(ImVec2(0, 0), size, IM_COL32(10, 17, 28, 255));
  else if (enabled) {
    drawControls(background, ImVec2(0, 0), size, false);
    drawQuick(background, ImVec2(0, 0), size, false);
  }
  if (showFps && !fhTouchMenuOpen()) {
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
    if (ImGui::BeginChild("Layout fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale))) {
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
    if (ImGui::BeginChild("Cheat fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale))) {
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
    ImGui::SetNextWindowSize(ImVec2(std::min(460 * scale, size.x * .94f), std::min(460 * scale, size.y * .94f)));
    ImGui::Begin("Fun settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Fun", "S'amuser"));
    if (ImGui::BeginChild("Fun fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale))) {
      const float gap = ImGui::GetStyle().ItemSpacing.x;
      const float half = (ImGui::GetContentRegionAvail().x - gap) / 2.f;
      const float quarter = (ImGui::GetContentRegionAvail().x - gap * 3) / 4.f;
      fun(text("Super jump", "Super saut"), FH_FUN_JUMP, half, scale);
      ImGui::SameLine();
      fun(text("Fast run", "Course rapide"), FH_FUN_RUN, half, scale);
      fun(text("One-hit kills", "Coups surpuissants"), FH_FUN_STRIKE, half, scale);
      ImGui::SameLine();
      fun(text("Speed button", "Bouton vitesse"), FH_FUN_SPEED, half, scale);
      ImGui::PushTextWrapPos(0.f);
      ImGui::TextDisabled("%s", text("Super jump and speed each add a button on screen.",
                                     "Super saut et vitesse ajoutent chacun un bouton à l'écran."));
      ImGui::PopTextWrapPos();
      ImGui::TextUnformatted(text("Time of day", "Heure du jour"));
      clockChoice(text("Normal", "Normale"), FH_CLOCK_NORMAL, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Morning", "Matin"), FH_CLOCK_MORNING, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Noon", "Soleil"), FH_CLOCK_NOON, quarter, scale);
      ImGui::SameLine();
      clockChoice(text("Night", "Nuit"), FH_CLOCK_NIGHT, quarter, scale);
      if (ImGui::Button(text("Teleport", "Téléportation"), ImVec2(half, 48 * scale))) {
        page = Page::Zones;
        confirmZone = -1;
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Settings", "Réglages"), ImVec2(half, 48 * scale))) page = Page::Main;
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen && page == Page::Zones) {
    ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(660 * scale, size.x * .94f), std::min(460 * scale, size.y * .94f)));
    ImGui::Begin("Teleport settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Teleport", "Téléportation"));
    if (ImGui::BeginChild("Zone fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale))) {
      const float third = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2) / 3.f;
      ImGui::PushTextWrapPos(0.f);
      ImGui::TextDisabled("%s", text("A zone lights up after you have walked there. Tap twice to leave.",
                                     "Une zone s'allume après y être passé à pied. Touche deux fois pour partir."));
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
        if (ImGui::Button(armed ? text("Go!", "C'est parti !") : fhZonesName(zone), ImVec2(third, 44 * scale))) {
          if (armed) {
            fhZonesRequest(zone);
            cancel();
          }
          confirmZone = armed ? -1 : zone;
        }
        if (armed) ImGui::PopStyleColor(3);
        ImGui::EndDisabled();
        ImGui::PopID();
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Back to fun", "Retour"), ImVec2(third, 44 * scale))) page = Page::Fun;
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
  } else if (menuOpen) {
    ImGui::SetNextWindowPos(ImVec2(size.x / 2, size.y / 2), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(440 * scale, size.x * .94f), std::min(460 * scale, size.y * .94f)));
    ImGui::Begin("Touch settings", nullptr, panelFlags);
    ImGui::TextUnformatted(text("Controls", "Commandes"));
    ImGui::SameLine();
    ImGui::TextDisabled("OpenGL ES");
    if (ImGui::BeginChild("Settings fields", ImVec2(0, -(saveFailed ? 90 : 60) * scale))) {
      const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.f;
      if (ImGui::Button(text("Edit controls", "Modifier les boutons"), ImVec2(half, 52 * scale))) {
        menuOpen = false;
        editing = true;
        if (!editableShown(selected)) selected = 0;
        release();
      }
      ImGui::SameLine();
      const float quarter = (half - ImGui::GetStyle().ItemSpacing.x) / 2.f;
      if (ImGui::Button(text("Cheats", "Triches"), ImVec2(quarter, 52 * scale))) {
        page = Page::Cheats;
        confirmAction = 0;
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Fun", "S'amuser"), ImVec2(quarter, 52 * scale))) page = Page::Fun;
      percentage(text("Opacity", "Opacité"), opacity, .1f, 1.f);
      percentage(text("Left stick sensitivity", "Sensibilité du joystick gauche"), sensitivity, .5f, 2.f);
      percentage(text("Deadzone", "Zone morte des joysticks"), deadzone, 0.f, .5f);
      if (ImGui::Button(text("Reset controls", "Réinitialiser"), ImVec2(half, 44 * scale))) {
        controls = fh::touch::defaults;
        menuControl = fh::touch::defaultMenu;
        quick = fh::touch::defaultQuick;
        opacity = .45f;
        deadzone = .15f;
        sensitivity = 1.f;
      }
      ImGui::SameLine();
      if (ImGui::Button(text("Launcher", "Launcher"), ImVec2(half, 44 * scale))) quitPrompt = true;
    }
    ImGui::EndChild();
    footer(scale);
    ImGui::End();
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
