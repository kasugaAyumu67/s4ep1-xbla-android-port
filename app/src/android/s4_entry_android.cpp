// Android entry point of the game library (libs4ep1.so).
// SDLActivity (SDL3) loads the library and calls SDL_main. SDL_main.h maps main() to SDL_main here.
// The game runs in the SDK's windowed app loop (sdk/src/ui/windowed_app_main_sdl.cpp).
#include <SDL3/SDL_main.h>

#include <android/log.h>

#include <string_view>

namespace rex::ui {
int RunWindowedAppMain(std::string_view app_name, int argc, char** argv);
}  // namespace rex::ui

int main(int argc, char* argv[]) {
  // The name the app registered with REX_DEFINE_APP in app/src/android/s4_app_android.cpp.
  const int result = rex::ui::RunWindowedAppMain("sonic4", argc, argv);
  __android_log_print(ANDROID_LOG_INFO, "S4ep1NX", "RunWindowedAppMain returned %d", result);
  return result;
}
