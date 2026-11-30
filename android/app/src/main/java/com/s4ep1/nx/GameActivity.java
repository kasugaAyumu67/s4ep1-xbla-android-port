package com.s4ep1.nx;

import org.libsdl.app.SDLActivity;

// El juego corre dentro de SDLActivity (SDL3). Se cargan en este orden:
// SDL3, la librería del runtime de ReXGlue y libs4ep1.so (el juego, con SDL_main).
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "rexruntime", "s4ep1" };
    }
}
