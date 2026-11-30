// Android: the Sonic 4 app. Defaults for this platform are built in; the player's config file overrides them.
//
// vulkan_dynamic_rendering = false: classic VkRenderPass instead of dynamic rendering. Mali and Adreno are both
// tile-based GPUs, and the sonic4 reference measured lower command recording time and CPU use with render passes on
// Adreno. Dynamic rendering stays available on the desktop build.

#include "generated/renut_init.h"

#include <memory>
#include <string_view>

#include <rex/rex_app.h>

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
    return std::unique_ptr<S4App>(new S4App(ctx, "sonic4", PPCImageConfig));
  }

 protected:
  std::string_view BuiltInConfig() const override { return kAndroidBuiltInConfig; }
};

REX_DEFINE_APP(sonic4, S4App::Create)
