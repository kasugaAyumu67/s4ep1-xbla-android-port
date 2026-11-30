// S4ep1-nx, Android: the on-screen gamepad.
//
// Each finger is tracked by its pointer id from the moment it goes down, so the D-pad and the action button work
// together (multi-touch). The D-pad is digital, 8 directions: it sends the pad's D-pad bits and also a full-deflection
// left stick in the same direction, so both menus and movement take it. The action button is A.
//
// Pause: a short tap sends START (about 150 ms); holding it for 800 ms opens the port menu instead and sends nothing.
// While the port menu is open, touches go to its windows and the pad lets go of everything.
//
// Everything runs on the UI thread: the touch events, the dialog's draw and the SDL calls.
#include "android/s4_touch_pad.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include <SDL3/SDL.h>
#include <imgui.h>

#include <rex/logging.h>
#include <rex/ui/image_decode.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include "s4/s4_menu.h"
#include "s4_touch_pad_art.inc"

namespace s4::touch {
namespace {

using Clock = std::chrono::steady_clock;

constexpr int kButtonCount = 15;  // SDL_GamepadButton: SOUTH (0) .. DPAD_RIGHT (14)
constexpr int kAxisCount = 6;     // SDL_GamepadAxis: LEFTX (0) .. RIGHT_TRIGGER (5)
constexpr size_t kMaxPointers = 10;
// The virtual pad is attached a little after the first frame, once the SDL input driver is listening for it.
constexpr int kAttachDelayFrames = 120;
constexpr auto kTapMax = std::chrono::milliseconds(600);
constexpr auto kHoldMenu = std::chrono::milliseconds(800);
constexpr auto kStartPulse = std::chrono::milliseconds(150);

// The art's visible ring fills about 98% of its square, the pause box about 94%; the sizes below undo that.
constexpr float kRingFill = 0.98f;
constexpr float kPauseFill = 0.94f;
// The glossy knob's radius relative to the ring's.
constexpr float kKnobRatio = 0.72f;

struct Circle {
  float x, y, r;
};

struct Layout {
  float w = 0.0f;
  float h = 0.0f;
  Circle dpad{};    // the ring's outer radius
  Circle action{};  // the action button's ring
  Circle pause{};   // the box's half size
};

// Fractions of the screen, measured on the reference layout (2772 x 1280).
Layout MakeLayout(float w, float h) {
  Layout L;
  L.w = w;
  L.h = h;
  L.dpad = {0.0974f * w, 0.792f * h, 0.1227f * h};
  L.action = {0.890f * w, 0.802f * h, 0.122f * h};
  L.pause = {0.940f * w, 0.104f * h, 0.047f * h};
  return L;
}

bool Inside(const Circle& c, float x, float y, float scale = 1.0f) {
  const float dx = x - c.x;
  const float dy = y - c.y;
  const float r = c.r * scale;
  return dx * dx + dy * dy <= r * r;
}

enum class Area : uint8_t { kNone, kDpad, kAction, kPause };

Area HitTest(const Layout& L, float x, float y) {
  if (Inside(L.dpad, x, y)) return Area::kDpad;
  if (Inside(L.action, x, y)) return Area::kAction;
  if (Inside(L.pause, x, y, 1.25f)) return Area::kPause;
  return Area::kNone;
}

struct Dir {
  bool up = false;
  bool down = false;
  bool left = false;
  bool right = false;
};

// Which of the eight directions the finger is in. The centre has a dead zone; the diagonals are the overlap of two.
Dir DpadDir(const Circle& c, float x, float y) {
  Dir d;
  float dx = x - c.x;
  float dy = y - c.y;
  const float len = std::sqrt(dx * dx + dy * dy);
  if (len < c.r * 0.22f) return d;
  dx /= len;
  dy /= len;
  d.right = dx > 0.38f;
  d.left = dx < -0.38f;
  d.down = dy > 0.38f;  // screen y grows downward, as SDL's axes do
  d.up = dy < -0.38f;
  return d;
}

struct Pointer {
  uint32_t id = 0;
  Area area = Area::kNone;
  float x = 0.0f;
  float y = 0.0f;
  Clock::time_point down{};
  bool long_fired = false;  // the pause button held long enough: the port menu opened
};

int16_t ToAxis(float v) {
  return static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 32767.0f);
}

constexpr uint32_t kDpadBits = (1u << SDL_GAMEPAD_BUTTON_DPAD_UP) | (1u << SDL_GAMEPAD_BUTTON_DPAD_DOWN) |
                               (1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT) | (1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT);

// UI thread only.
SDL_Joystick* g_joystick = nullptr;
bool g_attach_failed = false;
int g_frames = 0;
std::vector<Pointer> g_pointers;
uint32_t g_sent_buttons = 0;
int16_t g_sent_lx = 0;
int16_t g_sent_ly = 0;
Clock::time_point g_pulse_until{};
rex::ui::ImmediateDrawer* g_immediate = nullptr;

void NoopUpdate(void*) {}

bool EnsureAttached() {
  if (g_joystick) return true;
  if (g_attach_failed) return false;
  SDL_InitSubSystem(SDL_INIT_GAMEPAD);

  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.naxes = kAxisCount;
  desc.nbuttons = kButtonCount;
  desc.button_mask = (1u << kButtonCount) - 1u;
  desc.axis_mask = (1u << kAxisCount) - 1u;
  desc.name = "Sonic 4 touch pad";
  desc.Update = NoopUpdate;

  const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
  if (id == 0) {
    REXLOG_ERROR("[touch] SDL_AttachVirtualJoystick failed: {}", SDL_GetError());
    g_attach_failed = true;
    return false;
  }
  g_joystick = SDL_OpenJoystick(id);
  if (!g_joystick) {
    REXLOG_ERROR("[touch] SDL_OpenJoystick({}) failed: {}", id, SDL_GetError());
    g_attach_failed = true;
    return false;
  }
  REXLOG_INFO("[touch] virtual gamepad attached (joystick id {})", id);
  return true;
}

// What the pointers ask of the pad right now. Nothing while the port menu is up.
void ComputeOutput(const Layout& L, Clock::time_point now, uint32_t& buttons, int16_t& lx, int16_t& ly) {
  buttons = 0;
  lx = 0;
  ly = 0;
  if (s4::MenuOpen()) return;
  if (now < g_pulse_until) buttons |= 1u << SDL_GAMEPAD_BUTTON_START;
  for (const Pointer& p : g_pointers) {
    if (p.area == Area::kAction) {
      buttons |= 1u << SDL_GAMEPAD_BUTTON_SOUTH;
    } else if (p.area == Area::kDpad) {
      const Dir d = DpadDir(L.dpad, p.x, p.y);
      if (d.up) buttons |= 1u << SDL_GAMEPAD_BUTTON_DPAD_UP;
      if (d.down) buttons |= 1u << SDL_GAMEPAD_BUTTON_DPAD_DOWN;
      if (d.left) buttons |= 1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT;
      if (d.right) buttons |= 1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
      float fx = (d.right ? 1.0f : 0.0f) - (d.left ? 1.0f : 0.0f);
      float fy = (d.down ? 1.0f : 0.0f) - (d.up ? 1.0f : 0.0f);
      if (fx != 0.0f && fy != 0.0f) {
        fx *= 0.7071f;
        fy *= 0.7071f;
      }
      lx = ToAxis(fx);
      ly = ToAxis(fy);
    }
  }
}

// Pushes only what changed since the last call.
void Sync(const Layout& L, Clock::time_point now) {
  if (L.w <= 0.0f || L.h <= 0.0f) return;
  uint32_t buttons = 0;
  int16_t lx = 0;
  int16_t ly = 0;
  ComputeOutput(L, now, buttons, lx, ly);
  if (buttons == g_sent_buttons && lx == g_sent_lx && ly == g_sent_ly) return;
  REXLOG_INFO("[pad] botones 0x{:04x} stick {},{} dedos {} menu {}", buttons, lx, ly, g_pointers.size(),
              s4::MenuOpen());
  if (!EnsureAttached()) return;

  for (int i = 0; i < kButtonCount; ++i) {
    const uint32_t bit = 1u << i;
    if ((buttons & bit) != (g_sent_buttons & bit)) {
      SDL_SetJoystickVirtualButton(g_joystick, i, (buttons & bit) != 0);
    }
  }
  g_sent_buttons = buttons;
  if (lx != g_sent_lx) {
    SDL_SetJoystickVirtualAxis(g_joystick, SDL_GAMEPAD_AXIS_LEFTX, lx);
    g_sent_lx = lx;
  }
  if (ly != g_sent_ly) {
    SDL_SetJoystickVirtualAxis(g_joystick, SDL_GAMEPAD_AXIS_LEFTY, ly);
    g_sent_ly = ly;
  }
}

// Holding the pause button opens the port menu, once.
void CheckHold(Clock::time_point now) {
  for (Pointer& p : g_pointers) {
    if (p.area == Area::kPause && !p.long_fired && now - p.down >= kHoldMenu) {
      p.long_fired = true;
      REXLOG_INFO("[pad] pausa mantenida: menu del puerto");
      s4::ToggleMenu();
    }
  }
}

std::unique_ptr<rex::ui::ImmediateTexture> MakeTexture(const unsigned char* data, unsigned int size) {
  int w = 0;
  int h = 0;
  std::vector<uint8_t> rgba = rex::ui::DecodeImageRGBA(data, size, w, h);
  if (rgba.empty() || w <= 0 || h <= 0) return nullptr;
  return g_immediate->CreateTexture(uint32_t(w), uint32_t(h), rex::ui::ImmediateTextureFilter::kLinear, false,
                                    rgba.data());
}

struct Art {
  bool tried = false;
  bool ready = false;
  std::unique_ptr<rex::ui::ImmediateTexture> dpad_ring, action_ring, yellow_ring, knob, pause;
};

// Leaked on purpose: the textures must not outlive the drawer, and the app ends with the process.
Art& art() {
  static Art* a = new Art();
  return *a;
}

void EnsureArt() {
  Art& a = art();
  if (a.tried || !g_immediate) return;
  a.tried = true;
  a.dpad_ring = MakeTexture(kPadArt_dpad_ring, kPadArt_dpad_ring_size);
  a.action_ring = MakeTexture(kPadArt_action_ring, kPadArt_action_ring_size);
  a.yellow_ring = MakeTexture(kPadArt_yellow_ring, kPadArt_yellow_ring_size);
  a.knob = MakeTexture(kPadArt_knob, kPadArt_knob_size);
  a.pause = MakeTexture(kPadArt_pause, kPadArt_pause_size);
  a.ready = a.dpad_ring && a.action_ring && a.yellow_ring && a.knob && a.pause;
  if (!a.ready) REXLOG_WARN("[touch] pad art did not decode; drawing plain shapes");
}

void Quad(ImDrawList* dl, const rex::ui::ImmediateTexture* tex, float cx, float cy, float half) {
  dl->AddImage(reinterpret_cast<ImTextureID>(tex), ImVec2(cx - half, cy - half), ImVec2(cx + half, cy + half));
}

void DrawArt(ImDrawList* dl, const Layout& L) {
  const Art& a = art();
  const bool dpad_held = (g_sent_buttons & kDpadBits) != 0;
  const bool action_held = (g_sent_buttons & (1u << SDL_GAMEPAD_BUTTON_SOUTH)) != 0;

  // D-pad: the ring, the yellow one while a direction is held, and the knob leaning that way.
  const float ring_half = L.dpad.r / kRingFill;
  Quad(dl, a.dpad_ring.get(), L.dpad.x, L.dpad.y, ring_half);
  if (dpad_held) Quad(dl, a.yellow_ring.get(), L.dpad.x, L.dpad.y, ring_half);
  const float knob_x = L.dpad.x + (g_sent_lx / 32767.0f) * 0.22f * L.dpad.r;
  const float knob_y = L.dpad.y + (g_sent_ly / 32767.0f) * 0.22f * L.dpad.r;
  Quad(dl, a.knob.get(), knob_x, knob_y, kKnobRatio * L.dpad.r / kRingFill);

  // Action button.
  const float action_half = L.action.r / kRingFill;
  Quad(dl, a.action_ring.get(), L.action.x, L.action.y, action_half);
  if (action_held) Quad(dl, a.yellow_ring.get(), L.action.x, L.action.y, action_half);
  Quad(dl, a.knob.get(), L.action.x, L.action.y, kKnobRatio * L.action.r / kRingFill);

  // Pause.
  Quad(dl, a.pause.get(), L.pause.x, L.pause.y, L.pause.r / kPauseFill);
}

void DrawPlain(ImDrawList* dl, const Layout& L) {
  const ImU32 fill = IM_COL32(255, 255, 255, 40);
  const ImU32 fill_on = IM_COL32(255, 255, 255, 120);
  const ImU32 edge = IM_COL32(255, 255, 255, 150);
  const bool dpad_held = (g_sent_buttons & kDpadBits) != 0;
  const bool action_held = (g_sent_buttons & (1u << SDL_GAMEPAD_BUTTON_SOUTH)) != 0;
  dl->AddCircleFilled(ImVec2(L.dpad.x, L.dpad.y), L.dpad.r, dpad_held ? fill_on : fill, 64);
  dl->AddCircle(ImVec2(L.dpad.x, L.dpad.y), L.dpad.r, edge, 64, 3.0f);
  dl->AddCircleFilled(ImVec2(L.action.x, L.action.y), L.action.r, action_held ? fill_on : fill, 64);
  dl->AddCircle(ImVec2(L.action.x, L.action.y), L.action.r, edge, 64, 3.0f);
  dl->AddRect(ImVec2(L.pause.x - L.pause.r, L.pause.y - L.pause.r), ImVec2(L.pause.x + L.pause.r, L.pause.y + L.pause.r),
              edge, 4.0f, 0, 2.0f);
}

class TouchListener final : public rex::ui::WindowInputListener {
 public:
  explicit TouchListener(rex::ui::Window* window) : window_(window) {}

