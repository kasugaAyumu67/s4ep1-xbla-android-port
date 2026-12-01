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

#include "android/s4_touch_pad.h"
#include "s4/s4_menu.h"
#include "android/s4_fps_android.h"
#include "android/s4_prewarm_dialog.h"

#include <filesystem>
#include <mutex>
#include <system_error>

#include <android/log.h>
#include <spdlog/sinks/base_sink.h>

namespace {

constexpr std::string_view kAndroidBuiltInConfig = R"(
gpu_plugin = "xenos"
vulkan_dynamic_rendering = false
input_backend = "sdl"
# Reads of 32 KB and up go to the range cache (default 256 KB): most small reads of the game data were not cached.
masseffect_io_ranges_min_kb = 32
banjo_deko3d_async_variants = true
banjo_deko3d_early_z = true
masseffect_native_deferred_recording = true
banjo_cpu_enhancements = true
banjo_noncpu_enhancements = true
audio_sdl_burst_frames = 4
banjo_renut_textures_reserve_mb = 512
banjo_renut_dynamic_resolution = true
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
banjo_renut_dynamic_docked_low = 720
banjo_renut_dynamic_docked_high = 1080
banjo_renut_dynamic_steps = 2
banjo_renut_dynamic_gpu_ms = 20.0
banjo_renut_dynamic_up_s = 0.5
msaa_level = 2
renut_aspect_ratio = "Auto"
)";

}  // namespace

// Sends the runtime's log lines to logcat under the tag S4ep1NX, so they can be read with adb.
class LogcatSink : public spdlog::sinks::base_sink<std::mutex> {
 protected:
  void sink_it_(const spdlog::details::log_msg& msg) override {
    spdlog::memory_buf_t formatted;
    formatter_->format(msg, formatted);
    __android_log_print(Priority(msg.level), "S4ep1NX", "%.*s", static_cast<int>(formatted.size()),
                        formatted.data());
  }
  void flush_() override {}

 private:
  static int Priority(spdlog::level::level_enum level) {
    switch (level) {
      case spdlog::level::trace:
        return ANDROID_LOG_VERBOSE;
      case spdlog::level::debug:
        return ANDROID_LOG_DEBUG;
      case spdlog::level::info:
        return ANDROID_LOG_INFO;
      case spdlog::level::warn:
        return ANDROID_LOG_WARN;
      default:
        return ANDROID_LOG_ERROR;
    }
  }
};

