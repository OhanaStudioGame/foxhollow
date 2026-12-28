#include <borealis/presentation.hpp>
#include <SDL3/SDL_hints.h>
#include <aurora/imgui.h>
#include <cstddef>

extern "C" const unsigned char gFoxhollowSplashFont[];
extern "C" const size_t gFoxhollowSplashFontSize;

extern "C" void fhAndroidInit(void) {
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
  borealis::presentation::set_preferred_frame_rate(60.0f);
  auto& io = ImGui::GetIO();
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  io.FontDefault = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(gFoxhollowSplashFont),
                                                  static_cast<int>(gFoxhollowSplashFontSize), 52.f, &config);
}
