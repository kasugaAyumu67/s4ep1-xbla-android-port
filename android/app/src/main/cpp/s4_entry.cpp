// Paso 1b (importación): comprueba que el zip dejó los datos en el almacenamiento interno.
// El arranque del juego (main de ReXGlue) entra en el siguiente paso.
#include <android/log.h>
#include <android_native_app_glue.h>
#include <sys/stat.h>

#include <string>

#define LOG_TAG "S4ep1NX"

static bool FileExists(const std::string &path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0;
}

void android_main(struct android_app *app) {
    const std::string root = std::string(app->activity->internalDataPath) + "/game_root";
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1b: datos en %s (default.xex=%d data.cpk=%d)",
                        root.c_str(), FileExists(root + "/default.xex"), FileExists(root + "/data.cpk"));

    while (true) {
        int events;
        struct android_poll_source *source;
        while (ALooper_pollOnce(0, nullptr, &events, reinterpret_cast<void **>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1b: cerrada");
                return;
            }
        }
    }
}
