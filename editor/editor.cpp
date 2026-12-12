// editor.cpp - the ImForge editor core: two ImGui contexts (editor UI + live preview), input routing,
// preview gestures, layout for portrait and landscape, project files.
#include "editor_internal.h"
#include <atomic>
#include <time.h>
#include <math.h>
#include <stdarg.h>
#include <algorithm>

void ImForgeAssertFail(const char* expr, const char* file, int line) {
    static int count = 0; if (count++ > 30) return;
    const char* f = strrchr(file, '/'); char buf[512]; snprintf(buf, sizeof(buf), "imgui: %s (%s:%d)", expr, f ? f + 1 : file, line);
    Ed::Log(buf);
}

namespace Ed {
State S;

// ============================================================ host plumbing
struct InEv { int kind, action, pointer; float x, y, z; std::string a, b, c; bool flag; };
enum { Ev_Touch = 0, Ev_Wheel, Ev_Text, Ev_Key, Ev_Clipboard, Ev_Picked, Ev_Saved, Ev_Back, Ev_Pause, Ev_Edited };
void SetCodeFromHost(const std::string& text);
static std::mutex gInMu; static std::vector<InEv> gInbox;
static std::atomic<bool> gCanBack(false);
static void Push(const InEv& e) { std::lock_guard<std::mutex> lk(gInMu); if (gInbox.size() < 4096) gInbox.push_back(e); }
void Cmd(const std::string& c) { std::lock_guard<std::mutex> lk(S.cmdMu); if (S.commands.size() < 64) S.commands.push_back(c); }
void Log(const char* msg) {
    static std::mutex mu; std::lock_guard<std::mutex> lk(mu);
    if (!S.console.empty() && S.console.back() == msg) return;
    S.console.push_back(msg); if (S.console.size() > 300) S.console.erase(S.console.begin(), S.console.begin() + 100);
}
static double Now() { timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9; }
static void UseEd() { ImGui::SetCurrentContext(S.ed); ImX::SetContext(&S.xed); }
static void UsePv() { ImGui::SetCurrentContext(S.pv); ImX::SetContext(&S.xpv); }

// ============================================================ project files
std::string ProjectPath(const std::string& name) { return S.dataDir + "/projects/" + ZipIO::SafeName(name) + ".json"; }
std::vector<ZipIO::DirItem> ProjectList() {
    std::vector<ZipIO::DirItem> all = ZipIO::ListDir(S.dataDir + "/projects"), out;
    for (size_t i = 0; i < all.size(); i++) if (!all[i].dir && ZipIO::Ext(all[i].name) == "json") { all[i].name = all[i].name.substr(0, all[i].name.size() - 5); out.push_back(all[i]); }
    std::sort(out.begin(), out.end(), [](const ZipIO::DirItem& a, const ZipIO::DirItem& b) { return a.mtime > b.mtime; });
    return out;
}
static std::string UniqueProjectName(const std::string& base) {
    std::string b = ZipIO::SafeName(base); if (b.empty()) b = "Menu";
    std::string n = b; for (int i = 2; ZipIO::Exists(ProjectPath(n)); i++) { char s[16]; snprintf(s, sizeof(s), " %d", i); n = b + s; }
    return n;
}
void SaveSettings() {
    JVal s = JVal::MakeObj(); s.setStr("lang", UI::ru ? "ru" : "en"); s.setStr("last", S.doc.name); s.setNum("uiScale", S.uiScale); s.setNum("panelFrac", S.panelFrac);
    JVal e = JVal::MakeObj(); e.setBool("lua", S.exportOpt.lua); e.setBool("embedFonts", S.exportOpt.embedFonts); e.setBool("jsonRuntime", S.exportOpt.jsonRuntime); e.setBool("imgui", S.exportOpt.imguiSources);
    e.setBool("luaSources", S.exportOpt.luaSources); e.setBool("example", S.exportOpt.example); s.set("export", e);
    ZipIO::WriteFile(S.dataDir + "/settings.json", ImForge::JDump(s, 1));
}
void SaveNow() {
    if (S.doc.name.empty()) return;
    S.doc.root.setStr("name", S.doc.name);
    if (ZipIO::WriteFile(ProjectPath(S.doc.name), S.doc.Serialize())) S.doc.unsaved = false; else Log("cannot save the project");
}
static void AfterLoad() {
    S.sel.clear(); S.play = false; S.autoFit = true; S.collapsed.clear(); S.doc.dirty = true; S.pvFontsDirty = true;
    std::string ns = S.doc.Options().str("ns", "Menu"); S.exportOpt.ns = ns;
    SaveSettings();
}
void NewProject(int tpl) {
    if (S.doc.unsaved) SaveNow();
    const Doc::Named& info = Doc::TemplateInfo(tpl < 0 || tpl >= Doc::TemplateCount() ? 0 : tpl);
    std::string name = UniqueProjectName(tpl == 0 ? (UI::ru ? "Меню" : "Menu") : (UI::ru ? info.ru : info.en));
    S.doc.Load(Doc::MakeTemplate(tpl, UI::ru), name); S.doc.unsaved = true; SaveNow(); AfterLoad();
}
bool OpenProject(const std::string& name) {
    std::string text; JVal r;
    if (!ZipIO::ReadFile(ProjectPath(name), text) || !ImForge::JParse(text.c_str(), text.size(), r, 0) || r.t != JVal::Obj) return false;
    if (S.doc.unsaved) SaveNow();
    S.doc.Load(r, ZipIO::SafeName(name)); AfterLoad(); return true;
}
static bool IsFontExt(const std::string& e) { return e == "ttf" || e == "otf"; }
static bool IsImageExt(const std::string& e) { return e == "png" || e == "jpg" || e == "jpeg" || e == "bmp"; }
static bool WantImport(const std::string& path, void*) {
    std::string base = path.substr(path.find_last_of('/') == std::string::npos ? 0 : path.find_last_of('/') + 1), ext = ZipIO::Ext(base);
    if (base == "imforge.json" || (base.size() > 13 && base.compare(base.size() - 13, 13, ".imforge.json") == 0)) return true;
    return path.find("assets/") != std::string::npos && (IsFontExt(ext) || IsImageExt(ext));
}
bool ImportFile(const std::string& path, const std::string& display, std::string* err) {
    std::string json;
    if (ZipIO::IsZip(path)) {
        std::vector<ZipIO::Entry> files; std::string zerr;
        if (!ZipIO::ReadZip(path, WantImport, 0, files, &zerr)) { if (err) *err = zerr; return false; }
        int best = -1; size_t bestDepth = 9999;
        for (size_t i = 0; i < files.size(); i++) if (ZipIO::Ext(files[i].path) == "json") { size_t depth = (size_t)std::count(files[i].path.begin(), files[i].path.end(), '/'); if (depth < bestDepth) { bestDepth = depth; best = (int)i; } }
        if (best < 0) { if (err) *err = TR("No ImForge project (*.imforge.json) inside the archive", "В архиве нет проекта ImForge (*.imforge.json)"); return false; }
        json = files[(size_t)best].data;
        ZipIO::MakeDirs(S.dataDir + "/assets");
        for (size_t i = 0; i < files.size(); i++) if (ZipIO::Ext(files[i].path) != "json") { std::string n = ZipIO::SafeName(files[i].path); if (!n.empty()) ZipIO::WriteFile(S.dataDir + "/assets/" + n, files[i].data); }
    } else if (!ZipIO::ReadFile(path, json, 16u * 1024u * 1024u)) { if (err) *err = TR("Cannot read the file", "Не удалось прочитать файл"); return false; }
    if (json.size() >= 3 && (unsigned char)json[0] == 0xEF && (unsigned char)json[1] == 0xBB && (unsigned char)json[2] == 0xBF) json.erase(0, 3);
    JVal r; std::string perr;
    if (!ImForge::JParse(json.c_str(), json.size(), r, &perr) || r.t != JVal::Obj || !r.get("nodes") || r.get("nodes")->t != JVal::Arr) { if (err) *err = TR("This is not an ImForge project", "Это не проект ImForge"); return false; }
    std::string name = r.str("name", "");
    if (name.empty()) { name = display; size_t dot = name.find('.'); if (dot != std::string::npos) name = name.substr(0, dot); }
    if (S.doc.unsaved) SaveNow();
    S.doc.Load(r, UniqueProjectName(name)); S.doc.unsaved = true; SaveNow(); AfterLoad(); ReloadAssets();
    return true;
}
std::vector<std::string> AssetDirs() { std::vector<std::string> d; d.push_back(S.dataDir + "/assets"); d.push_back(S.bundleDir + "/fonts"); return d; }
std::vector<std::string> AssetFiles(bool fonts) {
    std::vector<std::string> out;
    if (fonts) { std::vector<ZipIO::DirItem> b = ZipIO::ListDir(S.bundleDir + "/fonts"); for (size_t i = 0; i < b.size(); i++) if (IsFontExt(ZipIO::Ext(b[i].name)) && b[i].name.find("fa-solid") == std::string::npos) out.push_back(b[i].name); }
    std::vector<ZipIO::DirItem> a = ZipIO::ListDir(S.dataDir + "/assets");
    for (size_t i = 0; i < a.size(); i++) { std::string e = ZipIO::Ext(a[i].name); if ((fonts ? IsFontExt(e) : IsImageExt(e)) && std::find(out.begin(), out.end(), a[i].name) == out.end()) out.push_back(a[i].name); }
    return out;
}
void DoExport(bool share) {
    std::vector<ZipIO::Entry> files; Codegen::Output out; std::string err;
    S.exportOpt.ns = S.doc.Options().str("ns", "Menu");
    if (!Codegen::BuildArchive(S.doc, S.exportOpt, S.bundleDir, AssetDirs(), files, out, &err)) { UI::Toast(err.c_str(), 3); return; }
    ZipIO::MakeDirs(S.dataDir + "/export");
    std::string name = ZipIO::SafeName(S.doc.name); if (name.empty()) name = "imforge-menu"; name += ".zip";
    std::string path = S.dataDir + "/export/" + name;
    if (!ZipIO::WriteZip(path, files, &err)) { UI::Toast(err.c_str(), 3); return; }
    S.exportZip = path; SaveSettings();
    Cmd(std::string(share ? "share " : "save ") + path + "\t" + name);
}

// ============================================================ selection and actions
void Select(const std::string& id, bool reveal) {
    S.sel = id; S.revealSel = reveal;
    if (S.P) ImForge::SetSelection(S.P, id.c_str());
    // expand the ancestors in the tree panel
    std::string cur = id;
    for (int guard = 0; guard < 64 && !cur.empty(); guard++) { JVal* arr; int idx; JVal* parent; if (!S.doc.Locate(cur, &arr, &idx, &parent) || !parent) break; cur = Doc::NodeId(*parent); S.collapsed.erase(cur); }
}
static const char* LocErr(const std::string& e) {
    if (!UI::ru) return e.c_str();
    static const char* const map[][2] = { { "Add a window first", "Сначала добавьте окно" }, { "Select a tab bar first", "Сначала выберите панель вкладок" }, { "Select a sidebar first", "Сначала выберите сайдбар" },
        { "Select a menu bar first", "Сначала выберите строку меню" }, { "Select a menu or popup first", "Сначала выберите меню или попап" }, { "Select a window first", "Сначала выберите окно" },
        { "Cannot be placed here", "Сюда поместить нельзя" }, { "Clipboard does not hold widgets", "В буфере нет виджетов" }, { "These widgets cannot be nested like this", "Эти виджеты нельзя так вложить" }, { "Nothing to paste", "Нечего вставлять" } };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) if (e == map[i][0]) return map[i][1];
    return e.c_str();
}
bool CanAdd(const char* type) {
    if (!strcmp(type, "Window")) return true;
    JVal* s = S.doc.Find(S.sel);
    if (!s) { JVal& nodes = S.doc.Nodes(); for (size_t i = 0; i < nodes.a.size() && !s; i++) if (!strcmp(Doc::NodeType(nodes.a[i]), "Window")) s = &nodes.a[i]; if (!s) return false; }
    if (Doc::CanContain(Doc::NodeType(*s), type)) return true;
    std::string cur = Doc::NodeId(*s);
    for (int guard = 0; guard < 64; guard++) { JVal* arr; int idx; JVal* parent; if (!S.doc.Locate(cur, &arr, &idx, &parent)) return false; if (Doc::CanContain(parent ? Doc::NodeType(*parent) : 0, type)) return true; if (!parent) return false; cur = Doc::NodeId(*parent); }
    return false;
}
void ActAdd(const char* type) {
    std::string err, id = S.doc.Add(type, S.sel, &err);
    if (id.empty()) { UI::Toast(LocErr(err), 2); return; }
    S.doc.Checkpoint(); Select(id);
    const Doc::TypeDef* td = Doc::FindType(type);
    if (td) { char b[160]; snprintf(b, sizeof(b), "%s: %s", TR("Added", "Добавлено"), UI::ru ? td->ru : td->en); UI::Toast(b, 1); }
}
void ActSnippet(int i) {
    std::string err, id = S.doc.InsertJson(Doc::SnippetJson(i, UI::ru), S.sel, &err);
    if (id.empty()) { UI::Toast(LocErr(err), 2); return; }
    S.doc.Checkpoint(); Select(id); UI::Toast(TR("Block added", "Блок добавлен"), 1);
}
void ActDelete() { if (S.sel.empty()) return; std::string next = S.doc.Remove(S.sel); S.doc.Checkpoint(); Select(next, false); }
void ActDuplicate() { if (S.sel.empty()) return; std::string err, id = S.doc.Duplicate(S.sel, &err); if (!id.empty()) { S.doc.Checkpoint(); Select(id); } }
void ActMove(int dir) { if (S.doc.Move(S.sel, dir)) { S.doc.Checkpoint(); S.revealSel = true; } }
void ActIndent(bool in) { if (in ? S.doc.Indent(S.sel) : S.doc.Outdent(S.sel)) { S.doc.Checkpoint(); Select(S.sel); } else UI::Toast(TR("Cannot move there", "Туда переместить нельзя"), 2); }
void ActCopy(bool cut) {
    if (S.sel.empty()) return;
    S.nodeClip = S.doc.CopyJson(S.sel); Cmd("clip " + S.nodeClip); S.clipboard = S.nodeClip;
    if (cut) ActDelete();
    UI::Toast(cut ? TR("Cut", "Вырезано") : TR("Copied", "Скопировано"), 0);
}
void ActPaste() {
    std::string src = !S.clipboard.empty() && S.clipboard[0] == '[' ? S.clipboard : S.nodeClip;
    if (src.empty()) { UI::Toast(TR("Clipboard is empty", "Буфер пуст"), 2); return; }
    std::string err, id = S.doc.InsertJson(src, S.sel, &err);
    if (id.empty()) { UI::Toast(LocErr(err), 2); return; }
    S.doc.Checkpoint(); Select(id);
}
void OpenCode(const std::string& nodeId, const char* key, int lang, const std::string& title) {
    S.codeNode = nodeId; S.codeKey = key; S.codeLang = lang; S.codeTitle = title; S.codeLoaded = false; S.shCode = true;
}
void SetPlay(bool play) {
    S.play = play; if (S.P) ImForge::SetEditMode(S.P, !play);
    if (S.pv) { S.pv->IO.AddMouseButtonEvent(0, false); S.pv->IO.AddMousePosEvent(-FLT_MAX, -FLT_MAX); }
}

