package io.imforge.editor;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.res.AssetManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;
import android.webkit.ConsoleMessage;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;
import org.json.JSONArray;
import org.json.JSONObject;

/** Hosts the web UI (assets/www) on top of the native ImGui preview and gives it files, zip export and import. */
public final class MainActivity extends Activity implements PreviewView.Events {
    private static final int REQ_EXPORT = 1, REQ_IMPORT = 2, REQ_ASSET = 3;
    private static final long MAX_IMPORT = 64L * 1024 * 1024;
    private WebView web;
    private PreviewView preview;
    private File projectsDir, assetsDir, builtinDir, pendingZip;
    private String pendingAssetKind = "font";
    private volatile boolean pageReady;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
        getWindow().setStatusBarColor(0xFF0C0D11);
        getWindow().setNavigationBarColor(0xFF0C0D11);
        projectsDir = new File(getFilesDir(), "projects");
        assetsDir = new File(getFilesDir(), "assets");
        builtinDir = new File(getFilesDir(), "builtin");
        projectsDir.mkdirs(); assetsDir.mkdirs(); builtinDir.mkdirs();
        extractBuiltinFonts();

        preview = new PreviewView(this, getFilesDir().getAbsolutePath(), this);
        web = new WebView(this);
        web.setBackgroundColor(0);
        web.setOverScrollMode(View.OVER_SCROLL_NEVER);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setAllowFileAccess(true);
        s.setTextZoom(100);
        s.setSupportZoom(false);
        s.setMediaPlaybackRequiresUserGesture(false);
        if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) WebView.setWebContentsDebuggingEnabled(true);
        web.setWebViewClient(new WebViewClient() {
            @Override public void onPageFinished(WebView view, String url) { pageReady = true; }
            @Override public boolean shouldOverrideUrlLoading(WebView view, String url) {
                if (url.startsWith("file:///android_asset/")) return false;
                try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); } catch (Exception ignored) { }
                return true;
            }
        });
        web.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onConsoleMessage(ConsoleMessage m) {
                android.util.Log.i("ImForgeWeb", m.message() + " (" + m.sourceId() + ":" + m.lineNumber() + ")");
                return true;
            }
        });
        web.addJavascriptInterface(new Bridge(), "Host");

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(0xFF0C0D11);
        root.addView(preview, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        root.addView(web, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        setContentView(root);
        web.loadUrl("file:///android_asset/www/index.html");
        web.requestFocus();
    }

    @Override protected void onPause() { super.onPause(); callJs("IMF.onPause&&IMF.onPause()"); preview.onPause(); web.onPause(); }
    @Override protected void onResume() { super.onResume(); preview.onResume(); web.onResume(); }
    @Override protected void onDestroy() { web.destroy(); super.onDestroy(); }

    @Override public void onBackPressed() {
        if (!pageReady) { super.onBackPressed(); return; }
        web.evaluateJavascript("(window.IMF&&IMF.onBack)?IMF.onBack():false", new ValueCallback<String>() {
            @Override public void onReceiveValue(String v) { if (!"true".equals(v)) moveTaskToBack(true); }
        });
    }

    @Override public void onNativeEvents(final String json) { callJs("IMF.onNative(" + json + ")"); }

    private void callJs(final String code) {
        runOnUiThread(new Runnable() { @Override public void run() { if (pageReady) web.evaluateJavascript("try{" + code + "}catch(e){console.log('host call failed: '+e)}", null); } });
    }
    private void toast(final String msg) { runOnUiThread(new Runnable() { @Override public void run() { Toast.makeText(MainActivity.this, msg, Toast.LENGTH_LONG).show(); } }); }

    // ---------------------------------------------------------------- files
    private void extractBuiltinFonts() {
        try {
            String[] names = getAssets().list("fonts");
            if (names == null) return;
            for (String n : names) {
                File out = new File(builtinDir, n);
                if (out.length() > 0) continue;
                try (InputStream in = getAssets().open("fonts/" + n); OutputStream os = new FileOutputStream(out)) { copy(in, os, Long.MAX_VALUE); }
            }
        } catch (IOException e) { android.util.Log.w("ImForge", "fonts: " + e); }
    }
    private static long copy(InputStream in, OutputStream out, long limit) throws IOException {
        byte[] buf = new byte[65536]; long total = 0; int n;
        while ((n = in.read(buf)) > 0) { total += n; if (total > limit) throw new IOException("file is too large"); out.write(buf, 0, n); }
        return total;
    }
    private static byte[] readAll(InputStream in, long limit) throws IOException { ByteArrayOutputStream bo = new ByteArrayOutputStream(); copy(in, bo, limit); return bo.toByteArray(); }
    /** Keeps letters, digits and a few safe characters: names come from the web UI and from imported archives. */
    private static String safeName(String name) {
        if (name == null) return "";
        name = name.replace('\\', '/');
        int slash = name.lastIndexOf('/');
        if (slash >= 0) name = name.substring(slash + 1);
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < name.length() && sb.length() < 80; i++) {
            char c = name.charAt(i);
            sb.append(Character.isLetterOrDigit(c) || c == '-' || c == '_' || c == '.' || c == ' ' || c == '(' || c == ')' ? c : '_');
        }
        String r = sb.toString().trim();
        while (r.startsWith(".")) r = r.substring(1);
        return r;
    }
    private static boolean isAssetExt(String name) {
        String n = name.toLowerCase(Locale.ROOT);
        return n.endsWith(".ttf") || n.endsWith(".otf") || n.endsWith(".png") || n.endsWith(".jpg") || n.endsWith(".jpeg") || n.endsWith(".bmp");
    }
    private String displayName(Uri uri) {
        String name = null;
        try (Cursor c = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst()) name = c.getString(0);
        } catch (Exception ignored) { }
        if (name == null) name = uri.getLastPathSegment();
        return name == null ? "file" : name;
    }

    @Override protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        final Uri uri = res == RESULT_OK && data != null ? data.getData() : null;
        if (req == REQ_EXPORT) {
            final File zip = pendingZip; pendingZip = null;
            if (uri == null || zip == null) { callJs("IMF.onExport(false,'cancelled')"); return; }
            new Thread(new Runnable() { @Override public void run() {
                try (InputStream in = new FileInputStream(zip); OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                    if (out == null) throw new IOException("cannot open the destination");
                    copy(in, out, Long.MAX_VALUE);
                    callJs("IMF.onExport(true," + JSONObject.quote(displayName(uri)) + ")");
                } catch (Exception e) { callJs("IMF.onExport(false," + JSONObject.quote(String.valueOf(e.getMessage())) + ")"); }
                zip.delete();
            } }).start();
        } else if (req == REQ_IMPORT && uri != null) {
            new Thread(new Runnable() { @Override public void run() { importFrom(uri); } }).start();
        } else if (req == REQ_ASSET && uri != null) {
            new Thread(new Runnable() { @Override public void run() {
                try {
                    String name = safeName(displayName(uri));
                    if (!isAssetExt(name)) throw new IOException("unsupported file type: " + name);
                    try (InputStream in = getContentResolver().openInputStream(uri); OutputStream out = new FileOutputStream(new File(assetsDir, name))) {
                        if (in == null) throw new IOException("cannot read the file");
                        copy(in, out, MAX_IMPORT);
                    }
                    Native.reloadAssets();
                    callJs("IMF.onAsset(" + JSONObject.quote(name) + "," + JSONObject.quote(pendingAssetKind) + ")");
                } catch (Exception e) { toast(String.valueOf(e.getMessage())); }
            } }).start();
        }
    }

    private void importFrom(Uri uri) {
        try (InputStream raw = getContentResolver().openInputStream(uri)) {
            if (raw == null) throw new IOException("cannot read the file");
            byte[] data = readAll(raw, MAX_IMPORT);
            String project = null;
            if (data.length > 4 && data[0] == 'P' && data[1] == 'K') {
                String found = null; int foundDepth = Integer.MAX_VALUE; long total = 0;
                try (ZipInputStream zin = new ZipInputStream(new java.io.ByteArrayInputStream(data))) {
                    ZipEntry e;
                    while ((e = zin.getNextEntry()) != null) {
                        if (e.isDirectory()) continue;
                        String path = e.getName().replace('\\', '/');
                        String base = safeName(path);
                        boolean isProject = base.endsWith(".imforge.json") || base.equals("imforge.json");
                        boolean isAsset = path.contains("assets/") && isAssetExt(base);
                        if (!isProject && !isAsset) continue;
                        byte[] bytes = readAll(zin, MAX_IMPORT);
                        total += bytes.length;
                        if (total > 4 * MAX_IMPORT) throw new IOException("archive is too large");
                        if (isProject) {
                            int depth = path.split("/").length;
                            if (depth < foundDepth) { foundDepth = depth; found = new String(bytes, StandardCharsets.UTF_8); }
                        } else if (!base.isEmpty()) {
                            try (OutputStream out = new FileOutputStream(new File(assetsDir, base))) { out.write(bytes); }
                        }
                    }
                }
                if (found == null) throw new IOException("no *.imforge.json inside the archive");
                project = found;
                Native.reloadAssets();
            } else project = new String(data, StandardCharsets.UTF_8);
            if (project.startsWith("\uFEFF")) project = project.substring(1);
            callJs("IMF.onImport(" + JSONObject.quote(project) + "," + JSONObject.quote(displayName(uri)) + ")");
        } catch (Exception e) {
            callJs("IMF.onImport(null," + JSONObject.quote(String.valueOf(e.getMessage())) + ")");
        }
    }

    private void addBundleDir(ZipOutputStream zos, HashSet<String> seen, String assetPath, String zipPath) throws IOException {
        AssetManager am = getAssets();
        String[] list = am.list(assetPath);
        if (list == null || list.length == 0) { addEntry(zos, seen, zipPath, am.open(assetPath)); return; }
        for (String n : list) addBundleDir(zos, seen, assetPath + "/" + n, zipPath.isEmpty() ? n : zipPath + "/" + n);
    }
    private static void addEntry(ZipOutputStream zos, HashSet<String> seen, String path, InputStream in) throws IOException {
        try {
            if (path.startsWith("/") || path.contains("..") || !seen.add(path)) return;
            zos.putNextEntry(new ZipEntry(path));
            copy(in, zos, Long.MAX_VALUE);
            zos.closeEntry();
        } finally { in.close(); }
    }
    private File buildZip(JSONObject m) throws Exception {
        File dir = new File(getCacheDir(), "export");
        dir.mkdirs();
        File[] old = dir.listFiles();
        if (old != null) for (File f : old) f.delete();
        String name = safeName(m.optString("name", "imforge-export"));
        if (name.isEmpty()) name = "imforge-export";
        File zip = new File(dir, name + ".zip");
        String rootDir = m.optString("root", "");
        JSONArray files = m.getJSONArray("files");
        HashSet<String> seen = new HashSet<String>();
        try (ZipOutputStream zos = new ZipOutputStream(new FileOutputStream(zip))) {
            for (int i = 0; i < files.length(); i++) {
                JSONObject f = files.getJSONObject(i);
                String path = rootDir + f.getString("path");
                if (f.has("text")) addEntry(zos, seen, path, new java.io.ByteArrayInputStream(f.getString("text").getBytes(StandardCharsets.UTF_8)));
                else if (f.has("bundleDir")) addBundleDir(zos, seen, "bundle/" + f.getString("bundleDir").replace("..", ""), path);
                else if (f.has("asset")) {
                    String an = safeName(f.getString("asset"));
                    File af = new File(assetsDir, an);
                    if (!af.isFile()) af = new File(builtinDir, an);
                    if (af.isFile()) addEntry(zos, seen, path, new FileInputStream(af));
                }
            }
        }
        return zip;
    }

    // ---------------------------------------------------------------- JS bridge (called on a WebView worker thread)
    private final class Bridge {
        @JavascriptInterface public void setProject(String json) { Native.setProject(json.getBytes(StandardCharsets.UTF_8)); }
        @JavascriptInterface public void setViewport(float x, float y, float w, float h) { Native.setViewport(x, y, w, h); }
        @JavascriptInterface public void touch(int action, float x, float y) { Native.touch(action, x, y); }
        @JavascriptInterface public void pinch(float cx, float cy, float scale, float dx, float dy) { Native.pinch(cx, cy, scale, dx, dy); }
        @JavascriptInterface public void setMode(int edit) { Native.setMode(edit); }
        @JavascriptInterface public void select(String id) { Native.select((id == null ? "" : id).getBytes(StandardCharsets.UTF_8)); }
        @JavascriptInterface public void fit() { Native.fit(); }
        @JavascriptInterface public void toast(String msg) { MainActivity.this.toast(msg); }
        @JavascriptInterface public String info() {
            try {
                JSONObject o = new JSONObject();
                o.put("version", getPackageManager().getPackageInfo(getPackageName(), 0).versionName);
                o.put("sdk", Build.VERSION.SDK_INT);
                o.put("device", Build.MANUFACTURER + " " + Build.MODEL);
                return o.toString();
            } catch (Exception e) { return "{}"; }
        }
        @JavascriptInterface public void showKeyboard(final boolean on) {
            runOnUiThread(new Runnable() { @Override public void run() {
                InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
                if (on) { preview.requestFocus(); imm.showSoftInput(preview, 0); }
                else { imm.hideSoftInputFromWindow(preview.getWindowToken(), 0); web.requestFocus(); }
            } });
        }

        @JavascriptInterface public String listProjects() {
            JSONArray arr = new JSONArray();
            File[] files = projectsDir.listFiles();
            if (files != null) {
                Arrays.sort(files, new java.util.Comparator<File>() { @Override public int compare(File a, File b) { return Long.compare(b.lastModified(), a.lastModified()); } });
                for (File f : files) {
                    if (!f.getName().endsWith(".json")) continue;
                    try { JSONObject o = new JSONObject(); o.put("name", f.getName().substring(0, f.getName().length() - 5)); o.put("time", f.lastModified()); o.put("size", f.length()); arr.put(o); } catch (Exception ignored) { }
                }
            }
            return arr.toString();
        }
        @JavascriptInterface public String readProject(String name) {
            File f = new File(projectsDir, safeName(name) + ".json");
            try (InputStream in = new FileInputStream(f)) { return new String(readAll(in, MAX_IMPORT), StandardCharsets.UTF_8); } catch (IOException e) { return null; }
        }
        @JavascriptInterface public boolean writeProject(String name, String json) {
            String n = safeName(name);
            if (n.isEmpty()) return false;
            File tmp = new File(projectsDir, n + ".tmp"), f = new File(projectsDir, n + ".json");
            try (OutputStream out = new FileOutputStream(tmp)) { out.write(json.getBytes(StandardCharsets.UTF_8)); } catch (IOException e) { return false; }
            return tmp.renameTo(f);
        }
        @JavascriptInterface public boolean deleteProject(String name) { return new File(projectsDir, safeName(name) + ".json").delete(); }

        @JavascriptInterface public String listAssets() {
            JSONArray arr = new JSONArray();
            try {
                File[][] sets = { builtinDir.listFiles(), assetsDir.listFiles() };
                for (int k = 0; k < 2; k++) {
                    if (sets[k] == null) continue;
                    Arrays.sort(sets[k]);
                    for (File f : sets[k]) {
                        if (!isAssetExt(f.getName())) continue;
                        String n = f.getName().toLowerCase(Locale.ROOT);
                        JSONObject o = new JSONObject();
                        o.put("name", f.getName()); o.put("size", f.length()); o.put("builtin", k == 0);
                        o.put("kind", n.endsWith(".ttf") || n.endsWith(".otf") ? "font" : "image");
                        arr.put(o);
                    }
                }
            } catch (Exception ignored) { }
            return arr.toString();
        }
        @JavascriptInterface public boolean deleteAsset(String name) { boolean ok = new File(assetsDir, safeName(name)).delete(); Native.reloadAssets(); return ok; }
        @JavascriptInterface public void pickAsset(String kind) {
            pendingAssetKind = "image".equals(kind) ? "image" : "font";
            Intent i = new Intent(Intent.ACTION_GET_CONTENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("image".equals(kind) ? "image/*" : "*/*");
            try { startActivityForResult(i, REQ_ASSET); } catch (Exception e) { MainActivity.this.toast("No file picker available"); }
        }
        @JavascriptInterface public void importProject() {
            Intent i = new Intent(Intent.ACTION_GET_CONTENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            try { startActivityForResult(i, REQ_IMPORT); } catch (Exception e) { callJs("IMF.onImport(null,'No file picker available')"); }
        }
        @JavascriptInterface public void exportZip(String manifestJson) {
            try {
                JSONObject m = new JSONObject(manifestJson);
                File zip = buildZip(m);
                pendingZip = zip;
                Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("application/zip");
                i.putExtra(Intent.EXTRA_TITLE, zip.getName());
                startActivityForResult(i, REQ_EXPORT);
            } catch (Exception e) {
                callJs("IMF.onExport(false," + JSONObject.quote(String.valueOf(e.getMessage())) + ")");
            }
        }
    }
}
