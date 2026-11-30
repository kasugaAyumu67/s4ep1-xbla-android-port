// Android entry point of the game library (libs4ep1.so).
// SDLActivity (SDL3) loads the library and calls SDL_main. SDL_main.h maps main() to SDL_main here.
// The game runs in the SDK's windowed app loop (sdk/src/ui/windowed_app_main_sdl.cpp).
#include <SDL3/SDL_main.h>

namespace rex::ui {
int RunWindowedAppMain(int argc, char** argv);
}  // namespace rex::ui

int main(int argc, char* argv[]) {
  return rex::ui::RunWindowedAppMain(argc, argv);
}
