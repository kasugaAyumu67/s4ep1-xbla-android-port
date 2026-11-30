// Android entry point of the game library (libs4ep1.so).
// SDLActivity (SDL3) loads the library and calls SDL_main. SDL_main.h maps main() to SDL_main here.
// The game runs in the SDK's windowed app loop (sdk/src/ui/windowed_app_main_sdl.cpp).
#include <SDL3/SDL_main.h>

#include <android/log.h>

#include <string_view>

#include <rex/memory/utils.h>
#include <rex/thread.h>

namespace rex::ui {
int RunWindowedAppMain(std::string_view app_name, int argc, char** argv);
}  // namespace rex::ui

int main(int argc, char* argv[]) {
  // The SDK does not call these itself. memory::AndroidInitialize resolves ASharedMemory_create (libandroid.so),
  // which the 4 GB guest address space needs: without it the reservation fails with "Unable to reserve the 4gb guest
  // address space". Same step as the tested ReXGlue Android fork (src/core/main_android.cpp). The filesystem hook is
  // empty on Android and is not defined in this SDK, so it is not called.
  rex::memory::AndroidInitialize();
  rex::thread::AndroidInitialize();

  // The name the app registered with REX_DEFINE_APP in app/src/android/s4_app_android.cpp.
  const int result = rex::ui::RunWindowedAppMain("sonic4", argc, argv);
  __android_log_print(ANDROID_LOG_INFO, "S4ep1NX", "RunWindowedAppMain returned %d", result);
  return result;
}
