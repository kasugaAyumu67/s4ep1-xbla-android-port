package com.s4ep1.nx;

import org.libsdl.app.SDLActivity;

// El juego corre dentro de SDLActivity (SDL3). Se cargan en este orden: libc++, SDL3, el runtime de ReXGlue
// y libmain.so (el juego, con SDL_main). El plugin de GPU librexgpu-xenos.so lo carga el runtime.
public class GameActivity extends SDLActivity {
    // S4ep1-nx (2026-12-02): sustained performance mode (API 24+; minSdk is 29). Asks the system for clocks the phone
    // can hold for a long session, instead of the peaks it drops from after a few minutes. Liberty Recomp Android
    // 0.5.9.2 made the same change: steadier frame rate on long sessions, lower peaks. If the peak frame rate falls
    // in the first minutes, remove this override and compare the [fps] lines of both runs.
    @Override
    protected void onCreate(android.os.Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().setSustainedPerformanceMode(true);
        copyShippedShaders();
    }

    // S4ep1-nx (2026-12-03): the shipped shader storage in the APK's assets (scripts/fetch_shipped_shaders.sh) is copied
    // to <external files>/shipped_shaders, where the native side reads it (CopyShippedShaders in s4_app_android.cpp).
    // Once per APK version: a marker file names the version. The native side copies a file into the cache only when
    // the shipped one is larger, so a new APK does not shrink what the phone has already made.
    private void copyShippedShaders() {
        try {
            String[] names = getAssets().list("shipped_shaders");
            if (names == null || names.length == 0) return;
            int version = getPackageManager().getPackageInfo(getPackageName(), 0).versionCode;
            java.io.File dest = new java.io.File(getExternalFilesDir(null), "shipped_shaders");
            java.io.File marker = new java.io.File(dest, ".apk_version_" + version);
            if (marker.exists()) return;
            dest.mkdirs();
            int copied = 0;
            for (String name : names) {
                if (!name.endsWith(".xpso") && !name.endsWith(".xsh")) continue;
                try (java.io.InputStream in = getAssets().open("shipped_shaders/" + name);
                     java.io.OutputStream out = new java.io.FileOutputStream(new java.io.File(dest, name))) {
                    byte[] buf = new byte[1 << 16];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                }
                copied++;
            }
            java.io.File[] old = dest.listFiles((d, n) -> n.startsWith(".apk_version_"));
            if (old != null) for (java.io.File f : old) f.delete();
            marker.createNewFile();
            android.util.Log.i("s4ep1", "shipped shaders copied from the APK: " + copied + " files");
        } catch (Exception e) {
            android.util.Log.w("s4ep1", "shipped shaders not copied: " + e);
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "c++_shared", "SDL3", "rexruntime", "main" };
    }
}
