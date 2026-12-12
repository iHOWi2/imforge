package io.imforge.editor;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.text.InputType;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** The surface the editor draws on. Forwards touches, keys and the soft keyboard to the C++ core. */
final class EditorView extends GLSurfaceView implements GLSurfaceView.Renderer {
    interface Host { void onCommand(String command); }

    private final Host host;
    private final byte[] dataDir, bundleDir;
    private final float density;
    private boolean inited;
    private final int[] slots = { -1, -1 };      // Android pointer ids of the two fingers the core tracks
    private int keyboard;                        // 0 hidden, 1 text, 2 numbers

    EditorView(Context context, Host host, String dataDir, String bundleDir) {
        super(context);
        this.host = host;
        this.dataDir = Native.utf8(dataDir);
        this.bundleDir = Native.utf8(bundleDir);
        density = context.getResources().getDisplayMetrics().density;
        setEGLContextClientVersion(2);
        setEGLConfigChooser(8, 8, 8, 8, 0, 0);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_CONTINUOUSLY);
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    // ---- GL thread
    @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        if (!inited) { Native.init(dataDir, bundleDir); inited = true; }
        Native.surfaceCreated();
    }
    @Override public void onSurfaceChanged(GL10 gl, int width, int height) { Native.resize(width, height, density); }
    @Override public void onDrawFrame(GL10 gl) {
        Native.frame();
        byte[] c;
        while ((c = Native.pollCommand()) != null) {
            final String command = new String(c, java.nio.charset.StandardCharsets.UTF_8);
            post(new Runnable() { @Override public void run() { host.onCommand(command); } });
        }
    }
    /** Saves the project before the app goes to the background; waits briefly so that it really is on disk. */
    void saveBlocking() {
        final java.util.concurrent.CountDownLatch done = new java.util.concurrent.CountDownLatch(1);
        queueEvent(new Runnable() { @Override public void run() { if (inited) Native.saveNow(); done.countDown(); } });
        try { done.await(700, java.util.concurrent.TimeUnit.MILLISECONDS); } catch (InterruptedException ignored) { }
    }

    // ---- touch: the first two fingers, by slot
    private int slotOf(int id) { return slots[0] == id ? 0 : (slots[1] == id ? 1 : -1); }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (!hasFocus()) requestFocus();
        int action = e.getActionMasked(), index = e.getActionIndex();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
                slots[0] = slots[1] = -1;       // fall through
            case MotionEvent.ACTION_POINTER_DOWN: {
                int free = slots[0] == -1 ? 0 : (slots[1] == -1 ? 1 : -1);
                if (free >= 0) { slots[free] = e.getPointerId(index); Native.touch(Native.TOUCH_DOWN, free, e.getX(index), e.getY(index)); }
                break;
            }
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < e.getPointerCount(); i++) {
                    int s = slotOf(e.getPointerId(i));
                    if (s >= 0) Native.touch(Native.TOUCH_MOVE, s, e.getX(i), e.getY(i));
                }
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP: {
                int s = slotOf(e.getPointerId(index));
                if (s >= 0) { Native.touch(Native.TOUCH_UP, s, e.getX(index), e.getY(index)); slots[s] = -1; }
                break;
            }
            case MotionEvent.ACTION_CANCEL:
                for (int s = 0; s < 2; s++) if (slots[s] != -1) { Native.touch(Native.TOUCH_CANCEL, s, e.getX(), e.getY()); slots[s] = -1; }
                break;
            default: break;
        }
        return true;
    }
    /** Mouse and touchpad: hover and the wheel. */
    @Override public boolean onGenericMotionEvent(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_CLASS_POINTER) != 0) {
            if (e.getActionMasked() == MotionEvent.ACTION_HOVER_MOVE) { Native.touch(Native.HOVER, 0, e.getX(), e.getY()); return true; }
            if (e.getActionMasked() == MotionEvent.ACTION_SCROLL) { Native.wheel(e.getX(), e.getY(), e.getAxisValue(MotionEvent.AXIS_VSCROLL)); return true; }
        }
        return super.onGenericMotionEvent(e);
    }

    // ---- keys (hardware keyboards, and soft keyboards that send key events)
    private static int mapKey(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_DEL: return Native.KEY_BACKSPACE;
            case KeyEvent.KEYCODE_FORWARD_DEL: return Native.KEY_DELETE;
            case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_NUMPAD_ENTER: return Native.KEY_ENTER;
            case KeyEvent.KEYCODE_DPAD_LEFT: return Native.KEY_LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return Native.KEY_RIGHT;
            case KeyEvent.KEYCODE_DPAD_UP: return Native.KEY_UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: return Native.KEY_DOWN;
            case KeyEvent.KEYCODE_TAB: return Native.KEY_TAB;
            case KeyEvent.KEYCODE_MOVE_HOME: return Native.KEY_HOME;
            case KeyEvent.KEYCODE_MOVE_END: return Native.KEY_END;
            case KeyEvent.KEYCODE_ESCAPE: return Native.KEY_ESCAPE;
            default: return -1;
        }
    }
    boolean handleKey(KeyEvent e) {
        int code = e.getKeyCode();
        if (code == KeyEvent.KEYCODE_BACK || code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN || code == KeyEvent.KEYCODE_VOLUME_MUTE
                || code == KeyEvent.KEYCODE_HOME || code == KeyEvent.KEYCODE_MENU || code == KeyEvent.KEYCODE_POWER) return false;
        int action = e.getAction();
        if (action == KeyEvent.ACTION_MULTIPLE) { String s = e.getCharacters(); if (s != null && s.length() > 0) Native.text(Native.utf8(s)); return true; }
        int k = mapKey(code);
        if (k >= 0) {
            if (action == KeyEvent.ACTION_DOWN && e.getRepeatCount() > 0) Native.key(k, false);
            Native.key(k, action == KeyEvent.ACTION_DOWN);
            return true;
        }
        if (action == KeyEvent.ACTION_DOWN && !e.isCtrlPressed() && !e.isAltPressed()) {
            int ch = e.getUnicodeChar();
            if (ch >= 32 && (ch & android.view.KeyCharacterMap.COMBINING_ACCENT) == 0) { Native.text(Native.utf8(new String(Character.toChars(ch)))); return true; }
        }
        return false;
    }
    /**
     * Back while the keyboard is up: Android would silently hide the keyboard and the core would still think its field
     * is being edited. Let the core leave the field instead; it then asks for the keyboard to be hidden.
     */
    @Override public boolean onKeyPreIme(int keyCode, KeyEvent e) {
        if (keyCode == KeyEvent.KEYCODE_BACK && keyboard != 0) {
            if (e.getAction() == KeyEvent.ACTION_UP && !Native.back()) setKeyboard(0);
            return true;
        }
        return super.onKeyPreIme(keyCode, e);
    }
    @Override public boolean onKeyDown(int keyCode, KeyEvent e) { return handleKey(e) || super.onKeyDown(keyCode, e); }
    @Override public boolean onKeyUp(int keyCode, KeyEvent e) { return handleKey(e) || super.onKeyUp(keyCode, e); }

    // ---- soft keyboard
    void setKeyboard(int kind) {
        InputMethodManager imm = (InputMethodManager) getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
        if (imm == null) return;
        keyboard = kind;
        if (kind == 0) { imm.hideSoftInputFromWindow(getWindowToken(), 0); return; }
        requestFocus();
        imm.restartInput(this);         // a new field: forget the composing text, pick the text or the number layout
        imm.showSoftInput(this, 0);
    }
    @Override public boolean onCheckIsTextEditor() { return true; }
    @Override public InputConnection onCreateInputConnection(EditorInfo out) {
        // "Visible password" stops most keyboards from composing words, so characters arrive one by one, as the core wants them.
        out.inputType = keyboard == 2
                ? InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL | InputType.TYPE_NUMBER_FLAG_SIGNED
                : InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | InputType.TYPE_TEXT_FLAG_MULTI_LINE;
        out.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_ACTION_NONE;
        return new Connection(this);
    }
    /** Turns what the keyboard does to its imaginary text field into typed characters and backspaces. */
    private static final class Connection extends BaseInputConnection {
        private String composing = "";
        private final EditorView view;
        Connection(EditorView view) { super(view, false); this.view = view; }
        private static void send(CharSequence text) {
            StringBuilder run = new StringBuilder();
            for (int i = 0; i < text.length(); i++) {
                char c = text.charAt(i);
                if (c == '\n') { flush(run); Native.tapKey(Native.KEY_ENTER); } else if (c != '\r') run.append(c);
            }
            flush(run);
        }
        private static void flush(StringBuilder run) { if (run.length() > 0) { Native.text(Native.utf8(run.toString())); run.setLength(0); } }
        private static void backspace(int chars) { for (int i = 0; i < chars; i++) Native.tapKey(Native.KEY_BACKSPACE); }
        private static int codePoints(String s) { return s.codePointCount(0, s.length()); }
        /** Replaces the composing text, retyping only what differs from it. */
        private void replaceComposing(String next) {
            int common = 0, max = Math.min(composing.length(), next.length());
            while (common < max && composing.charAt(common) == next.charAt(common)) common++;
            if (common > 0 && common < composing.length() && Character.isLowSurrogate(composing.charAt(common))) common--;
            backspace(codePoints(composing.substring(common)));
            send(next.substring(common));
        }
        @Override public boolean commitText(CharSequence text, int newCursorPosition) { replaceComposing(text.toString()); composing = ""; return true; }
        @Override public boolean setComposingText(CharSequence text, int newCursorPosition) { String next = text.toString(); replaceComposing(next); composing = next; return true; }
        @Override public boolean finishComposingText() { composing = ""; return true; }
        @Override public boolean deleteSurroundingText(int before, int after) {
            composing = "";
            backspace(before);
            for (int i = 0; i < after; i++) Native.tapKey(Native.KEY_DELETE);
            return true;
        }
        @Override public boolean deleteSurroundingTextInCodePoints(int before, int after) { return deleteSurroundingText(before, after); }
        @Override public boolean sendKeyEvent(KeyEvent e) { return view.handleKey(e) || super.sendKeyEvent(e); }
        @Override public boolean performEditorAction(int action) { Native.tapKey(Native.KEY_ENTER); return true; }
    }
}