// ============================================================ preview
static void HostLog(const char* m) { Log(m); }
static ImTextureID HostImage(const char* src, int* w, int* h) {
    std::map<std::string, Tex>::iterator it = S.images.find(src);
    if (it == S.images.end()) {
        Tex t = { 0, 0, 0 }; std::string n = ZipIO::SafeName(src);
        if (!n.empty()) t.id = Gfx::LoadImage((S.dataDir + "/assets/" + n).c_str(), &t.w, &t.h);
        it = S.images.insert(std::make_pair(std::string(src), t)).first;
    }
    if (w) *w = it->second.w; if (h) *h = it->second.h;
    return (ImTextureID)(intptr_t)it->second.id;
}
void ReloadAssets() {
    for (std::map<std::string, Tex>::iterator it = S.images.begin(); it != S.images.end(); ++it) Gfx::DeleteTexture(it->second.id);
    S.images.clear(); S.pvFontsDirty = true;
}
static std::string FontKey(ImForge::Project* P) {
    std::string k = ImForge::DefaultFontId(P); std::vector<ImForge::FontSpec>& f = ImForge::Fonts(P); char b[64];
    for (size_t i = 0; i < f.size(); i++) { snprintf(b, sizeof(b), "|%.1f|%d%d|", f[i].size, f[i].cyrillic, f[i].latinExt); k += f[i].id + ":" + f[i].file + b; }
    return k;
}
void FitView() {
    float cw = 1280, ch = 720; if (S.P) ImForge::GetCanvas(S.P, &cw, &ch, 0, 0);
    float vw = S.L.view.GetWidth(), vh = S.L.view.GetHeight(); if (vw < 8 || vh < 8) return;
    float z = ImMin(vw / cw, vh / ch) * 0.94f; if (z < 0.05f) z = 0.05f;
    S.zoom = z; S.panX = (vw - cw * z) * 0.5f; S.panY = (vh - ch * z) * 0.5f; S.autoFit = true;
}
static void SyncPreview() {
    if (!S.doc.dirty && S.P) return;
    S.doc.dirty = false; S.lastChange = S.now;
    std::string json = S.doc.Serialize(), err;
    UsePv();
    ImForge::Project* np = ImForge::Load(json.c_str(), &err, S.P);
    if (np) {
        float ow = 0, oh = 0, nw = 0, nh = 0; if (S.P) ImForge::GetCanvas(S.P, &ow, &oh, 0, 0);
        ImForge::Destroy(S.P); S.P = np;
        ImForge::Host host; host.log = HostLog; host.loadImage = HostImage; ImForge::SetHost(S.P, host);
        ImForge::ApplyTheme(S.P); ImForge::SetEditMode(S.P, !S.play);
        if (!S.sel.empty() && !S.doc.Find(S.sel)) S.sel.clear();
        ImForge::SetSelection(S.P, S.sel.c_str());
        if (FontKey(S.P) != S.pvFontKey) S.pvFontsDirty = true;
        else { std::vector<ImForge::FontSpec>& f = ImForge::Fonts(S.P); for (size_t i = 0; i < f.size(); i++) { std::map<std::string, ImFont*>::iterator it = S.pvFonts.find(f[i].id); if (it != S.pvFonts.end()) ImForge::SetFont(S.P, f[i].id.c_str(), it->second); } }
        ImForge::GetCanvas(S.P, &nw, &nh, 0, 0); if ((nw != ow || nh != oh) && S.autoFit) FitView();
    } else Log(("project error: " + err).c_str());
    UseEd();
}
static void RebuildPreviewFonts(float density) {
    ImGuiIO& io = ImGui::GetIO(); io.Fonts->Clear();
    std::string dirs = S.dataDir + "/assets/;" + S.bundleDir + "/fonts/";
    if (S.P) ImForge::BuildFonts(S.P, dirs.c_str(), density);
    else { ImFontConfig cfg; cfg.SizePixels = 13.0f * density; io.Fonts->AddFontDefault(&cfg); io.FontGlobalScale = 1.0f / density; }
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    if ((w > Gfx::MaxTextureSize() || h > Gfx::MaxTextureSize()) && density > 1.0f) { RebuildPreviewFonts(1.0f); return; }
    Gfx::UploadFontAtlas(io.Fonts, &S.pvTex);
    S.pvFonts.clear();
    if (S.P) { std::vector<ImForge::FontSpec>& f = ImForge::Fonts(S.P); for (size_t i = 0; i < f.size(); i++) S.pvFonts[f[i].id] = f[i].font; S.pvFontKey = FontKey(S.P); }
    S.pvDensity = density; S.pvFontsDirty = false;
}
static ImVec2 ToCanvas(float x, float y) { return ImVec2((x - S.L.view.Min.x - S.panX) / S.zoom, (y - S.L.view.Min.y - S.panY) / S.zoom); }
static void ZoomAt(float cx, float cy, float scale, float dx, float dy) {
    float nz = ImClamp(S.zoom * scale, 0.08f, 8.0f), lx = cx - S.L.view.Min.x, ly = cy - S.L.view.Min.y, k = nz / S.zoom;
    S.panX = lx - (lx - S.panX) * k + dx; S.panY = ly - (ly - S.panY) * k + dy; S.zoom = nz; S.autoFit = false;
}
// ---- edit mode gestures: tap selects, drag moves windows and absolute widgets, the corner handle resizes, anything else pans
enum { G_None = 0, G_Move, G_Resize, G_Pan };
static struct Gesture { int mode; std::string id; ImVec2 down, downPx; float geom[4]; bool moved; } G = { G_None, "", ImVec2(), ImVec2(), { 0, 0, 0, 0 }, false };
static void EditTouch(int action, float x, float y) {
    if (!S.P) return;
    ImVec2 c = ToCanvas(x, y); float slop = D(9);
    if (action == App::TouchDown) {
        G.moved = false; G.down = c; G.downPx = ImVec2(x, y); G.mode = G_Pan; G.id.clear();
        bool isWin = false, isAbs = false; float g[4];
        const ImForge::NodeRect* sr = S.sel.empty() ? 0 : ImForge::FindRect(S.P, S.sel.c_str());
        float hr = D(22) / S.zoom;
        if (sr && ImForge::GetNodeGeom(S.P, S.sel.c_str(), &g[0], &g[1], &g[2], &g[3], &isWin, &isAbs) && (isWin || isAbs) && fabsf(c.x - sr->max.x) < hr && fabsf(c.y - sr->max.y) < hr) {
            G.mode = G_Resize; G.id = S.sel; G.geom[0] = g[0]; G.geom[1] = g[1]; G.geom[2] = sr->max.x - sr->min.x; G.geom[3] = sr->max.y - sr->min.y; return;
        }
        std::string id = ImForge::HitTest(S.P, c);
        if (id.empty()) return;
        if (id != S.sel) Select(id);
        if (ImForge::GetNodeGeom(S.P, id.c_str(), &g[0], &g[1], &g[2], &g[3], &isWin, &isAbs) && (isWin || isAbs)) { G.mode = G_Move; G.id = id; for (int i = 0; i < 4; i++) G.geom[i] = g[i]; }
        else G.id = id;
    } else if (action == App::TouchMove) {
        float dxp = x - G.downPx.x, dyp = y - G.downPx.y;
        if (!G.moved && dxp * dxp + dyp * dyp > slop * slop) G.moved = true;
        if (!G.moved) return;
        float dx = c.x - G.down.x, dy = c.y - G.down.y;
        if (G.mode == G_Move) ImForge::SetNodeGeom(S.P, G.id.c_str(), floorf(G.geom[0] + dx + 0.5f), floorf(G.geom[1] + dy + 0.5f), G.geom[2], G.geom[3]);
        else if (G.mode == G_Resize) ImForge::SetNodeGeom(S.P, G.id.c_str(), G.geom[0], G.geom[1], ImMax(16.0f, floorf(G.geom[2] + dx + 0.5f)), ImMax(16.0f, floorf(G.geom[3] + dy + 0.5f)));
        else if (G.mode == G_Pan) { S.panX += x - G.downPx.x; S.panY += y - G.downPx.y; G.downPx = ImVec2(x, y); S.autoFit = false; }
    } else {
        if (action == App::TouchUp && G.moved && (G.mode == G_Move || G.mode == G_Resize)) {
            float g[4]; JVal* n = S.doc.Find(G.id);
            if (n && ImForge::GetNodeGeom(S.P, G.id.c_str(), &g[0], &g[1], &g[2], &g[3], 0, 0)) {
                JVal& p = Doc::NodeProps(*n); p.setNum("x", g[0]); p.setNum("y", g[1]);
                if (G.mode == G_Resize) { p.setNum("w", g[2]); p.setNum("h", g[3]); }
                S.doc.Touch(); S.doc.Checkpoint();
            }
        } else if (action == App::TouchUp && !G.moved && G.mode == G_Pan && G.id.empty() && !S.sel.empty()) Select("", false);
        G.mode = G_None;
    }
}
static bool gPvDown = false; static int gPvClear = 0;
static void PlayTouch(int action, float x, float y) {
    ImGuiIO& io = S.pv->IO; ImVec2 c = ToCanvas(x, y);
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    if (action == App::TouchDown) { io.AddMousePosEvent(c.x, c.y); io.AddMouseButtonEvent(0, true); gPvDown = true; gPvClear = 0; }
    else if (action == App::TouchMove) io.AddMousePosEvent(c.x, c.y);
    else { io.AddMousePosEvent(c.x, c.y); io.AddMouseButtonEvent(0, false); gPvDown = false; gPvClear = 3; }
}
// The runtime's hit test and geometry calls look at the windows of the current ImGui context: that has to be the preview's.
static void PreviewTouch(int action, float x, float y) { if (S.play) { PlayTouch(action, x, y); return; } UsePv(); EditTouch(action, x, y); UseEd(); }
static void DrawCanvasBackground(float cw, float ch, const float bg[4], int kind) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(bg[0], bg[1], bg[2], 1.0f));
    if (kind == 0) {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(cw, ch), IM_COL32(38, 40, 48, 255)); float s = 24.0f;
        for (int y = 0; (float)y * s < ch && y < 200; y++) for (int x = (y & 1); (float)x * s < cw && x < 400; x += 2) dl->AddRectFilled(ImVec2((float)x * s, (float)y * s), ImVec2(ImMin(cw, (float)x * s + s), ImMin(ch, (float)y * s + s)), IM_COL32(48, 51, 60, 255));
    } else if (kind == 2) {      // a stand-in for a game frame, to judge transparency and contrast
        ImU32 sky = ImX::MixU32(col, IM_COL32(84, 132, 214, 255), 0.6f), ground = ImX::MixU32(col, IM_COL32(58, 92, 70, 255), 0.55f), dark = ImX::MixU32(col, IM_COL32(18, 22, 32, 255), 0.6f);
        float hz = ch * 0.62f;
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(cw, hz), sky, sky, col, col);
        dl->AddRectFilledMultiColor(ImVec2(0, hz), ImVec2(cw, ch), ground, ground, dark, dark);
        for (int i = 0; i < 7; i++) { float x = cw * (0.05f + 0.14f * (float)i), h = ch * (0.12f + 0.07f * (float)((i * 5) % 4)); dl->AddRectFilled(ImVec2(x, hz - h), ImVec2(x + cw * 0.085f, hz), ImX::MixU32(col, IM_COL32(30, 36, 54, 255), 0.75f)); }
        dl->AddCircleFilled(ImVec2(cw * 0.82f, ch * 0.2f), ch * 0.06f, IM_COL32(255, 236, 190, 200), 32);
    } else dl->AddRectFilled(ImVec2(0, 0), ImVec2(cw, ch), col);
    dl->AddRect(ImVec2(-1, -1), ImVec2(cw + 1, ch + 1), IM_COL32(255, 255, 255, 46), 0, 0, 1.0f / S.zoom);
}
static void DrawSelectionOverlay() {
    if (!S.P || S.play || S.sel.empty()) return;
    const ImForge::NodeRect* r = ImForge::FindRect(S.P, S.sel.c_str()); if (!r) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList(); float t = ImMax(0.4f, UI::dp / S.zoom);
    ImU32 acc = IM_COL32(255, 170, 40, 255);
    ImVec2 a(r->min.x - 2 * t, r->min.y - 2 * t), b(r->max.x + 2 * t, r->max.y + 2 * t);
    dl->AddRect(a, b, IM_COL32(0, 0, 0, 120), 3 * t, 0, 3.5f * t); dl->AddRect(a, b, acc, 3 * t, 0, 1.8f * t);
    bool isWin = false, isAbs = false;
    if (ImForge::GetNodeGeom(S.P, S.sel.c_str(), 0, 0, 0, 0, &isWin, &isAbs) && (isWin || isAbs)) { dl->AddCircleFilled(b, 9 * t, IM_COL32(0, 0, 0, 140), 20); dl->AddCircleFilled(b, 7 * t, acc, 20); dl->AddCircleFilled(b, 3 * t, IM_COL32(255, 255, 255, 255), 12); }
}
static void PreviewFrame(float dt) {
    UsePv();
    ImGuiIO& io = ImGui::GetIO();
    if (S.zoom != S.lastZoom) { S.lastZoom = S.zoom; S.zoomStable = S.now; }
    float want = ImClamp(S.zoom, 1.0f, 3.0f);
    if (S.pvFontsDirty || (fabsf(want - S.pvDensity) > 0.12f * S.pvDensity && S.now - S.zoomStable > 0.35)) RebuildPreviewFonts(want);
    float cw = 1280, ch = 720, bg[4] = { 0.1f, 0.1f, 0.12f, 1 }; int bgKind = 1;
    if (S.P) ImForge::GetCanvas(S.P, &cw, &ch, bg, &bgKind);
    io.DisplaySize = ImVec2(cw, ch); io.DisplayFramebufferScale = ImVec2(1, 1); io.DeltaTime = dt;
    if (gPvClear > 0 && !gPvDown && --gPvClear == 0) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    ImGui::NewFrame();
    DrawCanvasBackground(cw, ch, bg, bgKind);
    if (S.P) ImForge::Render(S.P);
    DrawSelectionOverlay();
    ImGui::Render();
    UseEd();
}

