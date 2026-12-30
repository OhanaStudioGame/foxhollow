#include "foxhollow_touch.h"
#include "foxhollow_cheats.h"
#include "foxhollow_zones.h"
#include "foxhollow_progress.h"
#include "foxhollow_photo.h"
#include "foxhollow_quicksave.h"
#include "foxhollow_settings.h"
#include "comfort_stubs.h"
#include "foxhollow_cutscene.h"
#include "foxhollow_quit.h"
#include "../port/src/foxhollow_touch_model.hpp"
#include "../extern/aurora/lib/input/imgui_input.hpp"
#include <imgui_internal.h>
#include <nlohmann/json.hpp>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>

namespace {
std::unordered_map<ImGuiID, ImRect> rectangles;
std::unordered_map<std::string, ImRect> items;
aurora::imgui::TouchPointer pointer;
int currentSlot = 0;
int clears = 0;
bool routed = false;
}
namespace aurora::imgui { void process_event(const SDL_Event&) noexcept {} }
extern "C" {
Uint64 SDL_GetTicksNS(void) { static Uint64 tick = 0; return ++tick; }
int16_t gObjSeqSlotSeqIdTable[0x58]{};
int8_t gObjSeqSlotResults[0x58]{};
int8_t gObjSeqSlotPrevResults[0x58]{};
int getCurSeqNo(void) { return currentSlot; }
int fhMovieCanSkip(void) { return 0; }
void PADClearVirtualStatus(uint32_t port) { assert(port == 0); ++clears; }
}
void ImGuiTestEngineHook_ItemAdd(ImGuiContext*, ImGuiID id, const ImRect& bb, const ImGuiLastItemData*) {
  rectangles[id] = bb;
}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID id, const char* label, ImGuiItemStatusFlags) {
  if (rectangles.contains(id)) items[label] = rectangles.at(id);
}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) { return ""; }

namespace {
void frame() {
  for (int pass = 0; pass < 8; ++pass) {
    items.clear();
    rectangles.clear();
    aurora::input::reconcile();
    ImGui::NewFrame();
    fhTouchDraw();
    ImGui::Render();
    if (ImGui::GetCurrentContext()->InputEventsQueue.empty()) return;
  }
  assert(false);
}
ImVec2 center(const char* name) {
  assert(items.contains(name));
  return items.at(name).GetCenter();
}
bool touch(Uint32 type, ImVec2 pos, SDL_FingerID finger = 42, SDL_TouchID device = 1) {
  SDL_Event event{};
  event.type = type;
  event.tfinger.touchID = device;
  event.tfinger.fingerID = finger;
  if (!routed) return pointer.handle(event, pos);
  using namespace aurora::input;
  using Phase = InputEvent::PointerChanged::Phase;
  Phase phase = Phase::Move;
  if (type == SDL_EVENT_FINGER_DOWN) phase = Phase::Down;
  if (type == SDL_EVENT_FINGER_UP) phase = Phase::Up;
  if (type == SDL_EVENT_FINGER_CANCELED) phase = Phase::Cancel;
  InputEvent input;
  input.source = touch_source();
  input.payload = InputEvent::PointerChanged{.pointer = static_cast<uint64_t>(finger), .phase = phase,
                                            .position = {pos.x, pos.y}};
  detail::dispatch(input, &event);
  return true;
}
void click(const char* name) {
  ImVec2 pos = center(name);
  assert(touch(SDL_EVENT_FINGER_DOWN, pos)); frame();
  if (routed) for (int i = 0; i < 5; ++i) frame();
  assert(touch(SDL_EVENT_FINGER_UP, pos)); frame(); frame();
}
void edit() {
  click("Menu"); assert(fhTouchMenuOpen());
  click("Controls"); click("Edit controls");
  assert(ImGui::FindWindowByName("Control layout")->LastFrameActive == ImGui::GetFrameCount());
}
void dragA() {
  const auto canvas = items.at("##layout");
  const auto size = canvas.GetSize();
  const auto& a = fh::touch::defaults[2];
  ImVec2 from(canvas.Min.x + a.x * size.x, canvas.Min.y + a.y * size.y);
  ImVec2 to(from.x - size.x * .08f, from.y - size.y * .08f);
  assert(touch(SDL_EVENT_FINGER_DOWN, from)); frame();
  assert(touch(SDL_EVENT_FINGER_MOTION, to)); frame();
  assert(touch(SDL_EVENT_FINGER_UP, to)); frame(); frame();
}
void dragMenu() {
  const auto canvas = items.at("##layout");
  const auto size = canvas.GetSize();
  const auto& menu = fh::touch::defaultMenu;
  ImVec2 from(canvas.Min.x + menu.x * size.x, canvas.Min.y + menu.y * size.y);
  ImVec2 to(from.x - size.x * .12f, from.y - size.y * .12f);
  assert(touch(SDL_EVENT_FINGER_DOWN, from)); frame();
  assert(touch(SDL_EVENT_FINGER_MOTION, to)); frame();
  assert(touch(SDL_EVENT_FINGER_UP, to)); frame(); frame();
}
nlohmann::json load(const std::filesystem::path& path) {
  std::ifstream file(path / "touch.json");
  return nlohmann::json::parse(file);
}
}

