// S4ep1-nx, Android: the FPS counter.
//
// The count comes from rex::graphics::GuestSwapCount(), which the command processor bumps on every swap the game
// makes. The figure is refreshed every half second, so it reads steadily.
//
// On PC and Switch the counter is RenutApp's (renut_engine/Fps.h). Android does not build profiler.cpp, which defined
// banjo_show_fps there, so the cvar is defined here: the port menu reads and writes it like on the other platforms.
#include "android/s4_fps_android.h"

#include <chrono>
#include <cstdint>
#include <cstdio>

#include <imgui.h>

#include <rex/cvar.h>
#include <rex/graphics/command_processor.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

REXCVAR_DEFINE_BOOL(banjo_show_fps, false, "Nuts&Bolts/Profiler",
                    "Show the guest's frames per second in the top-left corner (the port menu's FPS counter). Read at "
                    "start.");

namespace s4::fps {
namespace {

using Clock = std::chrono::steady_clock;

bool g_shown = false;  // UI thread only
uint64_t g_last_count = 0;
Clock::time_point g_last_time{};
double g_fps = 0.0;
bool g_have_sample = false;

class FpsDialog final : public rex::ui::ImGuiDialog {
 public:
  explicit FpsDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  // Dialogs retain themselves; this one lives as long as the app.
  void OnDraw(ImGuiIO& io) override {
    if (!g_shown) {
      g_have_sample = false;
      return;
    }
    const auto now = Clock::now();
    const uint64_t count = rex::graphics::GuestSwapCount();
    if (!g_have_sample) {
      g_have_sample = true;
      g_last_count = count;
      g_last_time = now;
    } else if (now - g_last_time >= std::chrono::milliseconds(500)) {
      const double seconds = std::chrono::duration<double>(now - g_last_time).count();
      g_fps = double(count - g_last_count) / seconds;
      g_last_count = count;
      g_last_time = now;
    }

    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.5f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.0f);
    if (ImGui::Begin("##s4fps", nullptr, flags)) {
      ImGui::Text("%.1f FPS", g_fps);
    }
    ImGui::End();
    ImGui::PopFont();
    (void)io;
  }
};

}  // namespace

void Register(rex::ui::ImGuiDrawer* drawer) {
  static bool registered = false;
  if (registered) return;
  registered = true;
  g_shown = REXCVAR_GET(banjo_show_fps);
  new FpsDialog(drawer);
}

void SetShown(bool on) { g_shown = on; }

}  // namespace s4::fps
