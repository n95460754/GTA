package com.nextgen.openworld;

import org.libsdl.app.SDLActivity;

/** Launches the native game (libmain.so) through SDL. */
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
