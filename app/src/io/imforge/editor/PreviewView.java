package io.imforge.editor;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.text.InputType;
import android.view.KeyEvent;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import java.nio.charset.StandardCharsets;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** The Dear ImGui preview: a GLES2 surface below the (transparent) web UI. Also the IME target for ImGui text fields. */
final class PreviewView extends GLSurfaceView implements GLSurfaceView.Renderer {
    interface Events { void onNativeEvents(String jsonArray); }
    private final Events events;
    private final String filesDir;

    PreviewView(Context ctx, String filesDir, Events events) {
        super(ctx);
        this.events = events;
        this.filesDir = filesDir;
        setEGLContextClientVersion(2);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_CONTINUOUSLY);
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) { Native.surfaceCreated(filesDir); }
    @Override public void onSurfaceChanged(GL10 gl, int w, int h) { Native.surfaceChanged(w, h); }
    @Override public void onDrawFrame(GL10 gl) {
        String ev = Native.frame();
        if (ev != null) events.onNativeEvents(ev);
    }

    @Override public boolean onCheckIsTextEditor() { return true; }

    @Override public InputConnection onCreateInputConnection(EditorInfo out) {
        out.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD;
        out.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_ACTION_DONE;
        return new BaseInputConnection(this, false) {
            @Override public boolean commitText(CharSequence text, int newCursorPosition) {
                if (text != null && text.length() > 0) Native.text(text.toString().getBytes(StandardCharsets.UTF_8));
                return true;
            }
            @Override public boolean deleteSurroundingText(int before, int after) {
                for (int i = 0; i < Math.max(1, before); i++) tap(0);
                for (int i = 0; i < after; i++) tap(4);
                return true;
            }
            @Override public boolean sendKeyEvent(KeyEvent e) { return handleKey(e); }
        };
    }

    @Override public boolean onKeyDown(int code, KeyEvent e) { return handleKey(e) || super.onKeyDown(code, e); }
    @Override public boolean onKeyUp(int code, KeyEvent e) { return handleKey(e) || super.onKeyUp(code, e); }

    private static void tap(int key) { Native.key(key, true); Native.key(key, false); }

    private static boolean handleKey(KeyEvent e) {
        int key;
        switch (e.getKeyCode()) {
            case KeyEvent.KEYCODE_DEL: key = 0; break;
            case KeyEvent.KEYCODE_ENTER: key = 1; break;
            case KeyEvent.KEYCODE_DPAD_LEFT: key = 2; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: key = 3; break;
            case KeyEvent.KEYCODE_FORWARD_DEL: key = 4; break;
            case KeyEvent.KEYCODE_TAB: key = 5; break;
            case KeyEvent.KEYCODE_BACK: return false;
            default:
                if (e.getAction() == KeyEvent.ACTION_DOWN) {
                    int ch = e.getUnicodeChar();
                    if (ch >= 32) { Native.text(new String(Character.toChars(ch)).getBytes(StandardCharsets.UTF_8)); return true; }
                }
                return false;
        }
        Native.key(key, e.getAction() == KeyEvent.ACTION_DOWN);
        return true;
    }
}
