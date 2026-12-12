package io.imforge.editor;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.res.AssetManager;
import android.database.Cursor;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.text.InputType;
import android.util.Log;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Locale;

/**
 * Hosts the editor: one GL view drawn by the C++ core, plus the things only Android can do for it
 * (keyboard, file pickers, sharing, clipboard). The core asks for them with short text commands, see editor/app.h.
 */
public final class MainActivity extends Activity implements EditorView.Host {
    private static final String TAG = "ImForge";
    private static final int REQ_PICK = 1, REQ_SAVE = 2;
    private static final long MAX_IMPORT = 64L * 1024 * 1024;

    private EditorView view;
    private ClipboardManager clipboard;
    private String pickKind = "project", savePath, saveName;
    private final ClipboardManager.OnPrimaryClipChangedListener clipListener = new ClipboardManager.OnPrimaryClipChangedListener() {
        @Override public void onPrimaryClipChanged() { pushClipboard(); }
    };

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null) { pickKind = state.getString("pickKind", "project"); savePath = state.getString("savePath"); saveName = state.getString("saveName"); }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
        getWindow().setStatusBarColor(0xFF0B0C10);
        getWindow().setNavigationBarColor(0xFF0B0C10);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE | WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);

        File bundle = new File(getFilesDir(), "res"), data = new File(getFilesDir(), "data");
        try { unpackAssets(bundle); } catch (IOException e) { Log.e(TAG, "cannot unpack the resources", e); Toast.makeText(this, "ImForge: " + e, Toast.LENGTH_LONG).show(); }
        data.mkdirs();
        Native.setLocale(Native.utf8(Locale.getDefault().toLanguageTag()));
        Native.setNativeTextEditor(true);
        view = new EditorView(this, this, data.getAbsolutePath(), bundle.getAbsolutePath());
        setContentView(view);
        clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        handleViewIntent(getIntent());
    }
    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putString("pickKind", pickKind); out.putString("savePath", savePath); out.putString("saveName", saveName);
    }
    @Override protected void onNewIntent(Intent intent) { super.onNewIntent(intent); handleViewIntent(intent); }
    @Override protected void onResume() {
        super.onResume();
        view.onResume();
        if (clipboard != null) clipboard.addPrimaryClipChangedListener(clipListener);
    }
    @Override protected void onPause() {
        if (clipboard != null) clipboard.removePrimaryClipChangedListener(clipListener);
        Native.pause();
        view.saveBlocking();
        view.onPause();
        super.onPause();
    }
    @Override public void onWindowFocusChanged(boolean focused) { super.onWindowFocusChanged(focused); if (focused) pushClipboard(); }
    @Override public void onBackPressed() { if (!Native.back()) moveTaskToBack(true); }

    // ---- resources: the core reads plain files, so the APK's assets are copied out once per installed build
    private void unpackAssets(File dir) throws IOException {
        String stamp;
        try { PackageInfo pi = getPackageManager().getPackageInfo(getPackageName(), 0); stamp = pi.versionName + "/" + pi.lastUpdateTime; } catch (Exception e) { stamp = "?"; }
        File mark = new File(dir, ".stamp");
        if (mark.isFile() && stamp.equals(readText(mark))) return;
        deleteTree(dir);
        copyAssetDir(getAssets(), "fonts", new File(dir, "fonts"));
        copyAssetDir(getAssets(), "bundle", new File(dir, "bundle"));
        FileOutputStream out = new FileOutputStream(mark);
        try { out.write(Native.utf8(stamp)); } finally { out.close(); }
    }
    private static void copyAssetDir(AssetManager am, String path, File to) throws IOException {
        String[] names = am.list(path);
        if (names == null || names.length == 0) {          // a file
            File parent = to.getParentFile(); if (parent != null) parent.mkdirs();
            InputStream in = am.open(path);
            try { OutputStream out = new FileOutputStream(to); try { copy(in, out, Long.MAX_VALUE); } finally { out.close(); } } finally { in.close(); }
            return;
        }
        to.mkdirs();
        for (String n : names) copyAssetDir(am, path + "/" + n, new File(to, n));
    }
    private static void deleteTree(File f) {
        File[] list = f.listFiles();
        if (list != null) for (File c : list) deleteTree(c);
        f.delete();
    }
    private static String readText(File f) {
        try { FileInputStream in = new FileInputStream(f); try { byte[] b = new byte[256]; int n = in.read(b); return n <= 0 ? "" : new String(b, 0, n, "UTF-8"); } finally { in.close(); } } catch (IOException e) { return ""; }
    }
    private static long copy(InputStream in, OutputStream out, long limit) throws IOException {
        byte[] buf = new byte[65536]; long total = 0; int n;
        while ((n = in.read(buf)) > 0) { total += n; if (total > limit) throw new IOException("the file is too large"); out.write(buf, 0, n); }
        return total;
    }

    // ---- requests of the core
    @Override public void onCommand(String c) {
        int sp = c.indexOf(' ');
        String op = sp < 0 ? c : c.substring(0, sp), arg = sp < 0 ? "" : c.substring(sp + 1);
        try {
            if (op.equals("kbd")) view.setKeyboard(arg.equals("2") ? 2 : arg.equals("1") ? 1 : 0);
            else if (op.equals("clip")) { if (clipboard != null) clipboard.setPrimaryClip(ClipData.newPlainText("ImForge", arg)); }
            else if (op.equals("pick")) pick(arg);
            else if (op.equals("save")) { String[] p = splitTab(arg); save(p[0], p[1]); }
            else if (op.equals("share")) { String[] p = splitTab(arg); share(p[0]); }
            else if (op.equals("url")) startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(arg)));
            else if (op.equals("edit")) { String[] p = splitTab(arg); editText(p[0], p[1]); }
        } catch (Exception e) {       // no app for the intent, a provider that misbehaves...
            Log.w(TAG, "command failed: " + op, e);
            Toast.makeText(this, String.valueOf(e.getMessage()), Toast.LENGTH_LONG).show();
            if (op.equals("save") || op.equals("share")) Native.fileSaved(false, Native.utf8(String.valueOf(e.getMessage())));
        }
    }
    private static String[] splitTab(String s) { int t = s.indexOf('\t'); return t < 0 ? new String[] { s, "" } : new String[] { s.substring(0, t), s.substring(t + 1) }; }

    private void pick(String kind) {
        pickKind = kind;
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");      // .imforge.json, .ttf and .otf have no dependable MIME type; the core checks what it gets
        if (kind.equals("image")) i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] { "image/png", "image/jpeg", "image/bmp", "image/x-ms-bmp" });
        startActivityForResult(i, REQ_PICK);
    }
    private void save(String path, String name) {
        savePath = path; saveName = name;
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("application/zip");
        i.putExtra(Intent.EXTRA_TITLE, name);
        startActivityForResult(i, REQ_SAVE);
    }
    private void share(String path) {
        Uri uri = ShareProvider.uriFor(new File(path));
        Intent i = new Intent(Intent.ACTION_SEND);
        i.setType("application/zip");
        i.putExtra(Intent.EXTRA_STREAM, uri);
        i.setClipData(ClipData.newRawUri("", uri));
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivity(Intent.createChooser(i, null));
    }
    /** A plain Android text box for long code: system selection, copy/paste and every keyboard feature work in it. */
    private void editText(String title, String text) {
        final EditText box = new EditText(this);
        box.setTypeface(Typeface.MONOSPACE);
        box.setTextSize(14);
        box.setGravity(Gravity.TOP | Gravity.START);
        box.setHorizontallyScrolling(true);
        box.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
        box.setTypeface(Typeface.MONOSPACE);
        box.setMinLines(8);
        box.setText(text);
        AlertDialog d = new AlertDialog.Builder(this).setTitle(title).setView(box)
                .setPositiveButton(android.R.string.ok, new DialogInterface.OnClickListener() {
                    @Override public void onClick(DialogInterface dialog, int which) { Native.textEdited(Native.utf8(box.getText().toString())); }
                })
                .setNegativeButton(android.R.string.cancel, null).create();
        if (d.getWindow() != null) d.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE | WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE);
        d.show();
        if (d.getWindow() != null) d.getWindow().setLayout(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.WRAP_CONTENT);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        Uri uri = result == RESULT_OK && data != null ? data.getData() : null;
        if (request == REQ_PICK) {
            if (uri == null) { Native.filePicked(Native.utf8(pickKind), Native.utf8(""), Native.utf8("")); return; }
            importUri(uri, pickKind);
        } else if (request == REQ_SAVE) {
            if (uri == null || savePath == null) { Native.fileSaved(false, Native.utf8("cancelled")); return; }
            try {
                InputStream in = new FileInputStream(savePath);
                try {
                    OutputStream out = getContentResolver().openOutputStream(uri, "w");
                    if (out == null) throw new IOException("cannot write there");
                    try { copy(in, out, Long.MAX_VALUE); } finally { out.close(); }
                } finally { in.close(); }
                String shown = displayName(uri);
                Native.fileSaved(true, Native.utf8(shown.isEmpty() ? saveName : shown));
            } catch (Exception e) {
                Log.w(TAG, "save failed", e);
                Native.fileSaved(false, Native.utf8(String.valueOf(e.getMessage())));
            }
        }
    }
    /** Copies the picked document into the cache (the core wants a path) and hands it over. */
    private void importUri(Uri uri, String kind) {
        String name = displayName(uri);
        if (name.isEmpty()) name = kind.equals("font") ? "font.ttf" : kind.equals("image") ? "image.png" : "project.zip";
        name = name.replaceAll("[/\\\\:*?\"<>|\\u0000-\\u001f]", "_");
        try {
            File dir = new File(getCacheDir(), "pick"); deleteTree(dir); dir.mkdirs();
            File file = new File(dir, name);
            InputStream in = getContentResolver().openInputStream(uri);
            if (in == null) throw new IOException("cannot open the file");
            try { OutputStream out = new FileOutputStream(file); try { copy(in, out, MAX_IMPORT); } finally { out.close(); } } finally { in.close(); }
            Native.filePicked(Native.utf8(kind), Native.utf8(file.getAbsolutePath()), Native.utf8(name));
        } catch (Exception e) {
            Log.w(TAG, "import failed", e);
            Toast.makeText(this, String.valueOf(e.getMessage()), Toast.LENGTH_LONG).show();
            Native.filePicked(Native.utf8(kind), Native.utf8(""), Native.utf8(""));
        }
    }
    private String displayName(Uri uri) {
        String name = "";
        if ("content".equals(uri.getScheme())) {
            try {
                Cursor c = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null);
                if (c != null) { try { if (c.moveToFirst() && !c.isNull(0)) name = c.getString(0); } finally { c.close(); } }
            } catch (Exception ignored) { }
        }
        if ((name == null || name.isEmpty()) && uri.getLastPathSegment() != null) { name = uri.getLastPathSegment(); int s = name.lastIndexOf('/'); if (s >= 0) name = name.substring(s + 1); }
        return name == null ? "" : name;
    }
    /** "Open with ImForge" on an exported zip or a project file. */
    private void handleViewIntent(Intent intent) {
        if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction()) || intent.getData() == null) return;
        Uri uri = intent.getData();
        intent.setAction(Intent.ACTION_MAIN); intent.setData(null);      // once
        importUri(uri, "project");
    }

    private void pushClipboard() {
        if (clipboard == null) return;
        try {
            ClipData clip = clipboard.getPrimaryClip();
            if (clip == null || clip.getItemCount() == 0) return;
            CharSequence text = clip.getItemAt(0).coerceToText(this);
            if (text != null && text.length() < 2 * 1024 * 1024) Native.setClipboard(Native.utf8(text.toString()));
        } catch (Exception ignored) { }     // some devices refuse clipboard access in the background
    }
}
