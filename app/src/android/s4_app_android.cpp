// Android: the Sonic 4 app. Defaults for this platform are built in; the player's config file overrides them.
//
// vulkan_dynamic_rendering = false: classic VkRenderPass instead of dynamic rendering. Mali and Adreno are both
// tile-based GPUs, and the sonic4 reference measured lower command recording time and CPU use with render passes on
// Adreno. Dynamic rendering stays available on the desktop build.

#include "generated/renut_init.h"

#include <memory>
#include <string_view>

#include <rex/cvar.h>
#include <rex/rex_app.h>

#include <SDL3/SDL_system.h>

#include <filesystem>

namespace {

constexpr std::string_view kAndroidBuiltInConfig = R"(
gpu_plugin = "xenos"
vulkan_dynamic_rendering = false
)";

}  // namespace

class S4App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    // The executable's folder on Android is /system/bin (read-only), so the log goes to the app's own storage.
    // Set before the app starts: logging is set up in SetupEnvironment, before any hook of this class runs.
    REXCVAR_SET(log_file, (InternalStorage() / "sonic4.log").string());
    return std::unique_ptr<S4App>(new S4App(ctx, "sonic4", PPCImageConfig));
  }

 protected:
  std::string_view BuiltInConfig() const override { return kAndroidBuiltInConfig; }

  // Every root lives in the app's internal storage. The game is imported there (MainActivity: getFilesDir()/game_root).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const std::filesystem::path internal = InternalStorage();
    paths.game_data_root = internal / "game_root";
    paths.user_data_root = internal / "user";
    paths.update_data_root = internal / "update";
    paths.cache_root = internal / "cache";
    paths.metadata_root = internal / "metadata";
    paths.config_path = internal / "sonic4.toml";
  }

 private:
  static std::filesystem::path InternalStorage() {
    const char* path = SDL_GetAndroidInternalStoragePath();
    return path ? std::filesystem::path(path) : std::filesystem::path("/data/local/tmp/sonic4");
  }
};

REX_DEFINE_APP(sonic4, S4App::Create)