int main(int argc, char**) {
  ImGui::CreateContext();
  ImGui::GetCurrentContext()->TestEngineHookItems = true;
  auto& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.LogFilename = nullptr;
  io.DisplaySize = ImVec2(960, 540);
  io.DeltaTime = 1.f / 60;
  unsigned char* pixels;
  int width, height;
  io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
  char directory[] = "/tmp/foxhollow-touch-XXXXXX";
  assert(mkdtemp(directory));
  const std::filesystem::path path(directory);
  setenv("FOXHOLLOW_TOUCH", "1", 1);
  setenv("FOXHOLLOW_TOUCH_EDITOR", "0", 1);
  fhTouchInit(directory);
  frame(); frame();

  ImVec2 pos = center("Menu");
  assert(!touch(SDL_EVENT_FINGER_MOTION, pos));
  assert(touch(SDL_EVENT_FINGER_DOWN, pos)); frame();
  assert(io.MouseDown[0] && io.MouseSource == ImGuiMouseSource_TouchScreen);
  assert(!touch(SDL_EVENT_FINGER_DOWN, ImVec2(10, 10), 43));
  assert(!touch(SDL_EVENT_FINGER_UP, ImVec2(10, 10), 43));
  assert(!touch(SDL_EVENT_FINGER_UP, pos, 42, 2)); frame();
  assert(io.MouseDown[0] && !fhTouchMenuOpen());
  assert(touch(SDL_EVENT_FINGER_CANCELED, pos)); frame(); frame();
  assert(!io.MouseDown[0] && !fhTouchMenuOpen());
  assert(!touch(SDL_EVENT_FINGER_UP, pos));
  assert(touch(SDL_EVENT_FINGER_DOWN, pos)); frame();
  pointer.reset(); frame(); frame();
  assert(!io.MouseDown[0] && !fhTouchMenuOpen());

  assert(touch(SDL_EVENT_FINGER_DOWN, pos));
  pointer.reset(); frame(); frame();
  assert(!io.MouseDown[0] && !fhTouchMenuOpen());

  routed = argc > 1;
  if (routed) {
    using namespace aurora::input;
    detail::reset();
    auto layer = register_layer({.label = "aurora.imgui", .priority = kImGuiLayerPriority,
                                 .onEvent = aurora::imgui::input_layer_event,
                                 .capturesSource = aurora::imgui::input_layer_captures,
                                 .userdata = &pointer});
    assert(layer != kInvalidLayerId);
    pos = center("Menu");
    assert(touch(SDL_EVENT_FINGER_DOWN, pos)); frame(); frame();
    assert(io.MouseDown[0] && !fhTouchMenuOpen());
    detail::focus_lost(); frame(); frame();
    assert(!io.MouseDown[0] && !fhTouchMenuOpen());
    touch(SDL_EVENT_FINGER_UP, pos); frame();
    assert(touch(SDL_EVENT_FINGER_DOWN, ImVec2(30, 200), 70)); frame(); frame();
    assert(io.MouseDown[0] && !io.WantCaptureMouse);
    click("Menu"); assert(fhTouchMenuOpen());
    touch(SDL_EVENT_FINGER_MOTION, ImVec2(50, 200), 70); frame();
    touch(SDL_EVENT_FINGER_UP, ImVec2(50, 200), 70); frame();
    click("Cancel"); assert(!fhTouchMenuOpen());
  }
  for (ImVec2 size : {ImVec2(640, 480), ImVec2(800, 480), ImVec2(2400, 1080), ImVec2(960, 540)}) {
    io.DisplaySize = size; frame(); frame(); frame();
    click("Menu");
    assert(fhTouchMenuOpen());
    for (const char* label : {"Quick save", "Launcher", "Save controls", "Cancel"}) {
      auto rect = items.at(label);
      assert(rect.Min.x >= 0 && rect.Min.y >= 0 && rect.Max.x <= size.x && rect.Max.y <= size.y);
      assert(rect.GetHeight() >= 40 * std::clamp(std::min(size.x, size.y) / 480.f, .75f, 3.f));
    }
    assert(items.at("Launcher").Max.y < items.at("Cancel").Min.y);
    for (const char* name : {"Camera and picture", "Motion", "Controls", "Gamepad", "Progress"}) {
      click(name);
      assert(items.at("Back").Max.y < items.at("Cancel").Min.y);
      click("Back");
    }
    click("Controls"); click("Edit controls");
    for (const char* label : {"Save controls", "Cancel"}) {
      auto rect = items.at(label);
      assert(rect.Min.x >= 0 && rect.Min.y >= 0 && rect.Max.x <= size.x && rect.Max.y <= size.y);
    }
    click("Cancel");
  }
  click("Menu"); click("Cheats"); click("Infinite health: off");
  assert(fhCheatsGet() == FH_CHEAT_HEALTH);
  click("Cancel");
  assert(fhCheatsGet() == 0 && !fhTouchMenuOpen());
  edit();
  dragA();
  click("Cancel");
  assert(!fhTouchMenuOpen() && !std::filesystem::exists(path / "touch.json"));
  edit();
  click("Save controls");
  auto initial = load(path);
  assert(std::abs(initial["controls"][2][0].get<float>() - fh::touch::defaults[2].x) < .001f);
  edit(); dragA(); click("Save controls");
  assert(!fhTouchMenuOpen());
  auto changed = load(path);
  assert(changed["controls"].size() == 14);
  assert(changed["sensitivity"].get<float>() == 1.f);
  assert(changed["controls"][2][0].get<float>() < fh::touch::defaults[2].x - .04f);
  assert(!std::filesystem::exists(path / "touch.json.tmp"));
  click("Menu"); click("Controls"); click("Reset controls"); click("Cancel");
  assert(load(path) == changed);
  click("Menu"); click("Save controls");
  assert(load(path) == changed);

  click("Menu"); click("Cheats"); click("Infinite magic: off"); click("Unlimited items: off"); click("Save controls");
  assert(load(path)["cheats"].get<int>() == (FH_CHEAT_MAGIC | FH_CHEAT_ITEMS));
  fhCheatsSet(0); fhTouchInit(directory); frame(); frame();
  assert(fhCheatsGet() == (FH_CHEAT_MAGIC | FH_CHEAT_ITEMS));
  click("Menu"); click("Cheats"); click("Infinite magic: on"); click("Unlimited items: on"); click("Settings"); click("Save controls");
  assert(fhCheatsGet() == 0);
  click("Menu"); click("Cheats"); click("Max everything");
  assert(!fhCheatsTakeRequest());
  click("Unlock everything");
  assert(!fhCheatsTakeRequest());
  click("Confirm: no undo");
  assert(fhCheatsTakeRequest() == FH_CHEAT_UNLOCK);
  click("Max everything"); click("Confirm: no undo");
  assert(fhCheatsTakeRequest() == FH_CHEAT_FILL);
  click("Cancel");
  click("Menu"); click("Fun"); click("Super jump: off"); click("Speed button: off"); click("Night");
  assert(fhFunGet() == (FH_FUN_JUMP | FH_FUN_SPEED) && fhFunGetClock() == FH_CLOCK_NIGHT);
  click("Cancel");
  assert(fhFunGet() == 0 && fhFunGetClock() == FH_CLOCK_NORMAL);
  for (ImVec2 size : {ImVec2(640, 480), ImVec2(2400, 1080), ImVec2(960, 540)}) {
    io.DisplaySize = size; frame(); frame(); frame();
    click("Menu"); click("Fun");
    for (const char* label : {"Teleport", "Settings", "Cancel"}) {
      auto rect = items.at(label);
      assert(rect.Min.y >= 0 && rect.Max.y <= items.at("Save controls").Max.y);
    }
    assert(items.at("Teleport").Max.y < items.at("Cancel").Min.y);
    click("Teleport");
    assert(items.at("Back to fun").Max.y < items.at("Cancel").Min.y);
    click("Back to fun"); click("Settings"); click("Cancel");
  }
  click("Menu"); click("Camera and picture"); click("Show FPS: off"); click("Full screen"); click("2x");
  assert(fhSettingsGet(FH_SET_FPS) == 1 && fhSettingsGet(FH_SET_ASPECT) == 2 && stubWide == 1);
  click("Cancel");
  assert(fhSettingsGet(FH_SET_FPS) == 0 && fhSettingsGet(FH_SET_ASPECT) == 0 && stubWide == 0);
  assert(!std::filesystem::exists(path / "game-settings.txt"));
  click("Menu"); click("Camera and picture"); click("Invert left/right: off"); click("16:9"); click("Save controls");
  assert(std::filesystem::exists(path / "game-settings.txt"));
  click("Menu"); click("Motion"); click("Strong"); click("Gyro aiming: on"); click("Save controls");
  stubRumble = 0;
  fhTouchInit(directory); frame(); frame();
  assert(stubRumble == 3 && stubGyro == 0);
  assert(fhSettingsGet(FH_SET_INVERT_X) == 1 && fhSettingsGet(FH_SET_ASPECT) == 1 && fhSettingsGet(FH_SET_FPS) == 0);
  fhQuickTrack(0);
  click("Menu"); click("Quick load");
  assert(!items.contains("Confirm load"));
  click("Quick save");
  assert(!fhTouchMenuOpen() && fhQuickTake() == FH_QUICK_SAVE);
  assert(fhQuickWrite("abcd", 4));
  click("Menu"); click("Quick load");
  assert(fhQuickTake() == FH_QUICK_NONE);
  click("Confirm load");
  assert(!fhTouchMenuOpen() && fhQuickTake() == FH_QUICK_LOAD);
  click("Menu"); click("All saves");
  assert(items.at("Back").Max.y < items.at("Cancel").Min.y);
  click("Cancel");
  fhProgressSetReady(1);
  click("Menu"); click("Progress"); click("To a cell");
  assert(fhProgressTakeSeek() == -1);
  click("Go!");
  assert(!fhTouchMenuOpen() && fhProgressTakeSeek() == FH_FIND_CELL);
  click("Menu"); click("Fun"); click("Giant"); click("Cancel");
  assert(fhFunGetSize() == FH_SIZE_NORMAL);
  click("Menu"); click("Fun"); click("Photo mode");
  assert(!fhTouchMenuOpen() && fhPhotoTake());
  click("Menu"); click("Progress"); click("Item finder: off"); click("Save controls");
  fhRadarEnable(0); fhTouchInit(directory); frame(); frame();
  assert(fhRadarEnabled());
  click("Menu"); click("Progress"); click("Item finder: on"); click("Save controls");
  assert(!fhRadarEnabled());
  stubPad = 1;
  click("Menu"); click("Gamepad"); click("Jump : R1##pad8");
  assert(stubListen == FH_PAD_JUMP);
  stubBindings[FH_PAD_JUMP] = 3;
  click("Cancel");
  assert(stubBindings[FH_PAD_JUMP] == 9 && stubListen == -1);
  stubBindings[FH_PAD_SAVE] = 7;
  click("Menu"); click("Save controls");
  stubBindings[FH_PAD_SAVE] = -1;
  fhTouchInit(directory); frame(); frame();
  assert(stubBindings[FH_PAD_SAVE] == 7);
  stubPad = 0;
  FhZonePoint point{1, 2, 3, 0, 0, {}};
  fhZonesTrack(0, 0);
  fhZonesVisit(0, &point);
  click("Menu"); click("Fun"); click("Teleport"); click("Cape Claw");
  assert(!items.contains("Go!"));
  assert(items.at("Open every zone: off").Max.y < items.at("Cancel").Min.y);
  fhZonesSetArrival(8, 1, &point);
  click("Open every zone: off"); click("Cape Claw");
  assert(items.contains("Go!"));
  click("ThornTail Hollow");
  assert(fhZonesTake() == -1);
  click("Go!");
  assert(fhZonesTake() == 0 && !fhTouchMenuOpen());
  click("Menu"); click("Fun"); click("Fast run: off"); click("One-hit kills: off"); click("Morning"); click("Save controls");
  fhFunSet(0); fhFunSetClock(0); fhTouchInit(directory); frame(); frame();
  assert(fhFunGet() == (FH_FUN_RUN | FH_FUN_STRIKE | FH_FUN_ZONES) && fhFunGetClock() == FH_CLOCK_MORNING);
  const auto originalMenu = center("Menu");
  edit(); dragMenu(); click("Cancel");
  assert(std::abs(center("Menu").x - originalMenu.x) < 1.f);
  assert(std::abs(center("Menu").y - originalMenu.y) < 1.f);
  edit(); dragMenu(); click("Save controls");
  auto moved = load(path);
  assert(moved["menu"][0].get<float>() < fh::touch::defaultMenu.x - .08f);
  assert(moved["menu"][1].get<float>() < fh::touch::defaultMenu.y - .08f);
  const auto movedCenter = center("Menu");
  fhTouchInit(directory); frame(); frame();
  assert(std::abs(center("Menu").x - movedCenter.x) < 1.f);
  assert(std::abs(center("Menu").y - movedCenter.y) < 1.f);
  click("Menu"); assert(fhTouchMenuOpen()); click("Cancel");
  auto legacy = moved;
  legacy.erase("menu");
  legacy.erase("quick");
  legacy.erase("fun");
  legacy.erase("clock");
  { std::ofstream file(path / "touch.json"); file << legacy.dump(); }
  fhTouchInit(directory); frame(); frame();
  assert(std::abs(center("Menu").x - originalMenu.x) < 1.f);
  assert(std::abs(center("Menu").y - originalMenu.y) < 1.f);

  currentSlot = 7;
  gObjSeqSlotSeqIdTable[7] = 123;
  frame(); frame();
  assert(!items.contains("Skip scene"));
  assert(!fhSequenceSkipRequested(7, 123));
  assert(!fhTouchMenuOpen() && gObjSeqSlotResults[7] == 0);
  frame(); assert(!items.contains("Skip scene"));
  currentSlot = 0;

  fhTouchInit((path / "missing").c_str());
  click("Menu"); click("Save controls");
  assert(fhTouchMenuOpen());
  click("Cancel"); assert(!fhTouchMenuOpen());

  setenv("FOXHOLLOW_TOUCH", "0", 1);
  fhTouchInit(directory);
  frame(); frame();
  click("Menu"); click("Controls"); click("Edit controls");
  assert(fhTouchMenuOpen());
  click("Cancel"); assert(!fhTouchMenuOpen());
  click("Menu"); click("Launcher"); click("Back");
  assert(fhTouchMenuOpen() && !fhQuitRequested());
  click("Launcher"); click("Exit game");
  assert(!fhTouchMenuOpen() && fhQuitRequested());
  assert(clears > 0);
  ImGui::DestroyContext();
  std::filesystem::remove_all(path);
}