// ============================================================ input routing
static struct Pointers { bool down[2]; float x[2], y[2]; int primary, owner; bool pinch, ignore, hover; float dist, cx, cy; int clearMouse; } Pt = { { false, false }, { 0, 0 }, { 0, 0 }, 0, 0, false, false, false, 0, 0, 0, 0 };
static bool EditorCovers(ImVec2 p) {
    ImGuiContext& g = *S.ed;
    if (g.OpenPopupStack.Size > 0) return true;
    for (int i = 0; i < g.Windows.Size; i++) { ImGuiWindow* w = g.Windows[i]; if ((w->Active || w->WasActive) && !w->Hidden && !w->IsFallbackWindow && !(w->Flags & ImGuiWindowFlags_ChildWindow) && w->Rect().Contains(p)) return true; }
    return false;
}
static void OnTouch(const InEv& e) {
    ImGuiIO& eio = S.ed->IO; int p = e.pointer; float x = e.x, y = e.y;
    if (e.action == App::Hover) { Pt.hover = true; if (!Pt.down[0] && !Pt.down[1]) { eio.AddMouseSourceEvent(ImGuiMouseSource_Mouse); eio.AddMousePosEvent(x, y); } return; }
    if (p < 0 || p > 1) return;
    int o = 1 - p;
    if (e.action == App::TouchDown) {
        Pt.down[p] = true; Pt.x[p] = x; Pt.y[p] = y;
        if (!Pt.down[o]) {
            Pt.primary = p; Pt.ignore = false; Pt.pinch = false;
            Pt.owner = (S.L.view.Contains(ImVec2(x, y)) && !EditorCovers(ImVec2(x, y))) ? 2 : 1;
            if (Pt.owner == 1) { eio.AddMouseSourceEvent(Pt.hover ? ImGuiMouseSource_Mouse : ImGuiMouseSource_TouchScreen); eio.AddMousePosEvent(x, y); eio.AddMouseButtonEvent(0, true); Pt.clearMouse = 0; }
            else { if (S.ed->ActiveId) { ImGuiContext* cur = ImGui::GetCurrentContext(); ImGui::SetCurrentContext(S.ed); ImGui::ClearActiveID(); ImGui::SetCurrentContext(cur); } PreviewTouch(App::TouchDown, x, y); }
        } else if (Pt.owner == 2 && !Pt.ignore && !Pt.pinch) {
            PreviewTouch(App::TouchCancel, Pt.x[o], Pt.y[o]); Pt.pinch = true;
            Pt.dist = ImMax(8.0f, sqrtf((Pt.x[0] - Pt.x[1]) * (Pt.x[0] - Pt.x[1]) + (Pt.y[0] - Pt.y[1]) * (Pt.y[0] - Pt.y[1]))); Pt.cx = (Pt.x[0] + Pt.x[1]) * 0.5f; Pt.cy = (Pt.y[0] + Pt.y[1]) * 0.5f;
        }
        return;
    }
    if (!Pt.down[p]) return;
    if (e.action == App::TouchMove) {
        Pt.x[p] = x; Pt.y[p] = y;
        if (Pt.pinch) {
            float nd = ImMax(8.0f, sqrtf((Pt.x[0] - Pt.x[1]) * (Pt.x[0] - Pt.x[1]) + (Pt.y[0] - Pt.y[1]) * (Pt.y[0] - Pt.y[1]))), ncx = (Pt.x[0] + Pt.x[1]) * 0.5f, ncy = (Pt.y[0] + Pt.y[1]) * 0.5f;
            ZoomAt(ncx, ncy, nd / Pt.dist, ncx - Pt.cx, ncy - Pt.cy); Pt.dist = nd; Pt.cx = ncx; Pt.cy = ncy; return;
        }
        if (Pt.ignore || p != Pt.primary) return;
        if (Pt.owner == 1) eio.AddMousePosEvent(x, y); else if (Pt.owner == 2) PreviewTouch(App::TouchMove, x, y);
        return;
    }
    Pt.down[p] = false;
    if (Pt.pinch) { Pt.pinch = false; Pt.ignore = Pt.down[o]; if (!Pt.down[o]) Pt.owner = 0; return; }
    if (Pt.ignore) { if (!Pt.down[o]) { Pt.ignore = false; Pt.owner = 0; } return; }
    if (p != Pt.primary) return;
    if (Pt.owner == 1) { eio.AddMousePosEvent(x, y); eio.AddMouseButtonEvent(0, false); if (!Pt.hover) Pt.clearMouse = 3; }
    else if (Pt.owner == 2) PreviewTouch(e.action == App::TouchCancel ? App::TouchCancel : App::TouchUp, x, y);
    Pt.owner = 0;
}
static bool HandleBack() {
    UseEd();
    if (S.confirm) { S.confirm = 0; return true; }
    if (S.ed->OpenPopupStack.Size > 0) {
        if (S.shCode) S.shCode = false; else if (S.shCodeView) S.shCodeView = false; else if (S.shExport) S.shExport = false; else if (S.shNew) S.shNew = false;
        else if (S.shProjects) S.shProjects = false; else if (S.shAbout) S.shAbout = false; else if (S.shMenu) S.shMenu = false;
        else ImGui::ClosePopupToLevel(S.ed->OpenPopupStack.Size - 1, true);
        return true;
    }
    if (S.ed->IO.WantTextInput) { ImGui::ClearActiveID(); return true; }
    if (S.play) { SetPlay(false); return true; }
    if (!S.sel.empty()) { Select("", false); return true; }
    return false;
}
static void Dispatch(const InEv& e) {
    static const ImGuiKey keys[App::KeyCount] = { ImGuiKey_Backspace, ImGuiKey_Enter, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_Delete, ImGuiKey_Tab, ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_Home, ImGuiKey_End, ImGuiKey_Escape };
    bool toPv = S.play && !S.ed->IO.WantTextInput && S.pv->IO.WantTextInput;
    switch (e.kind) {
    case Ev_Touch: OnTouch(e); break;
    case Ev_Wheel: if (S.L.view.Contains(ImVec2(e.x, e.y)) && !EditorCovers(ImVec2(e.x, e.y))) ZoomAt(e.x, e.y, e.z > 0 ? 1.12f : 1.0f / 1.12f, 0, 0); else S.ed->IO.AddMouseWheelEvent(0, e.z); break;
    case Ev_Text: (toPv ? S.pv : S.ed)->IO.AddInputCharactersUTF8(e.a.c_str()); break;
    case Ev_Key: if (e.action >= 0 && e.action < App::KeyCount) (toPv ? S.pv : S.ed)->IO.AddKeyEvent(keys[e.action], e.flag); break;
    case Ev_Clipboard: S.clipboard = e.a; break;
    case Ev_Picked: {
        if (e.b.empty()) break;
        if (e.a == "project") { std::string err; if (ImportFile(e.b, e.c, &err)) { UI::Toast(TR("Project imported", "Проект импортирован"), 1); S.shMenu = S.shProjects = false; } else UI::Toast(err.c_str(), 3); }
        else {
            std::string name = ZipIO::SafeName(e.c), ext = ZipIO::Ext(name); bool font = e.a == "font";
            if (font ? !IsFontExt(ext) : !IsImageExt(ext)) { UI::Toast(font ? TR("Pick a .ttf or .otf file", "Выберите файл .ttf или .otf") : TR("Pick a PNG, JPEG or BMP image", "Выберите изображение PNG, JPEG или BMP"), 3); break; }
            ZipIO::MakeDirs(S.dataDir + "/assets");
            if (!ZipIO::CopyFile(e.b, S.dataDir + "/assets/" + name)) { UI::Toast(TR("Cannot copy the file", "Не удалось скопировать файл"), 3); break; }
            if (font) { S.doc.AddFont(name, 18); S.doc.Checkpoint(); }
            else if (JVal* n = S.doc.Find(S.sel)) { if (!strcmp(Doc::NodeType(*n), "Image")) { Doc::NodeProps(*n).setStr("src", name); S.doc.Touch(); S.doc.Checkpoint(); } }
            ReloadAssets(); S.doc.dirty = true; UI::Toast((std::string(TR("Added: ", "Добавлено: ")) + name).c_str(), 1);
        }
        break; }
    case Ev_Saved: if (e.flag) UI::Toast((std::string(TR("Saved: ", "Сохранено: ")) + e.a).c_str(), 1); else if (!e.a.empty() && e.a != "cancelled") UI::Toast(e.a.c_str(), 3); break;
    case Ev_Back: HandleBack(); break;
    case Ev_Pause: SaveNow(); SaveSettings(); break;
    case Ev_Edited: SetCodeFromHost(e.a); break;
    }
}

