// Paso 1b (SDL): arranca SDL3 dentro de SDLActivity, comprueba los datos del juego y abre una ventana.
// El juego (rexruntime y el código generado) entra en el siguiente paso.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>  // SDL llama a esta función desde SDLActivity
#include <SDL3/SDL_system.h>

#include <android/log.h>
#include <sys/stat.h>

#include <string>

#define LOG_TAG "S4ep1NX"

static bool FileExists(const std::string& path) {
  struct stat st{};
  return stat(path.c_str(), &st) == 0;
}

int main(int argc, char* argv[]) {
  (void)argc;
  (void)argv;

  const char* internal = SDL_GetAndroidInternalStoragePath();
  const std::string root = std::string(internal ? internal : "") + "/game_root";
  __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1b: datos en %s (default.xex=%d data.cpk=%d)",
                      root.c_str(), FileExists(root + "/default.xex"), FileExists(root + "/data.cpk"));

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "SDL_Init fallo: %s", SDL_GetError());
    return 1;
  }

  SDL_Window* window = SDL_CreateWindow("Sonic 4", 1280, 720, 0);
  if (!window) {
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "SDL_CreateWindow fallo: %s", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  // The ANativeWindow that the UI presents to (see sdk/src/ui/window_sdl.cpp).
  SDL_PropertiesID props = SDL_GetWindowProperties(window);
  void* native_window = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
  __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1b: ventana lista, ANativeWindow=%p", native_window);

  bool running = true;
  while (running) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        running = false;
      }
    }
    SDL_Delay(16);
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1b: cerrada");
  return 0;
}