  void OnTouchEvent(rex::ui::TouchEvent& e) override {
    const auto now = Clock::now();
    const Layout L = MakeLayout(float(window_->GetActualPhysicalWidth()), float(window_->GetActualPhysicalHeight()));
    if (L.w <= 0.0f || L.h <= 0.0f) return;

    if (s4::MenuOpen()) {
      // The menu is up: its windows get the touches, and the pad lets go of whatever it held.
      g_pointers.clear();
      Sync(L, now);
      return;
    }

    const uint32_t id = e.pointer_id();
    const float x = e.x();
    const float y = e.y();
    const rex::ui::TouchEvent::Action action = e.action();
    switch (action) {
      case rex::ui::TouchEvent::Action::kDown: {
        const Area area = HitTest(L, x, y);
        REXLOG_INFO("[pad] baja id {} zona {} en {:.0f},{:.0f} (pantalla {:.0f}x{:.0f})", id,
                    static_cast<int>(area), x, y, L.w, L.h);
        if (area != Area::kNone && g_pointers.size() < kMaxPointers) {
          Pointer p;
          p.id = id;
          p.area = area;
          p.x = x;
          p.y = y;
          p.down = now;
          g_pointers.push_back(p);
        }
        break;
      }
      case rex::ui::TouchEvent::Action::kMove:
        for (Pointer& p : g_pointers) {
          if (p.id == id) {
            p.x = x;
            p.y = y;
          }
        }
        break;
      case rex::ui::TouchEvent::Action::kUp:
      case rex::ui::TouchEvent::Action::kCancel: {
        auto it = std::find_if(g_pointers.begin(), g_pointers.end(), [id](const Pointer& p) { return p.id == id; });
        if (it != g_pointers.end()) {
          const bool quick_tap = action == rex::ui::TouchEvent::Action::kUp && now - it->down < kTapMax;
          if (it->area == Area::kPause && !it->long_fired && quick_tap) {
            g_pulse_until = now + kStartPulse;
            REXLOG_INFO("[pad] pausa: START (toque corto)");
          }
          g_pointers.erase(it);
        }
        break;
      }
    }
    Sync(L, now);
  }

 private:
  rex::ui::Window* window_;
};

class PadDialog final : public rex::ui::ImGuiDialog {
 public:
  explicit PadDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  // Dialogs retain themselves; this one lives as long as the app.
  void OnDraw(ImGuiIO& io) override {
    if (++g_frames < kAttachDelayFrames) return;
    const Layout L = MakeLayout(io.DisplaySize.x, io.DisplaySize.y);
    if (L.w <= 0.0f || L.h <= 0.0f) return;
    const auto now = Clock::now();
    CheckHold(now);
    Sync(L, now);  // also lets go of the pad while the port menu is up
    if (s4::MenuOpen()) return;

    EnsureArt();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (art().ready) {
      DrawArt(dl, L);
    } else {
      DrawPlain(dl, L);
    }
  }
};

}  // namespace

void Register(rex::ui::Window* window, rex::ui::ImGuiDrawer* drawer, rex::ui::ImmediateDrawer* immediate) {
  static bool registered = false;
  if (registered) return;
  registered = true;
  g_immediate = immediate;
  // Both live as long as the app.
  auto* listener = new TouchListener(window);
  window->AddInputListener(listener, 0);
  new PadDialog(drawer);
}

}  // namespace s4::touch
