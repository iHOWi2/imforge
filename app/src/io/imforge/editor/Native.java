package io.imforge.editor;

import java.nio.charset.StandardCharsets;

/**
 * libimforge.so: the editor itself (C++, see editor/app.h). init, surfaceCreated, resize, frame, pollCommand and
 * saveNow belong to the GL thread; everything else only queues an event and may be called from any thread.
 */
final class Native {
    static { System.loadLibrary("imforge"); }

    static native void setLocale(byte[] tag);
    static native void setNativeTextEditor(boolean available);
    static native void init(byte[] dataDir, byte[] bundleDir);
    static native void surfaceCreated();
    static native void resize(int width, int height, float density);
    static native boolean frame();
    static native byte[] pollCommand();
    static native void saveNow();

    static native void touch(int action, int pointer, float x, float y);
    static native void wheel(float x, float y, float amount);
    static native void text(byte[] utf8);
    static native void key(int key, boolean down);
    static native void setClipboard(byte[] utf8);
    static native void filePicked(byte[] kind, byte[] path, byte[] displayName);
    static native void fileSaved(boolean ok, byte[] message);
    static native void textEdited(byte[] utf8);
    static native boolean back();
    static native void pause();

    static final int TOUCH_DOWN = 0, TOUCH_UP = 1, TOUCH_MOVE = 2, TOUCH_CANCEL = 3, HOVER = 4;
    static final int KEY_BACKSPACE = 0, KEY_ENTER = 1, KEY_LEFT = 2, KEY_RIGHT = 3, KEY_DELETE = 4, KEY_TAB = 5,
            KEY_UP = 6, KEY_DOWN = 7, KEY_HOME = 8, KEY_END = 9, KEY_ESCAPE = 10;

    static byte[] utf8(String s) { return (s == null ? "" : s).getBytes(StandardCharsets.UTF_8); }
    static void tapKey(int key) { key(key, true); key(key, false); }

    private Native() {}
}
