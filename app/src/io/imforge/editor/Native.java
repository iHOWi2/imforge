package io.imforge.editor;

/** JNI entry points of libimforge.so. frame() runs on the GL thread; the setters are safe from any thread. */
final class Native {
    static { System.loadLibrary("imforge"); }
    static native void surfaceCreated(String filesDir);
    static native void surfaceChanged(int w, int h);
    /** Renders one frame. Returns a JSON array of events for the web UI, or null. */
    static native String frame();
    static native void setProject(byte[] jsonUtf8);
    static native void setViewport(float x, float y, float w, float h);
    static native void touch(int action, float x, float y);
    static native void pinch(float cx, float cy, float scale, float dx, float dy);
    static native void setMode(int edit);
    static native void select(byte[] idUtf8);
    static native void fit();
    static native void reloadAssets();
    static native void text(byte[] utf8);
    static native void key(int key, boolean down);
    private Native() {}
}