class S4App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    // The executable's folder on Android is /system/bin (read-only), so the log goes to the app's own storage.
    // Set before the app starts: logging is set up in SetupEnvironment, before any hook of this class runs.
    REXCVAR_SET(log_file, (LogFolder() / "sonic4.log").string());
    return std::unique_ptr<S4App>(new S4App(ctx, "sonic4", PPCImageConfig));
  }

 protected:
  std::string_view BuiltInConfig() const override { return kAndroidBuiltInConfig; }

  // The stored shaders are compiled at start-up, with the "Compiling shaders" screen (s4_prewarm_dialog.cpp).
  bool ShaderPrewarmOnThread() const override { return true; }

  // The on-screen gamepad (MENU button opens the port menu). The port menu has the pad while it is open.
  bool AppOverlayOpen() const override { return s4::MenuOpen(); }

  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    s4::prewarm::Register(drawer);
    s4::fps::Register(drawer);
    s4::RegisterMenu(drawer, InternalStorage() / "sonic4.toml", [](bool on) { s4::fps::SetShown(on); }, [this] {
      auto* win = window();
      if (win) {
        auto* pres = win->presenter();  // Usar el getter público
        if (pres) {
          pres->RequestSwapchainRecreateFromUIThread();
        }
      }
    });
    s4::touch::Register(window(), drawer, immediate_drawer());
  }

  void OnPostInitLogging() override { rex::AddSink(std::make_shared<LogcatSink>()); }

  // Every root lives in the app's internal storage. The game is imported there (MainActivity: getFilesDir()/game_root).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const std::filesystem::path internal = InternalStorage();
    paths.game_data_root = internal / "game_root";
    paths.user_data_root = internal / "user";
    paths.update_data_root = internal / "update";
    paths.cache_root = internal / "cache";
    paths.metadata_root = internal / "metadata";
    paths.config_path = internal / "sonic4.toml";
    // The phone's file manager can reach the external folder, not the app's internal one: the shipped shaders are read
    // from <external>/shipped_shaders, and the cache is exported to <external>/shaders_export at each start.
    const std::filesystem::path external = LogFolder();
    CopyShippedShaders(external / "shipped_shaders", paths.cache_root);
    ExportShaderCache(paths.cache_root, external / "shaders_export");
  }

 private:
  // The shipped shader storage: game_root/shipped_shaders/*.xpso and *.xsh, made from a play session (see
  // docs/shipped-shaders.md). Copied into the cache where the game reads it, so the pipelines it uses are created at
  // start-up. A copy is replaced only when the shipped file is larger than the one in the cache (the cache grows as
  // the game makes new pipelines).
  static void CopyShippedShaders(const std::filesystem::path& game_root, const std::filesystem::path& cache_root) {
    const std::filesystem::path shipped = game_root / "shipped_shaders";
    const std::filesystem::path target = cache_root / "shaders" / "shareable";
    std::error_code ec;
    if (!std::filesystem::is_directory(shipped, ec)) return;
    std::filesystem::create_directories(target, ec);
    std::filesystem::directory_iterator it(shipped, ec);
    if (ec) return;
    for (const auto& entry : it) {
      const std::filesystem::path src = entry.path();
      const std::string ext = src.extension().string();
      if (ext != ".xpso" && ext != ".xsh") continue;
      if (!entry.is_regular_file(ec)) continue;
      const std::filesystem::path dst = target / src.filename();
      const auto src_size = std::filesystem::file_size(src, ec);
      if (std::filesystem::exists(dst, ec) && std::filesystem::file_size(dst, ec) >= src_size) continue;
      if (std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec)) {
        REXLOG_INFO("[shaders] copied the shipped {} ({} bytes) to the cache", src.filename().string(), src_size);
      } else {
        REXLOG_WARN("[shaders] could not copy {}: {}", src.filename().string(), ec.message());
      }
    }
  }

  // The stored shaders the game wrote last session, copied out to the external folder (the start of this session
  // copies what the last one left; the files are read by the game only from the internal cache).
  static void ExportShaderCache(const std::filesystem::path& cache_root, const std::filesystem::path& out) {
    const std::filesystem::path src_dir = cache_root / "shaders" / "shareable";
    std::error_code ec;
    if (!std::filesystem::is_directory(src_dir, ec)) {
      REXLOG_INFO("[shaders] no stored shaders yet in {}", src_dir.string());
      return;
    }
    std::filesystem::create_directories(out, ec);
    for (const auto& entry : std::filesystem::directory_iterator(src_dir, ec)) {
      if (!entry.is_regular_file(ec)) continue;
      const std::filesystem::path dst = out / entry.path().filename();
      std::filesystem::copy_file(entry.path(), dst, std::filesystem::copy_options::overwrite_existing, ec);
      if (!ec) {
        REXLOG_INFO("[shaders] exported {} ({} bytes) to {}", entry.path().filename().string(),
                    std::filesystem::file_size(entry.path(), ec), out.string());
      }
    }
  }

  // The log goes to the app's external folder (Android/data/com.s4ep1.nx/files), so it can be read with the phone's
  // file manager or over USB without adb. Falls back to the internal folder.
  static std::filesystem::path LogFolder() {
    const char* external = SDL_GetAndroidExternalStoragePath();
    std::filesystem::path folder =
        (external && *external) ? std::filesystem::path(external) : InternalStorage();
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    return folder;
  }

  static std::filesystem::path InternalStorage() {
    const char* path = SDL_GetAndroidInternalStoragePath();
    return path ? std::filesystem::path(path) : std::filesystem::path("/data/local/tmp/sonic4");
  }
};

REX_DEFINE_APP(sonic4, S4App::Create)
