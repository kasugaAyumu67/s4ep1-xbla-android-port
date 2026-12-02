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
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "c++_shared", "SDL3", "rexruntime", "main" };
    }
}
