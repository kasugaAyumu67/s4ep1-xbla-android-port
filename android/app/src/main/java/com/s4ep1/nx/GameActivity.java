package com.s4ep1.nx;

import org.libsdl.app.SDLActivity;

// El juego corre dentro de SDLActivity (SDL3). Se cargan en este orden: libc++, SDL3, el runtime de ReXGlue
// y libmain.so (el juego, con SDL_main). El plugin de GPU librexgpu-xenos.so lo carga el runtime.
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "c++_shared", "SDL3", "rexruntime", "main" };
    }
}