// ============================================================ layout and chrome
static void ComputeLayout() {
    float W = (float)S.fbW, H = (float)S.fbH, topH = D(48);
    if (!S.kbdKind || S.fbW != S.stableW || S.stableH == 0) { S.stableW = S.fbW; S.stableH = S.fbH; }
    Layout& L = S.L; L.landscape = S.stableW > S.stableH;
    L.top = ImRect(0, 0, W, topH);
    float strip = D(64);
    if (L.landscape) {
        float pw = ImClamp(W * S.panelFrac, D(300), ImMax(D(300), W - D(180))); if (pw > W - D(60)) pw = ImMax(D(120), W - D(60));
        L.panel = ImRect(W - pw, topH, W, H); L.view = ImRect(0, topH, W - pw, H);
    } else {
        float ph = S.panelCollapsed ? strip : ImClamp(H * S.panelFrac, D(170), ImMax(D(170), H - topH - D(120)));
        if (S.kbdKind && H < (float)S.stableH * 0.8f) ph = ImMax(strip, H - topH - D(40));      // keyboard up: the panel gets the room
        if (ph > H - topH) ph = ImMax(0.0f, H - topH);
        L.panel = ImRect(0, H - ph, W, H); L.view = ImRect(0, topH, W, H - ph);
    }
}
static void DrawTopBar() {
    const Layout& L = S.L;
    ImGui::SetNextWindowPos(L.top.Min); ImGui::SetNextWindowSize(L.top.GetSize());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(4), D(4))); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(2), 0));
    ImGui::Begin("##top", 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    float b = D(40);
    if (UI::IconButton("##menu", ICON_BARS, b)) S.shMenu = true;
    ImGui::SameLine();
    float right = b * 4 + D(2) * 4 + D(4);
    float nameW = ImGui::GetContentRegionAvail().x - right;
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##name", ImVec2(ImMax(D(20), nameW), b))) S.shProjects = true;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p, ImVec2(p.x + nameW - D(4), p.y + b), true);
    dl->AddText(ImVec2(p.x + D(4), p.y + D(4)), UI::pal.text, S.doc.name.c_str());
    char sub[96]; snprintf(sub, sizeof(sub), "%s%s", S.play ? TR("Play mode", "Режим проверки") : TR("Edit mode", "Режим правки"), S.doc.unsaved ? " •" : "");
    dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(p.x + D(4), p.y + D(4) + UI::fontUI->FontSize + D(1)), S.play ? UI::pal.ok : UI::pal.muted, sub);
    dl->PopClipRect();
    ImGui::SameLine();
    if (UI::IconButton("##undo", ICON_UNDO, b, false, !S.doc.undo.empty() || S.doc.pending)) { if (S.doc.Undo()) { if (!S.sel.empty() && !S.doc.Find(S.sel)) S.sel.clear(); } }
    ImGui::SameLine();
    if (UI::IconButton("##redo", ICON_REDO, b, false, !S.doc.redo.empty())) { if (S.doc.Redo()) { if (!S.sel.empty() && !S.doc.Find(S.sel)) S.sel.clear(); } }
    ImGui::SameLine();
    if (UI::IconButton("##play", S.play ? ICON_STOP : ICON_PLAY, b, S.play)) SetPlay(!S.play);
    ImGui::SameLine();
    if (UI::IconButton("##export", ICON_EXPORT, b)) S.shExport = true;
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::GetBackgroundDrawList()->AddLine(ImVec2(L.top.Min.x, L.top.Max.y), L.top.Max, UI::pal.border);
}
static void DrawViewportUI() {
    const Layout& L = S.L; if (L.view.GetHeight() < D(70) || L.view.GetWidth() < D(120)) return;
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, D(12)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(4), D(4))); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(2), 0));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(24, 28, 38, 235));
    JVal* sel = S.play ? 0 : S.doc.Find(S.sel);
    if (sel) {
        ImGui::SetNextWindowPos(ImVec2((L.view.Min.x + L.view.Max.x) * 0.5f, L.view.Min.y + D(8)), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::Begin("##selbar", 0, fl);
        float b = D(36); const Doc::TypeDef* td = Doc::FindType(Doc::NodeType(*sel));
        std::string name = td ? (UI::ru ? td->ru : td->en) : Doc::NodeType(*sel);
        float maxName = ImMax(D(40), L.view.GetWidth() - b * 5 - D(60));
        ImVec2 ts = ImGui::CalcTextSize(name.c_str()); float nw = ImMin(ts.x, ImMin(maxName, D(150)));
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + D(8), ImGui::GetCursorPosY() + (b - ts.y) * 0.5f));
        UI::TextEllipsis(name.c_str(), nw, UI::pal.text);
        ImGui::SameLine(0, D(8)); ImGui::SetCursorPosY(D(4));
        if (UI::IconButton("##props", ICON_SLIDERS, b)) { S.tab = Tab_Props; S.panelCollapsed = false; }
        ImGui::SameLine(); if (UI::IconButton("##up", ICON_UP, b)) ActMove(-1);
        ImGui::SameLine(); if (UI::IconButton("##down", ICON_DOWN, b)) ActMove(1);
        ImGui::SameLine(); if (UI::IconButton("##dup", ICON_CLONE, b)) ActDuplicate();
        ImGui::SameLine(); if (UI::IconButton("##del", ICON_TRASH, b)) ActDelete();
        ImGui::End();
    }
    ImGui::SetNextWindowPos(ImVec2(L.view.Min.x + D(8), L.view.Max.y - D(8)), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::Begin("##zoom", 0, fl);
    char z[32]; snprintf(z, sizeof(z), ICON_EXPAND "  %d%%", (int)(S.zoom * 100 + 0.5f));
    ImGui::PushFont(UI::fontSmall); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(D(10), D(9)));
    if (UI::Button(z, ImVec2(0, 0), UI::Btn_Ghost)) FitView();
    ImGui::PopStyleVar(); ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleColor(); ImGui::PopStyleVar(3);
    if (S.doc.Nodes().a.empty()) {
        const char* t = TR("The project is empty. Add a window on the + tab.", "Проект пуст. Добавьте окно на вкладке +.");
        ImVec2 ts = ImGui::CalcTextSize(t, 0, false, L.view.GetWidth() - D(40));
        ImGui::GetBackgroundDrawList()->AddText(0, 0.0f, ImVec2((L.view.Min.x + L.view.Max.x - ts.x) * 0.5f, (L.view.Min.y + L.view.Max.y - ts.y) * 0.5f), UI::pal.muted, t, 0, L.view.GetWidth() - D(40));
    }
}
static void DrawPanel() {
    const Layout& L = S.L; if (L.panel.GetHeight() < D(20) || L.panel.GetWidth() < D(60)) return;
    static const struct { const char* icon; const char* en; const char* ru; } tabs[Tab_COUNT] = { { ICON_FOLDER_TREE, "Tree", "Дерево" }, { ICON_SQUARE_PLUS, "Add", "Добавить" }, { ICON_SLIDERS, "Props", "Свойства" },
        { ICON_PALETTE, "Theme", "Тема" }, { ICON_HASHTAG, "Data", "Данные" }, { ICON_CODE, "Code", "Код" }, { ICON_GEAR, "Project", "Проект" } };
    ImGui::SetNextWindowPos(L.panel.Min); ImGui::SetNextWindowSize(L.panel.GetSize());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::Begin("##panel", 0, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float hs = D(14);
    if (L.landscape) {      // drag the left edge to resize
        ImGui::InvisibleButton("##grab", ImVec2(hs, L.panel.GetHeight()));
        if (ImGui::IsItemActive()) { ImX::TouchScrollLock(); S.panelFrac = ImClamp(((float)S.fbW - ImGui::GetIO().MousePos.x) / (float)S.fbW, 0.2f, 0.8f); S.autoFit = true; }
        if (ImGui::IsItemDeactivated()) SaveSettings();
        ImVec2 c(L.panel.Min.x + hs * 0.5f, (L.panel.Min.y + L.panel.Max.y) * 0.5f);
        dl->AddRectFilled(ImVec2(c.x - D(2), c.y - D(18)), ImVec2(c.x + D(2), c.y + D(18)), ImGui::IsItemActive() ? UI::pal.accent : UI::pal.border, D(2));
        dl->AddLine(L.panel.Min, ImVec2(L.panel.Min.x, L.panel.Max.y), UI::pal.border);
        ImGui::SameLine();
    } else {                // drag the top edge
        ImGui::InvisibleButton("##grab", ImVec2(L.panel.GetWidth(), hs));
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, D(4))) { ImX::TouchScrollLock(); float f = ((float)S.fbH - ImGui::GetIO().MousePos.y + hs * 0.5f) / (float)S.fbH; S.panelCollapsed = f < 0.14f; if (!S.panelCollapsed) S.panelFrac = ImClamp(f, 0.2f, 0.8f); S.autoFit = true; }
        if (ImGui::IsItemDeactivated()) SaveSettings();
        ImVec2 c((L.panel.Min.x + L.panel.Max.x) * 0.5f, L.panel.Min.y + hs * 0.5f);
        dl->AddRectFilled(ImVec2(c.x - D(18), c.y - D(2)), ImVec2(c.x + D(18), c.y + D(2)), ImGui::IsItemActive() ? UI::pal.accent : UI::pal.border, D(2));
        dl->AddLine(L.panel.Min, ImVec2(L.panel.Max.x, L.panel.Min.y), UI::pal.border);
    }
    ImGui::BeginChild("##body", ImVec2(0, 0), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    float w = ImGui::GetContentRegionAvail().x, tw = ImMax(D(38), floorf(w / (float)Tab_COUNT)), thh = D(48);
    bool tabLabels = tw >= D(UI::ru ? 56 : 46);       // a narrow panel shows the icons only, so that all seven tabs stay in reach
    ImGui::BeginChild("##tabs", ImVec2(w, thh), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_HorizontalScrollbar);
    ImX::TouchScrollEnableX();
    for (int i = 0; i < Tab_COUNT; i++) {
        if (i) ImGui::SameLine();
        bool selected = S.tab == i && !S.panelCollapsed;
        if (UI::TabButton(tabs[i].en, tabs[i].icon, tabLabels ? (UI::ru ? tabs[i].ru : tabs[i].en) : "", selected, ImVec2(tw, thh))) {
            if (S.tab == i && !L.landscape) S.panelCollapsed = !S.panelCollapsed; else { S.tab = i; S.panelCollapsed = false; }
            S.autoFit = true;
        }
    }
    ImGui::EndChild();
    ImVec2 lp = ImGui::GetCursorScreenPos(); dl->AddLine(lp, ImVec2(lp.x + w, lp.y), UI::pal.border);
    if (ImGui::GetContentRegionAvail().y > D(24)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(12), D(10))); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(8), D(8)));
        char cid[24]; snprintf(cid, sizeof(cid), "##content%d", S.tab);      // one child per tab: each keeps its own scroll position
        ImGui::BeginChild(cid, ImVec2(0, 0), false, ImGuiWindowFlags_AlwaysUseWindowPadding);
        switch (S.tab) {
        case Tab_Tree: PanelTree(); break; case Tab_Add: PanelAdd(); break; case Tab_Props: PanelProps(); break; case Tab_Theme: PanelTheme(); break;
        case Tab_Vars: PanelVars(); break; case Tab_Code: PanelCode(); break; default: PanelProject(); break;
        }
        ImGui::Dummy(ImVec2(1, D(20)));
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
    }
    ImGui::EndChild();
    ImGui::End();
    ImGui::PopStyleVar(2);
}
static void RebuildEditorFonts() {
    UI::dp = S.density * S.uiScale;
    UI::BuildFonts(S.bundleDir + "/fonts", UI::dp);
    ImGuiIO& io = ImGui::GetIO(); unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    if ((w > Gfx::MaxTextureSize() || h > Gfx::MaxTextureSize()) && UI::dp > 1.5f) { UI::dp = 1.5f; UI::BuildFonts(S.bundleDir + "/fonts", UI::dp); }
    Gfx::UploadFontAtlas(io.Fonts, &S.edTex);
    UI::ApplyStyle(); S.edFontsDirty = false;
}
static void EditorFrame(float dt) {
    ImGuiIO& io = ImGui::GetIO(); io.DisplaySize = ImVec2((float)S.fbW, (float)S.fbH); io.DeltaTime = dt;
    if (Pt.clearMouse > 0 && --Pt.clearMouse == 0) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    UI::kbdWant = 0;
    ImGui::NewFrame();
    ImX::TouchScroll(D(8));
    DrawTopBar(); DrawViewportUI(); DrawPanel(); DrawSheets();
    ImX::RenderNotifications(UI::dp);
    ImGui::Render();
    if (UI::scrollToActive > 0) UI::scrollToActive--;
}
static void SetupContext(ImGuiContext* ctx) {
    ImGui::SetCurrentContext(ctx); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = 0; io.LogFilename = 0;
    io.ConfigErrorRecoveryEnableAssert = false; io.ConfigErrorRecoveryEnableTooltip = false; io.ConfigErrorRecoveryEnableDebugLog = false;
    io.ConfigInputTextCursorBlink = true; io.ConfigDragClickToInputText = false; io.BackendPlatformName = "imforge"; io.BackendRendererName = "imforge_gles2";
    ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    pio.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* t) { S.clipboard = t ? t : ""; Cmd("clip " + S.clipboard); };
    pio.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char* { return S.clipboard.c_str(); };
}

} // namespace Ed

