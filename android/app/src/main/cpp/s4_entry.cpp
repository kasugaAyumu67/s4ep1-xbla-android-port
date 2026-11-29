// Paso 1a: punto de entrada NativeActivity. Solo prueba el pipeline; no arranca el juego todavía.
#include <android/log.h>
#include <android_native_app_glue.h>

#define LOG_TAG "S4ep1NX"

void android_main(struct android_app *app) {
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1a: app arrancada");
    while (true) {
        int events;
        struct android_poll_source *source;
        while (ALooper_pollOnce(0, nullptr, &events, reinterpret_cast<void **>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "paso 1a: cerrada");
                return;
            }
        }
    }
}
