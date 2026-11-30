package com.s4ep1.nx;

import org.libsdl.app.SDLActivity;

// El juego corre dentro de SDLActivity (SDL3). La librería nativa es libs4ep1.so,
// que SDL llama a través de SDL_main (ver s4_entry.cpp).
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "s4ep1" };
    }
}