// ============================================================ App interface
namespace App {
using namespace Ed;

void Init(const std::string& dataDir, const std::string& bundleDir) {
    if (S.inited) return;
    S.dataDir = dataDir; S.bundleDir = bundleDir;
    ZipIO::MakeDirs(dataDir + "/projects"); ZipIO::MakeDirs(dataDir + "/assets"); ZipIO::MakeDirs(dataDir + "/export");
    S.ed = ImGui::CreateContext(); SetupContext(S.ed);
    S.pv = ImGui::CreateContext(); SetupContext(S.pv);
    ImGui::SetCurrentContext(S.ed); ImX::SetContext(&S.xed);
    std::string text; JVal st; bool ru = true; std::string last;
    const char* lang = getenv("LANG");
    if (!S.locale.empty()) ru = S.locale.compare(0, 2, "ru") == 0 || S.locale.compare(0, 2, "uk") == 0 || S.locale.compare(0, 2, "be") == 0 || S.locale.compare(0, 2, "kk") == 0;
    else if (lang && *lang) ru = !strncmp(lang, "ru", 2);
    if (ZipIO::ReadFile(dataDir + "/settings.json", text) && ImForge::JParse(text.c_str(), text.size(), st, 0) && st.t == JVal::Obj) {
        if (*st.str("lang", "")) ru = !strcmp(st.str("lang", ""), "ru");
        last = st.str("last", ""); S.uiScale = ImClamp((float)st.num("uiScale", 1.0), 0.7f, 1.6f); S.panelFrac = ImClamp((float)st.num("panelFrac", 0.46), 0.2f, 0.8f);
        const JVal* e = st.get("export");
        if (e) { S.exportOpt.lua = e->boolean("lua", false); S.exportOpt.embedFonts = e->boolean("embedFonts", true); S.exportOpt.jsonRuntime = e->boolean("jsonRuntime", false); S.exportOpt.imguiSources = e->boolean("imgui", false);
            S.exportOpt.luaSources = e->boolean("luaSources", false); S.exportOpt.example = e->boolean("example", true); }
    }
    UI::ru = ru;
    S.inited = true;
    if (last.empty() || !OpenProject(last)) {
        std::vector<ZipIO::DirItem> list = ProjectList();
        if (list.empty() || !OpenProject(list[0].name)) NewProject(1);
    }
}
void SurfaceCreated() {
    Gfx::Init(); S.glReady = true; S.edFontsDirty = true; S.pvFontsDirty = true; S.edTex = 0; S.pvTex = 0; S.images.clear();
}
void Resize(int w, int h, float density) {
    bool rotated = (w > h) != (S.fbW > S.fbH);
    if (S.fbH != h && S.ed && S.ed->IO.WantTextInput) UI::scrollToActive = 4;
    S.fbW = w < 1 ? 1 : w; S.fbH = h < 1 ? 1 : h;
    if (density > 0.2f && fabsf(density - S.density) > 0.01f) { S.density = density; S.edFontsDirty = true; }
    if (rotated) S.autoFit = true;
}
bool Frame() {
    if (!S.glReady || !S.inited) return false;
    double now = Now(); float dt = S.now > 0 ? (float)(now - S.now) : 1.0f / 60.0f; S.now = now; dt = ImClamp(dt, 0.0001f, 0.1f);
    std::vector<InEv> evs; { std::lock_guard<std::mutex> lk(gInMu); evs.swap(gInbox); }
    UseEd();
    if (S.edFontsDirty) RebuildEditorFonts();
    ImRect oldView = S.L.view;
    ComputeLayout();
    for (size_t i = 0; i < evs.size(); i++) Dispatch(evs[i]);
    UseEd();
    SyncPreview();
    if (S.autoFit && (oldView.Min.x != S.L.view.Min.x || oldView.Max.x != S.L.view.Max.x || oldView.Min.y != S.L.view.Min.y || oldView.Max.y != S.L.view.Max.y)) FitView();
    PreviewFrame(dt);
    EditorFrame(dt);
    Gfx::Clear(S.fbW, S.fbH, 0.043f, 0.047f, 0.062f);
    ImGui::SetCurrentContext(S.pv);
    Gfx::Render(ImGui::GetDrawData(), S.fbW, S.fbH, S.zoom, ImVec2(S.L.view.Min.x + S.panX, S.L.view.Min.y + S.panY), ImVec4(S.L.view.Min.x, S.L.view.Min.y, S.L.view.Max.x, S.L.view.Max.y));
    UseEd();
    Gfx::Render(ImGui::GetDrawData(), S.fbW, S.fbH, 1.0f, ImVec2(0, 0), ImVec4(0, 0, (float)S.fbW, (float)S.fbH));
    // housekeeping
    bool busy = ImGui::IsAnyItemActive() || G.mode != G_None || S.ed->IO.MouseDown[0];
    if (S.doc.pending && !busy) S.doc.Checkpoint();
    // Autosave a second after the last change. A focused text field must not hold it back: it can stay focused for minutes.
    if (S.doc.unsaved && !S.ed->IO.MouseDown[0] && G.mode == G_None && S.now - S.lastChange > 1.0) SaveNow();
    int kbd = S.ed->IO.WantTextInput ? (UI::kbdWant == 2 ? 2 : 1) : ((S.play && S.pv->IO.WantTextInput) ? 1 : 0);
    if (kbd != S.kbdKind) { S.kbdKind = kbd; char b[16]; snprintf(b, sizeof(b), "kbd %d", kbd); Cmd(b); if (kbd) UI::scrollToActive = 6; }
    gCanBack = S.confirm || S.ed->OpenPopupStack.Size > 0 || S.ed->IO.WantTextInput || S.play || !S.sel.empty();
    return true;
}
void Touch(int action, int pointer, float x, float y) { InEv e; e.kind = Ev_Touch; e.action = action; e.pointer = pointer; e.x = x; e.y = y; e.z = 0; e.flag = false; Push(e); }
void Wheel(float x, float y, float amount) { InEv e; e.kind = Ev_Wheel; e.action = 0; e.pointer = 0; e.x = x; e.y = y; e.z = amount; e.flag = false; Push(e); }
void Text(const char* utf8) { InEv e; e.kind = Ev_Text; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.a = utf8 ? utf8 : ""; e.flag = false; Push(e); }
void Key(int key, bool down) { InEv e; e.kind = Ev_Key; e.action = key; e.pointer = 0; e.x = e.y = e.z = 0; e.flag = down; Push(e); }
void SetClipboard(const char* utf8) { InEv e; e.kind = Ev_Clipboard; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.a = utf8 ? utf8 : ""; e.flag = false; Push(e); }
void FilePicked(const char* kind, const char* path, const char* displayName) { InEv e; e.kind = Ev_Picked; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.a = kind ? kind : ""; e.b = path ? path : ""; e.c = displayName ? displayName : ""; e.flag = false; Push(e); }
void FileSaved(bool ok, const char* message) { InEv e; e.kind = Ev_Saved; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.a = message ? message : ""; e.flag = ok; Push(e); }
void TextEdited(const char* utf8) { InEv e; e.kind = Ev_Edited; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.a = utf8 ? utf8 : ""; e.flag = false; Push(e); }
void SetLocale(const char* tag) { S.locale = tag ? tag : ""; }
void SetNativeTextEditor(bool available) { S.nativeEdit = available; }
bool Back() { if (!gCanBack) return false; InEv e; e.kind = Ev_Back; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.flag = false; Push(e); return true; }
void Pause() { InEv e; e.kind = Ev_Pause; e.action = 0; e.pointer = 0; e.x = e.y = e.z = 0; e.flag = false; Push(e); }
void SaveNow() { if (!S.inited) return; if (S.doc.pending) S.doc.Checkpoint(); Ed::SaveNow(); Ed::SaveSettings(); }
bool PollCommand(std::string& out) { std::lock_guard<std::mutex> lk(S.cmdMu); if (S.commands.empty()) return false; out = S.commands.front(); S.commands.pop_front(); return true; }

// ---- test hooks of the desktop host
std::string DebugState() {
    JVal o = JVal::MakeObj(); const Layout& L = S.L;
    auto rect = [](const ImRect& r) { JVal a = JVal::MakeArr(); a.a.push_back(JVal::MakeNum(r.Min.x)); a.a.push_back(JVal::MakeNum(r.Min.y)); a.a.push_back(JVal::MakeNum(r.Max.x)); a.a.push_back(JVal::MakeNum(r.Max.y)); return a; };
    o.set("top", rect(L.top)); o.set("view", rect(L.view)); o.set("panel", rect(L.panel)); o.setBool("landscape", L.landscape);
    o.setStr("sel", S.sel); o.setNum("tab", S.tab); o.setBool("play", S.play); o.setNum("zoom", S.zoom); o.setStr("project", S.doc.name); o.setBool("ru", UI::ru);
    o.setNum("undo", (double)S.doc.undo.size()); o.setNum("popups", S.ed ? S.ed->OpenPopupStack.Size : 0); o.setNum("kbd", S.kbdKind); o.setNum("dp", UI::dp);
    o.setBool("unsaved", S.doc.unsaved); o.setBool("pending", S.doc.pending); o.setNum("activeId", S.ed ? (double)S.ed->ActiveId : 0); o.setBool("mouseDown", S.ed && S.ed->IO.MouseDown[0]); o.setNum("sinceChange", S.now - S.lastChange);
    o.setNum("windows", (double)S.doc.Nodes().a.size()); o.setNum("vars", (double)S.doc.Vars().a.size()); o.setNum("console", (double)S.console.size());
    JVal rects = JVal::MakeObj();
    if (S.P) { const std::vector<ImForge::NodeRect>& rs = ImForge::Rects(S.P);
        for (size_t i = 0; i < rs.size(); i++) { ImRect r(S.L.view.Min.x + S.panX + rs[i].min.x * S.zoom, S.L.view.Min.y + S.panY + rs[i].min.y * S.zoom, S.L.view.Min.x + S.panX + rs[i].max.x * S.zoom, S.L.view.Min.y + S.panY + rs[i].max.y * S.zoom); rects.set(rs[i].id.c_str(), rect(r)); } }
    o.set("rects", rects);
    return ImForge::JDump(o);
}
bool DebugCommand(const std::string& cmd) {
    size_t sp = cmd.find(' '); std::string c = cmd.substr(0, sp), a = sp == std::string::npos ? "" : cmd.substr(sp + 1);
    if (c == "tab") { S.tab = atoi(a.c_str()); S.panelCollapsed = false; }
    else if (c == "select") Select(a);
    else if (c == "play") SetPlay(a == "1");
    else if (c == "new") NewProject(atoi(a.c_str()));
    else if (c == "lang") { UI::ru = a == "ru"; }
    else if (c == "locale") S.locale = a;
    else if (c == "add") ActAdd(a.c_str());
    else if (c == "sheet") { S.shMenu = a == "menu"; S.shNew = a == "new"; S.shProjects = a == "projects"; S.shExport = a == "export"; S.shAbout = a == "about"; S.shCodeView = a == "codeview"; }
    else if (c == "export") DoExport(false);
    else if (c == "import") { std::string err; if (!ImportFile(a, a, &err)) { Log(err.c_str()); return false; } }
    else if (c == "themetab") S.themeTab = atoi(a.c_str()); else if (c == "codetab") S.codeTab = atoi(a.c_str()); else if (c == "projecttab") S.projectTab = atoi(a.c_str());
    else if (c == "nativeedit") S.nativeEdit = a == "1";
    else if (c == "uiscale") { S.uiScale = (float)atof(a.c_str()); S.edFontsDirty = true; }
    else return false;
    return true;
}

} // namespace App
