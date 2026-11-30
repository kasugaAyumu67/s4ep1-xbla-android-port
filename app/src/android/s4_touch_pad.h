// S4ep1-nx, Android: the on-screen gamepad (s4_touch_pad.cpp).
//
// Layout as in the reference art: a D-pad ring bottom left, one action button (A) bottom right, and the pause button
// top right. Tapping pause sends START (so the title screen starts and the menus confirm). Holding it opens the port
// menu. The touches drive a virtual SDL gamepad, which the SDL input driver reads like a real pad.
#pragma once

namespace rex::ui {
class ImGuiDrawer;
class ImmediateDrawer;
class Window;
}  // namespace rex::ui

namespace s4::touch {
// Call once from the app's OnCreateDialogs (UI thread), after the window exists. immediate may be null; then the pad is
// drawn with plain shapes instead of the art.
void Register(rex::ui::Window* window, rex::ui::ImGuiDrawer* drawer, rex::ui::ImmediateDrawer* immediate);
}  // namespace s4::touch
