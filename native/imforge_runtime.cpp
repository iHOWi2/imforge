// imforge_runtime.cpp - see imforge_runtime.h. License: MIT.
#include "imforge_runtime.h"
#include "imx.h"
#ifdef IMFORGE_LUA
#include "imx_lua.h"
#endif
#include <map>
#include <algorithm>
#include <stdlib.h>
#include <stddef.h>
#include <ctype.h>

namespace ImForge {

// ============================================================ JSON
struct JVal {
    enum Type { Null, Bool, Num, Str, Arr, Obj };
    Type t; bool b; double n; std::string s; std::vector<JVal> a; std::vector<std::pair<std::string, JVal> > o;
    JVal() : t(Null), b(false), n(0) {}
    const JVal* get(const char* k) const {
        if (t != Obj) return 0;
        int lo = 0, hi = (int)o.size() - 1;
        while (lo <= hi) { int mid = (lo + hi) / 2; int c = strcmp(o[mid].first.c_str(), k); if (c == 0) return &o[mid].second; if (c < 0) lo = mid + 1; else hi = mid - 1; }
        return 0;
    }
    void set(const char* k, const JVal& v) {
        if (t != Obj) { t = Obj; o.clear(); }
        size_t i = 0; while (i < o.size() && strcmp(o[i].first.c_str(), k) < 0) i++;
        if (i < o.size() && o[i].first == k) o[i].second = v; else o.insert(o.begin() + i, std::make_pair(std::string(k), v));
    }
    void setNum(const char* k, double v) { JVal j; j.t = Num; j.n = v; set(k, j); }
    double num(const char* k, double def) const { const JVal* v = get(k); if (!v) return def; if (v->t == Num) return v->n; if (v->t == Bool) return v->b ? 1 : 0; return def; }
    bool boolean(const char* k, bool def) const { const JVal* v = get(k); if (!v) return def; if (v->t == Bool) return v->b; if (v->t == Num) return v->n != 0; return def; }
    const char* str(const char* k, const char* def) const { const JVal* v = get(k); return v && v->t == Str ? v->s.c_str() : def; }
};
struct JParser {
    const char* p; const char* end; std::string err; int depth;
    void ws() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) p++; }
    bool fail(const char* m) { if (err.empty()) err = m; return false; }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) s.push_back((char)c);
        else if (c < 0x800) { s.push_back((char)(0xC0 | (c >> 6))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else if (c < 0x10000) { s.push_back((char)(0xE0 | (c >> 12))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else { s.push_back((char)(0xF0 | (c >> 18))); s.push_back((char)(0x80 | ((c >> 12) & 0x3F))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
    }
    bool hex4(unsigned* out) {
        if (end - p < 4) return false; unsigned v = 0;
        for (int i = 0; i < 4; i++) { char c = *p++; v <<= 4; if (c >= '0' && c <= '9') v |= (unsigned)(c - '0'); else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10); else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10); else return false; }
        *out = v; return true;
    }
    bool string(std::string& s) {
        if (p >= end || *p != '"') return fail("expected string"); p++;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                p++; if (p >= end) return fail("bad escape");
                char c = *p++;
                switch (c) {
                case 'n': s.push_back('\n'); break; case 't': s.push_back('\t'); break; case 'r': s.push_back('\r'); break;
                case 'b': s.push_back('\b'); break; case 'f': s.push_back('\f'); break;
                case 'u': { unsigned u; if (!hex4(&u)) return fail("bad \\u escape");
                    if (u >= 0xD800 && u < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') { p += 2; unsigned lo; if (!hex4(&lo)) return fail("bad \\u escape"); u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
                    utf8(s, u); break; }
                default: s.push_back(c);
                }
            } else s.push_back(*p++);
        }
        if (p >= end) return fail("unterminated string"); p++; return true;
    }
    bool value(JVal& v) {
        if (++depth > 256) return fail("too deep");
        ws(); if (p >= end) return fail("unexpected end");
        bool ok = true;
        if (*p == '{') {
            p++; v.t = JVal::Obj; ws();
            if (p < end && *p == '}') p++;
            else for (;;) {
                ws(); std::string k; if (!string(k)) { ok = false; break; }
                ws(); if (p >= end || *p != ':') { ok = fail("expected ':'"); break; } p++;
                v.o.push_back(std::make_pair(k, JVal()));
                if (!value(v.o.back().second)) { ok = false; break; }
                ws(); if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; break; }
                ok = fail("expected ',' or '}'"); break;
            }
            if (ok) std::stable_sort(v.o.begin(), v.o.end(), [](const std::pair<std::string, JVal>& x, const std::pair<std::string, JVal>& y) { return x.first < y.first; });
        } else if (*p == '[') {
            p++; v.t = JVal::Arr; ws();
            if (p < end && *p == ']') p++;
            else for (;;) {
                v.a.push_back(JVal()); if (!value(v.a.back())) { ok = false; break; }
                ws(); if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; break; }
                ok = fail("expected ',' or ']'"); break;
            }
        } else if (*p == '"') { v.t = JVal::Str; ok = string(v.s); }
        else if (end - p >= 4 && !strncmp(p, "true", 4)) { v.t = JVal::Bool; v.b = true; p += 4; }
        else if (end - p >= 5 && !strncmp(p, "false", 5)) { v.t = JVal::Bool; v.b = false; p += 5; }
        else if (end - p >= 4 && !strncmp(p, "null", 4)) { p += 4; }
        else { char* e = 0; v.n = strtod(p, &e); if (e == p) ok = fail("unexpected character"); else { v.t = JVal::Num; p = e; } }
        depth--; return ok;
    }
};

// ============================================================ model
enum NodeType { T_Unknown = 0, T_Window, T_Child, T_Group, T_Row, T_TabBar, T_TabItem, T_NavTabs, T_Page, T_Header, T_Tree, T_Table, T_Popup, T_MenuBar, T_Menu, T_MenuItem,
    T_Text, T_Button, T_Checkbox, T_Toggle, T_Radio, T_SliderFloat, T_SliderInt, T_DragFloat, T_DragInt, T_InputText, T_InputInt, T_InputFloat, T_Combo, T_ListBox, T_ColorEdit,
    T_Progress, T_Separator, T_Spacing, T_Dummy, T_NewLine, T_Selectable, T_Image, T_Segmented, T_Spinner, T_Badge, T_Plot, T_Draw, T_Code, T_COUNT };
static const char* const kTypeNames[T_COUNT] = { "?", "Window", "Child", "Group", "Row", "TabBar", "TabItem", "NavTabs", "Page", "Header", "Tree", "Table", "Popup", "MenuBar", "Menu", "MenuItem",
    "Text", "Button", "Checkbox", "Toggle", "Radio", "SliderFloat", "SliderInt", "DragFloat", "DragInt", "InputText", "InputInt", "InputFloat", "Combo", "ListBox", "ColorEdit",
    "Progress", "Separator", "Spacing", "Dummy", "NewLine", "Selectable", "Image", "Segmented", "Spinner", "Badge", "Plot", "Draw", "Code" };

static ImVec4 ParseColor(const JVal* v, const ImVec4& def) {
    if (!v) return def;
    if (v->t == JVal::Arr && v->a.size() >= 3) return ImVec4((float)v->a[0].n, (float)v->a[1].n, (float)v->a[2].n, v->a.size() > 3 ? (float)v->a[3].n : 1.0f);
    if (v->t == JVal::Str && v->s.size() >= 7 && v->s[0] == '#') {
        unsigned long x = strtoul(v->s.c_str() + 1, 0, 16);
        if (v->s.size() >= 9) return ImVec4(((x >> 24) & 255) / 255.0f, ((x >> 16) & 255) / 255.0f, ((x >> 8) & 255) / 255.0f, (x & 255) / 255.0f);
        return ImVec4(((x >> 16) & 255) / 255.0f, ((x >> 8) & 255) / 255.0f, (x & 255) / 255.0f, 1.0f);
    }
    return def;
}
static ImX::Ease ParseEase(const JVal* v) {
    ImX::Ease e;
    if (!v) return e;
    if (v->t == JVal::Str) { e.type = ImX::EaseTypeFromName(v->s.c_str()); return e; }
    if (v->t == JVal::Obj) {
        e.type = ImX::EaseTypeFromName(v->str("t", "outCubic"));
        const JVal* p = v->get("p");
        if (p && p->t == JVal::Arr) for (size_t i = 0; i < 4 && i < p->a.size(); i++) e.p[i] = (float)p->a[i].n;
    }
    return e;
}

struct Node {
    std::string id, type; NodeType t; JVal p; std::vector<Node> ch;
    bool reveal; float lastW; bool geomInit; float gx, gy, gw, gh;
    Node() : t(T_Unknown), reveal(false), lastW(0), geomInit(false), gx(0), gy(0), gw(0), gh(0) {}
    float f(const char* k, float def = 0.0f) const { return (float)p.num(k, def); }
    int i(const char* k, int def = 0) const { return (int)p.num(k, def); }
    bool b(const char* k, bool def = false) const { return p.boolean(k, def); }
    const char* s(const char* k, const char* def = "") const { return p.str(k, def); }
    ImVec4 colv(const char* k, const ImVec4& def = ImVec4(1, 1, 1, 1)) const { return ParseColor(p.get(k), def); }
    ImU32 col(const char* k, ImU32 def = IM_COL32_WHITE) const { const JVal* v = p.get(k); return v ? ImGui::ColorConvertFloat4ToU32(ParseColor(v, ImVec4(1, 1, 1, 1))) : def; }
    ImX::Ease ease(const char* k) const { return ParseEase(p.get(k)); }
};
enum { V_Bool = 0, V_Int, V_Float, V_String, V_Color };
struct Var {
    int type; bool b; int i; float f; float c[4]; std::string s; std::string defKey;
    Var() : type(V_Bool), b(false), i(0), f(0) { c[0] = c[1] = c[2] = c[3] = 1.0f; }
};
struct StyleVarInfo { const char* name; ImGuiStyleVar idx; int count; };
static const StyleVarInfo kStyleVars[] = {
    { "Alpha", ImGuiStyleVar_Alpha, 1 }, { "DisabledAlpha", ImGuiStyleVar_DisabledAlpha, 1 }, { "WindowPadding", ImGuiStyleVar_WindowPadding, 2 }, { "WindowRounding", ImGuiStyleVar_WindowRounding, 1 },
    { "WindowBorderSize", ImGuiStyleVar_WindowBorderSize, 1 }, { "WindowMinSize", ImGuiStyleVar_WindowMinSize, 2 }, { "WindowTitleAlign", ImGuiStyleVar_WindowTitleAlign, 2 },
    { "ChildRounding", ImGuiStyleVar_ChildRounding, 1 }, { "ChildBorderSize", ImGuiStyleVar_ChildBorderSize, 1 }, { "PopupRounding", ImGuiStyleVar_PopupRounding, 1 }, { "PopupBorderSize", ImGuiStyleVar_PopupBorderSize, 1 },
    { "FramePadding", ImGuiStyleVar_FramePadding, 2 }, { "FrameRounding", ImGuiStyleVar_FrameRounding, 1 }, { "FrameBorderSize", ImGuiStyleVar_FrameBorderSize, 1 }, { "ItemSpacing", ImGuiStyleVar_ItemSpacing, 2 },
    { "ItemInnerSpacing", ImGuiStyleVar_ItemInnerSpacing, 2 }, { "IndentSpacing", ImGuiStyleVar_IndentSpacing, 1 }, { "CellPadding", ImGuiStyleVar_CellPadding, 2 }, { "ScrollbarSize", ImGuiStyleVar_ScrollbarSize, 1 },
    { "ScrollbarRounding", ImGuiStyleVar_ScrollbarRounding, 1 }, { "GrabMinSize", ImGuiStyleVar_GrabMinSize, 1 }, { "GrabRounding", ImGuiStyleVar_GrabRounding, 1 }, { "TabRounding", ImGuiStyleVar_TabRounding, 1 },
    { "ButtonTextAlign", ImGuiStyleVar_ButtonTextAlign, 2 }, { "SelectableTextAlign", ImGuiStyleVar_SelectableTextAlign, 2 } };
struct StyleField { const char* name; size_t offset; int count; };
#define IMF_SF(n, c) { #n, offsetof(ImGuiStyle, n), c }
static const StyleField kStyleFields[] = {
    IMF_SF(Alpha, 1), IMF_SF(DisabledAlpha, 1), IMF_SF(WindowPadding, 2), IMF_SF(WindowRounding, 1), IMF_SF(WindowBorderSize, 1), IMF_SF(WindowMinSize, 2), IMF_SF(WindowTitleAlign, 2),
    IMF_SF(ChildRounding, 1), IMF_SF(ChildBorderSize, 1), IMF_SF(PopupRounding, 1), IMF_SF(PopupBorderSize, 1), IMF_SF(FramePadding, 2), IMF_SF(FrameRounding, 1), IMF_SF(FrameBorderSize, 1),
    IMF_SF(ItemSpacing, 2), IMF_SF(ItemInnerSpacing, 2), IMF_SF(CellPadding, 2), IMF_SF(TouchExtraPadding, 2), IMF_SF(IndentSpacing, 1), IMF_SF(ColumnsMinSpacing, 1), IMF_SF(ScrollbarSize, 1),
    IMF_SF(ScrollbarRounding, 1), IMF_SF(GrabMinSize, 1), IMF_SF(GrabRounding, 1), IMF_SF(LogSliderDeadzone, 1), IMF_SF(TabRounding, 1), IMF_SF(TabBorderSize, 1), IMF_SF(ButtonTextAlign, 2),
    IMF_SF(SelectableTextAlign, 2),
#if IMGUI_VERSION_NUM >= 18920
    IMF_SF(SeparatorTextBorderSize, 1), IMF_SF(SeparatorTextAlign, 2), IMF_SF(SeparatorTextPadding, 2),
#endif
    IMF_SF(DisplaySafeAreaPadding, 2), IMF_SF(CurveTessellationTol, 1), IMF_SF(CircleTessellationMaxError, 1) };

struct Project {
    JVal root; std::vector<Node> nodes; std::map<std::string, Var> vars, scratch;
    std::vector<FontSpec> fonts; std::vector<ImVector<ImWchar> > ranges; std::string defFont;
    Host host; bool edit; std::string selection; std::vector<NodeRect> rects;
    ImX::ItemFx globalFx; bool globalFxOn;
    float canvasW, canvasH, bg[4]; int bgKind;
    std::string luaGlobal; bool luaInit;
#ifdef IMFORGE_LUA
    lua_State* L;
#endif
    Project() : edit(false), globalFxOn(false), canvasW(1280), canvasH(720), bgKind(0), luaInit(false) { bg[0] = bg[1] = bg[2] = 0.1f; bg[3] = 1.0f;
#ifdef IMFORGE_LUA
        L = 0;
#endif
    }
};

static bool ParseNode(const JVal& j, Node& n, int depth) {
    if (j.t != JVal::Obj || depth > 64) return false;
    n.id = j.str("id", ""); n.type = j.str("type", "");
    n.t = T_Unknown; for (int i = 1; i < T_COUNT; i++) if (n.type == kTypeNames[i]) { n.t = (NodeType)i; break; }
    const JVal* p = j.get("p"); if (p && p->t == JVal::Obj) n.p = *p; else n.p.t = JVal::Obj;
    const JVal* ch = j.get("ch");
    if (ch && ch->t == JVal::Arr) for (size_t i = 0; i < ch->a.size(); i++) { Node c; if (ParseNode(ch->a[i], c, depth + 1)) n.ch.push_back(c); }
    return !n.id.empty();
}
static std::string DefKey(const JVal* v) {
    if (!v) return "";
    char buf[96];
    switch (v->t) {
    case JVal::Bool: return v->b ? "1" : "0";
    case JVal::Num: snprintf(buf, sizeof(buf), "%.6g", v->n); return buf;
    case JVal::Str: return v->s;
    case JVal::Arr: { std::string s; for (size_t i = 0; i < v->a.size(); i++) { snprintf(buf, sizeof(buf), "%.5g,", v->a[i].n); s += buf; } return s; }
    default: return "";
    }
}
#ifdef IMFORGE_LUA
static void BindLuaVars(Project* P) {
    ImXLua::UnbindAll();
    for (std::map<std::string, Var>::iterator it = P->vars.begin(); it != P->vars.end(); ++it) {
        Var& v = it->second; const char* n = it->first.c_str();
        switch (v.type) {
        case V_Bool: ImXLua::BindBool(n, &v.b); break; case V_Int: ImXLua::BindInt(n, &v.i); break; case V_Float: ImXLua::BindFloat(n, &v.f); break;
        case V_String: ImXLua::BindStdString(n, &v.s); break; case V_Color: ImXLua::BindColor(n, v.c); break;
        }
    }
}
#endif

Project* Load(const char* json, std::string* error, Project* previous) {
    Project* P = new Project();
    JParser ps; ps.p = json; ps.end = json + strlen(json); ps.depth = 0;
    if (!ps.value(P->root) || P->root.t != JVal::Obj) { if (error) *error = ps.err.empty() ? "not a JSON object" : ps.err; delete P; return 0; }
    const JVal& r = P->root;
    const JVal* nodes = r.get("nodes");
    if (nodes && nodes->t == JVal::Arr) for (size_t i = 0; i < nodes->a.size(); i++) { Node n; if (ParseNode(nodes->a[i], n, 0)) P->nodes.push_back(n); }
    const JVal* vars = r.get("vars");
    if (vars && vars->t == JVal::Arr) for (size_t i = 0; i < vars->a.size(); i++) {
        const JVal& j = vars->a[i]; const char* name = j.str("name", ""); if (!*name) continue;
        const char* ty = j.str("type", "bool"); const JVal* val = j.get("val");
        Var v; v.defKey = std::string(ty) + ":" + DefKey(val);
        if (!strcmp(ty, "int")) { v.type = V_Int; v.i = val ? (int)val->n : 0; }
        else if (!strcmp(ty, "float")) { v.type = V_Float; v.f = val ? (float)val->n : 0.0f; }
        else if (!strcmp(ty, "string")) { v.type = V_String; v.s = val && val->t == JVal::Str ? val->s : ""; }
        else if (!strcmp(ty, "color")) { v.type = V_Color; ImVec4 c = ParseColor(val, ImVec4(1, 1, 1, 1)); v.c[0] = c.x; v.c[1] = c.y; v.c[2] = c.z; v.c[3] = c.w; }
        else { v.type = V_Bool; v.b = val ? (val->t == JVal::Bool ? val->b : val->n != 0) : false; }
        if (previous) { std::map<std::string, Var>::iterator it = previous->vars.find(name); if (it != previous->vars.end() && it->second.defKey == v.defKey) v = it->second; }
        P->vars[name] = v;
    }
    if (previous) { P->scratch = previous->scratch; P->edit = previous->edit; P->selection = previous->selection; P->host = previous->host; }
    const JVal* fonts = r.get("fonts");
    if (fonts && fonts->t == JVal::Arr) for (size_t i = 0; i < fonts->a.size(); i++) {
        const JVal& j = fonts->a[i]; FontSpec f; f.id = j.str("id", ""); f.name = j.str("name", ""); f.file = j.str("file", ""); f.size = (float)j.num("size", 16);
        f.cyrillic = j.boolean("cyr", true); f.latinExt = j.boolean("ext", false); f.font = 0;
        if (!f.id.empty()) P->fonts.push_back(f);
    }
    P->defFont = r.str("defFont", "");
    const JVal* cv = r.get("canvas");
    if (cv) { P->canvasW = (float)cv->num("w", 1280); P->canvasH = (float)cv->num("h", 720); ImVec4 c = ParseColor(cv->get("bg"), ImVec4(0.09f, 0.1f, 0.12f, 1)); P->bg[0] = c.x; P->bg[1] = c.y; P->bg[2] = c.z; P->bg[3] = c.w; P->bgKind = (int)cv->num("bgKind", 1); }
    const JVal* th = r.get("theme");
    const JVal* an = th ? th->get("anim") : 0;
    if (an) {
        P->globalFxOn = an->boolean("on", false);
        P->globalFx.smooth = an->boolean("smooth", true); P->globalFx.hoverDur = (float)an->num("hoverDur", 0.15); P->globalFx.hoverEase = ParseEase(an->get("ease"));
        P->globalFx.hoverScale = (float)an->num("hoverScale", 1.0); P->globalFx.pressScale = (float)an->num("pressScale", 1.0);
    }
    const JVal* code = r.get("code");
    if (code) P->luaGlobal = code->str("lua", "");
#ifdef IMFORGE_LUA
    P->L = ImXLua::Create();
    BindLuaVars(P);
#endif
    if (!P->selection.empty()) SetSelection(P, P->selection.c_str());
    return P;
}
void Destroy(Project* p) {
    if (!p) return;
#ifdef IMFORGE_LUA
    if (p->L) lua_close(p->L);
#endif
    delete p;
}
void SetHost(Project* p, const Host& host) {
    p->host = host;
#ifdef IMFORGE_LUA
    ImXLua::SetLogger(host.log);
#endif
}
std::vector<FontSpec>& Fonts(Project* p) { return p->fonts; }
const char* DefaultFontId(Project* p) { return p->defFont.c_str(); }
void SetFont(Project* p, const char* id, ImFont* font) { for (size_t i = 0; i < p->fonts.size(); i++) if (p->fonts[i].id == id) p->fonts[i].font = font; }
void BuildFonts(Project* p, const char* search_dirs, float density) {
    ImGuiIO& io = ImGui::GetIO();
    p->ranges.clear(); p->ranges.resize(p->fonts.size());
    ImFont* def = 0;
    for (size_t i = 0; i < p->fonts.size(); i++) {
        FontSpec& f = p->fonts[i]; f.font = 0;
        ImFontGlyphRangesBuilder b; b.AddRanges(io.Fonts->GetGlyphRangesDefault());
        if (f.cyrillic) b.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
        static const ImWchar ext[] = { 0x0100, 0x024F, 0x2010, 0x205E, 0x20A0, 0x20BF, 0x2190, 0x21FF, 0x2500, 0x25FF, 0 };
        if (f.latinExt) b.AddRanges(ext);
        b.BuildRanges(&p->ranges[i]);
        float size = (f.size < 6 ? 6 : (f.size > 96 ? 96 : f.size)) * density;
        std::string dirs = search_dirs ? search_dirs : ""; size_t pos = 0;
        while (!f.font && !f.file.empty() && pos <= dirs.size()) {
            size_t e = dirs.find(';', pos); if (e == std::string::npos) e = dirs.size();
            std::string path = dirs.substr(pos, e - pos) + f.file; pos = e + 1;
            FILE* fp = fopen(path.c_str(), "rb");
            if (fp) { fclose(fp); f.font = io.Fonts->AddFontFromFileTTF(path.c_str(), size, 0, p->ranges[i].Data); }
        }
        if (!f.font) { ImFontConfig cfg; cfg.SizePixels = size < 13 ? 13 : size; f.font = io.Fonts->AddFontDefault(&cfg); }
        if (f.id == p->defFont || !def) def = f.font;
    }
    if (p->fonts.empty()) { ImFontConfig cfg; cfg.SizePixels = 13.0f * density; def = io.Fonts->AddFontDefault(&cfg); }
    io.FontDefault = def;
    io.FontGlobalScale = 1.0f / density;
}
static Var* FindVar(Project* P, const char* name, int type) {
    std::map<std::string, Var>::iterator it = P->vars.find(name);
    if (it != P->vars.end() && it->second.type == type) return &it->second;
    char key[160]; snprintf(key, sizeof(key), "%d:%s", type, name);
    Var& v = P->scratch[key]; v.type = type; return &v;
}
bool* Bool(Project* p, const char* name) { return &FindVar(p, name, V_Bool)->b; }
int* Int(Project* p, const char* name) { return &FindVar(p, name, V_Int)->i; }
float* Float(Project* p, const char* name) { return &FindVar(p, name, V_Float)->f; }
std::string* String(Project* p, const char* name) { return &FindVar(p, name, V_String)->s; }
float* Color(Project* p, const char* name) { return FindVar(p, name, V_Color)->c; }
void GetCanvas(Project* p, float* w, float* h, float bg[4], int* bg_kind) { if (w) *w = p->canvasW; if (h) *h = p->canvasH; if (bg) for (int i = 0; i < 4; i++) bg[i] = p->bg[i]; if (bg_kind) *bg_kind = p->bgKind; }

void ApplyTheme(Project* p) {
    ImGuiStyle st;
    const JVal* th = p->root.get("theme");
    const char* base = th ? th->str("base", "dark") : "dark";
    if (!strcmp(base, "light")) ImGui::StyleColorsLight(&st); else if (!strcmp(base, "classic")) ImGui::StyleColorsClassic(&st); else ImGui::StyleColorsDark(&st);
    const JVal* cols = th ? th->get("colors") : 0;
    if (cols && cols->t == JVal::Obj) for (int i = 0; i < ImGuiCol_COUNT; i++) { const JVal* c = cols->get(ImGui::GetStyleColorName(i)); if (c) st.Colors[i] = ParseColor(c, st.Colors[i]); }
    const JVal* sv = th ? th->get("style") : 0;
    if (sv && sv->t == JVal::Obj) for (size_t i = 0; i < IM_ARRAYSIZE(kStyleFields); i++) {
        const JVal* v = sv->get(kStyleFields[i].name); if (!v) continue;
        float* dst = (float*)((char*)&st + kStyleFields[i].offset);
        if (kStyleFields[i].count == 1) { if (v->t == JVal::Num) dst[0] = (float)v->n; }
        else if (v->t == JVal::Arr && v->a.size() >= 2) { dst[0] = (float)v->a[0].n; dst[1] = (float)v->a[1].n; }
    }
    if (st.Alpha < 0.05f) st.Alpha = 0.05f;
    if (st.WindowMinSize.x < 1) st.WindowMinSize.x = 1; if (st.WindowMinSize.y < 1) st.WindowMinSize.y = 1;
    if (st.CurveTessellationTol < 0.1f) st.CurveTessellationTol = 0.1f;
    if (st.CircleTessellationMaxError < 0.1f) st.CircleTessellationMaxError = 0.1f;
    ImGui::GetStyle() = st;
}

// ============================================================ expressions (visibility conditions)
struct Expr {
    Project* P; const char* p;
    void ws() { while (*p == ' ' || *p == '\t' || *p == '\n') p++; }
    double primary() {
        ws();
        if (*p == '(') { p++; double v = orx(); ws(); if (*p == ')') p++; return v; }
        if (*p == '!') { p++; return primary() == 0 ? 1 : 0; }
        if (*p == '-') { p++; return -primary(); }
        if (isdigit((unsigned char)*p) || *p == '.') { char* e; double v = strtod(p, &e); p = e; if (*p == 'f') p++; return v; }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char* s = p; while (isalnum((unsigned char)*p) || *p == '_') p++;
            std::string name(s, (size_t)(p - s));
            if (name == "true") return 1; if (name == "false") return 0;
            std::map<std::string, Var>::iterator it = P->vars.find(name);
            if (it == P->vars.end()) return 0;
            Var& v = it->second;
            return v.type == V_Bool ? (v.b ? 1 : 0) : v.type == V_Int ? v.i : v.type == V_Float ? v.f : v.type == V_String ? (v.s.empty() ? 0 : 1) : 1;
        }
        if (*p) p++;
        return 0;
    }
    double mul() { double v = primary(); for (;;) { ws(); if (*p == '*') { p++; v *= primary(); } else if (*p == '/') { p++; double d = primary(); v = d != 0 ? v / d : 0; } else if (*p == '%') { p++; double d = primary(); v = d != 0 ? fmod(v, d) : 0; } else return v; } }
    double add() { double v = mul(); for (;;) { ws(); if (*p == '+') { p++; v += mul(); } else if (*p == '-') { p++; v -= mul(); } else return v; } }
    double cmp() { double v = add(); for (;;) { ws();
        if (p[0] == '<' && p[1] == '=') { p += 2; v = v <= add(); } else if (p[0] == '>' && p[1] == '=') { p += 2; v = v >= add(); }
        else if (p[0] == '=' && p[1] == '=') { p += 2; v = v == add(); } else if (p[0] == '!' && p[1] == '=') { p += 2; v = v != add(); }
        else if (*p == '<') { p++; v = v < add(); } else if (*p == '>') { p++; v = v > add(); } else return v; } }
    double andx() { double v = cmp(); for (;;) { ws(); if (p[0] == '&' && p[1] == '&') { p += 2; double r = cmp(); v = (v != 0 && r != 0); } else return v; } }
    double orx() { double v = andx(); for (;;) { ws(); if (p[0] == '|' && p[1] == '|') { p += 2; double r = andx(); v = (v != 0 || r != 0); } else return v; } }
};
static bool EvalCond(Project* P, const char* expr) { if (!expr || !*expr) return true; Expr e; e.P = P; e.p = expr; return e.orx() != 0; }

// printf format supplied by the user: accept only one numeric conversion of the right kind.
static const char* SafeFmt(const char* fmt, bool is_int, const char* def) {
    if (!fmt || !*fmt) return def;
    int convs = 0;
    for (const char* p = fmt; *p; p++) {
        if (*p != '%') continue;
        p++; if (*p == '%') continue;
        while (*p && strchr("-+ #0", *p)) p++;
        while (isdigit((unsigned char)*p)) p++;
        if (*p == '.') { p++; while (isdigit((unsigned char)*p)) p++; }
        if (!*p) return def;
        if (is_int ? !strchr("diuxX", *p) : !strchr("feEgG", *p)) return def;
        convs++;
    }
    return convs == 1 ? fmt : def;
}
static std::string Subst(Project* P, const char* text) {
    std::string out;
    for (const char* p = text; *p;) {
        if (*p == '{') {
            const char* e = strchr(p, '}');
            if (e) {
                std::string inner(p + 1, (size_t)(e - p - 1)), fmt; size_t c = inner.find(':');
                if (c != std::string::npos) { fmt = inner.substr(c + 1); inner = inner.substr(0, c); }
                std::map<std::string, Var>::iterator it = P->vars.find(inner);
                if (it != P->vars.end()) {
                    Var& v = it->second; char buf[128];
                    switch (v.type) {
                    case V_Bool: out += v.b ? "ON" : "OFF"; break;
                    case V_Int: snprintf(buf, sizeof(buf), SafeFmt(fmt.c_str(), true, "%d"), v.i); out += buf; break;
                    case V_Float: snprintf(buf, sizeof(buf), SafeFmt(fmt.c_str(), false, "%.2f"), v.f); out += buf; break;
                    case V_String: out += v.s; break;
                    default: break;
                    }
                    p = e + 1; continue;
                }
            }
        }
        out.push_back(*p++);
    }
    return out;
}

// ============================================================ rendering
static void RenderNode(Project* P, Node& n, int row_mode, float row_spacing);
static void RenderChildren(Project* P, Node& n) { for (size_t i = 0; i < n.ch.size(); i++) RenderNode(P, n.ch[i], 0, 0); }

static void Rec(Project* P, const Node& n, ImVec2 a, ImVec2 b, bool is_window = false) {
    if (!P->edit) return;
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    NodeRect r; r.id = n.id; r.min = a; r.max = b; r.rootWindow = w->RootWindow ? w->RootWindow->ID : w->ID; r.isWindow = is_window;
    if (is_window) { r.clipMin = a; r.clipMax = b; } else { r.clipMin = w->InnerClipRect.Min; r.clipMax = w->InnerClipRect.Max; }
    r.area = (b.x - a.x) * (b.y - a.y);
    P->rects.push_back(r);
}
static void RecItem(Project* P, const Node& n) { Rec(P, n, ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); }
static int PushStyle(Project* P, const Node& n, int* out_vars, bool* out_font) {
    int colors = 0; *out_vars = 0; *out_font = false;
    const JVal* sc = n.p.get("sc");
    if (sc && sc->t == JVal::Obj && !sc->o.empty()) for (int i = 0; i < ImGuiCol_COUNT; i++) {
        const JVal* c = sc->get(ImGui::GetStyleColorName(i));
        if (c) { ImGui::PushStyleColor(i, ParseColor(c, ImVec4(1, 1, 1, 1))); colors++; }
    }
    const JVal* sv = n.p.get("sv");
    if (sv && sv->t == JVal::Obj && !sv->o.empty()) for (size_t i = 0; i < IM_ARRAYSIZE(kStyleVars); i++) {
        const JVal* v = sv->get(kStyleVars[i].name); if (!v) continue;
        if (kStyleVars[i].count == 1 && v->t == JVal::Num) { ImGui::PushStyleVar(kStyleVars[i].idx, (float)v->n); (*out_vars)++; }
        else if (kStyleVars[i].count == 2 && v->t == JVal::Arr && v->a.size() >= 2) { ImGui::PushStyleVar(kStyleVars[i].idx, ImVec2((float)v->a[0].n, (float)v->a[1].n)); (*out_vars)++; }
    }
    float alpha = n.f("alpha", 1.0f);
    if (alpha < 1.0f) { ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * (alpha < 0.02f ? 0.02f : alpha)); (*out_vars)++; }
    const char* font = n.s("font");
    if (*font) for (size_t i = 0; i < P->fonts.size(); i++) if (P->fonts[i].id == font && P->fonts[i].font) {
#if IMGUI_VERSION_NUM >= 19200
        ImGui::PushFont(P->fonts[i].font, P->fonts[i].font->LegacySize);
#else
        ImGui::PushFont(P->fonts[i].font);
#endif
        *out_font = true; break;
    }
    return colors;
}
static void PopStyle(int colors, int vars, bool font) { if (font) ImGui::PopFont(); if (vars) ImGui::PopStyleVar(vars); if (colors) ImGui::PopStyleColor(colors); }
static void RunEvent(Project* P, const Node& n, const char* kind) {
#ifdef IMFORGE_LUA
    const char* code = n.s(!strcmp(kind, "click") ? "onClickLua" : "onChangeLua");
    if (*code && P->L) { std::string name = n.id + "." + kind; ImXLua::Run(P->L, name.c_str(), code); }
#endif
    if (P->host.event) P->host.event(n.id.c_str(), kind);
}
static int FxKind(NodeType t) {
    switch (t) {
    case T_Button: return ImX::Kind_Button;
    case T_Checkbox: case T_SliderFloat: case T_SliderInt: case T_DragFloat: case T_DragInt: case T_InputText: case T_InputInt: case T_InputFloat: case T_Combo: case T_Radio: return ImX::Kind_Frame;
    case T_Selectable: case T_Header: case T_Tree: return ImX::Kind_Header;
    default: return ImX::Kind_None;
    }
}
static bool NodeFx(Project* P, const Node& n, int kind, ImX::ItemFx* fx) {
    if (n.b("fxOn")) {
        fx->smooth = n.b("fxSmooth", true); fx->hoverDur = n.f("fxHoverDur", 0.15f); fx->hoverEase = n.ease("fxEase");
        fx->hoverScale = n.f("fxHoverScale", 1.0f); fx->pressScale = n.f("fxPressScale", 1.0f);
        fx->glow = n.b("fxGlow"); fx->glowHoverOnly = n.b("fxGlowHover"); fx->glowCol = n.col("fxGlowCol", IM_COL32(80, 140, 255, 160)); fx->glowSize = n.f("fxGlowSize", 14.0f);
        fx->appear = n.i("fxAppear"); fx->appearDur = n.f("fxAppearDur", 0.35f); fx->appearDelay = n.f("fxAppearDelay", 0.0f); fx->appearDist = n.f("fxAppearDist", 18.0f); fx->appearEase = n.ease("fxAppearEase");
        fx->loop = n.i("fxLoop"); fx->loopSpeed = n.f("fxLoopSpeed", 1.0f); fx->loopAmount = n.f("fxLoopAmt", 0.5f);
        return true;
    }
    if (P->globalFxOn && kind != ImX::Kind_None && !n.b("fxOff")) { *fx = P->globalFx; return true; }
    return false;
}
static std::string Label(const Node& n, const char* key = "label") { std::string s = n.s(key); s += "##"; s += n.id; return s; }
static std::vector<std::string> Items(const Node& n) {
    std::vector<std::string> out; const JVal* v = n.p.get("items");
    if (v && v->t == JVal::Arr) for (size_t i = 0; i < v->a.size(); i++) if (v->a[i].t == JVal::Str) out.push_back(v->a[i].s);
    return out;
}
static void DoActions(Project* P, const Node& n) {
    const char* a = n.s("actOpenPopup"); if (*a) ImGui::OpenPopup(a);
    a = n.s("actToggle"); if (*a) { bool* b = Bool(P, a); *b = !*b; }
    a = n.s("actSetVar"); if (*a) *Int(P, a) = n.i("actSetVal");
    a = n.s("actNotify"); if (*a) ImX::Notify(Subst(P, a).c_str(), n.i("actNotifyKind"), 3.0f);
}
static void DrawShapes(Project* P, const Node& n, ImVec2 o) {
    const JVal* sh = n.p.get("shapes"); if (!sh || sh->t != JVal::Arr) return;
    ImDrawList* dl = ImGui::GetWindowDrawList(); float al = ImGui::GetStyle().Alpha;
    for (size_t i = 0; i < sh->a.size(); i++) {
        const JVal& s = sh->a[i]; if (s.t != JVal::Obj) continue;
        const char* k = s.str("k", "rect");
        ImVec2 a(o.x + (float)s.num("x", 0), o.y + (float)s.num("y", 0)), b(o.x + (float)s.num("x2", 40), o.y + (float)s.num("y2", 40));
        ImU32 c = ImX::MulAlpha(ImGui::ColorConvertFloat4ToU32(ParseColor(s.get("col"), ImVec4(1, 1, 1, 1))), al), c2 = ImX::MulAlpha(ImGui::ColorConvertFloat4ToU32(ParseColor(s.get("col2"), ImVec4(0.3f, 0.5f, 1, 1))), al);
        float th = (float)s.num("th", 1.5), rd = (float)s.num("round", 0), r = (float)s.num("r", 12);
        if (!strcmp(k, "rect")) dl->AddRect(a, b, c, rd, 0, th);
        else if (!strcmp(k, "rectf")) dl->AddRectFilled(a, b, c, rd);
        else if (!strcmp(k, "grad")) ImX::GradientRect(dl, a, b, c, c2, (float)s.num("angle", 0), rd);
        else if (!strcmp(k, "glow")) ImX::Glow(dl, a, b, c, (float)s.num("size", 12), rd);
        else if (!strcmp(k, "circle")) dl->AddCircle(a, r, c, 0, th);
        else if (!strcmp(k, "circlef")) dl->AddCircleFilled(a, r, c);
        else if (!strcmp(k, "line")) dl->AddLine(a, b, c, th);
        else if (!strcmp(k, "text")) dl->AddText(a, c, Subst(P, s.str("text", "Text")).c_str());
    }
}

static void RenderWidget(Project* P, Node& n, bool* clicked, bool* changed, bool* recorded) {
    float w = n.f("w"), h = n.f("h");
    switch (n.t) {
    case T_Text: {
        std::string t = Subst(P, n.s("text", "Text")); int kind = n.i("kind"), tfx = n.i("tfx");
        bool colored = n.b("colored"); if (colored) ImGui::PushStyleColor(ImGuiCol_Text, n.colv("color"));
        if (tfx > 0) ImX::TextFx(t.c_str(), tfx, n.col("tfxA", 0), n.col("tfxB", 0), n.f("tfxSpeed", 1.0f));
        else if (kind == 1) ImGui::TextWrapped("%s", t.c_str());
        else if (kind == 2) ImGui::TextDisabled("%s", t.c_str());
        else if (kind == 3) ImGui::BulletText("%s", t.c_str());
        else ImGui::TextUnformatted(t.c_str());
        if (colored) ImGui::PopStyleColor();
        break; }
    case T_Button:
        *clicked = ImX::Button(Label(n).c_str(), ImVec2(w, h), n.i("variant"), n.col("colA", 0), n.col("colB", 0), n.f("gradAngle"), n.f("rounding", -1.0f));
        break;
    case T_Checkbox: { bool* v = Bool(P, n.s("var"));
        *changed = n.i("variant") == 1 ? ImX::Checkbox(Label(n).c_str(), v, n.col("accent", 0)) : ImGui::Checkbox(Label(n).c_str(), v);
        break; }
    case T_Toggle: { bool* v = Bool(P, n.s("var")); ImX::ToggleStyle st; st.width = n.f("tw"); st.height = n.f("th"); st.colOn = n.col("colOn", 0); st.colOff = n.col("colOff", 0); st.colKnob = n.col("colKnob", 0);
        st.labelLeft = n.b("labelLeft"); st.dur = n.f("dur", 0.18f); st.ease = n.ease("ease");
        *changed = ImX::Toggle(Label(n).c_str(), v, st); break; }
    case T_Radio: { int* v = Int(P, n.s("var")); int val = n.i("value"); if (ImGui::RadioButton(Label(n).c_str(), *v == val)) { *v = val; *changed = true; } break; }
    case T_SliderFloat: { float* v = Float(P, n.s("var")); const char* fmt = SafeFmt(n.s("fmt"), false, "%.2f");
        if (n.i("variant") == 1) { ImX::SliderStyle st; st.colA = n.col("colA", 0); st.colB = n.col("colB", 0); st.trackHeight = n.f("trackH", 5.0f); st.knobRadius = n.f("knobR", 8.0f); st.showValue = n.b("showValue", true);
            *changed = ImX::SliderFloat(Label(n).c_str(), v, n.f("min"), n.f("max", 1.0f), fmt, st); }
        else *changed = ImGui::SliderFloat(Label(n).c_str(), v, n.f("min"), n.f("max", 1.0f), fmt);
        break; }
    case T_SliderInt: { int* v = Int(P, n.s("var")); const char* fmt = SafeFmt(n.s("fmt"), true, "%d");
        if (n.i("variant") == 1) { ImX::SliderStyle st; st.colA = n.col("colA", 0); st.colB = n.col("colB", 0); st.trackHeight = n.f("trackH", 5.0f); st.knobRadius = n.f("knobR", 8.0f); st.showValue = n.b("showValue", true);
            *changed = ImX::SliderInt(Label(n).c_str(), v, n.i("min"), n.i("max", 100), fmt, st); }
        else *changed = ImGui::SliderInt(Label(n).c_str(), v, n.i("min"), n.i("max", 100), fmt);
        break; }
    case T_DragFloat: *changed = ImGui::DragFloat(Label(n).c_str(), Float(P, n.s("var")), n.f("speed", 0.1f), n.f("min"), n.f("max"), SafeFmt(n.s("fmt"), false, "%.2f")); break;
    case T_DragInt: *changed = ImGui::DragInt(Label(n).c_str(), Int(P, n.s("var")), n.f("speed", 1.0f), n.i("min"), n.i("max"), SafeFmt(n.s("fmt"), true, "%d")); break;
    case T_InputText: { std::string* v = String(P, n.s("var")); int cap = n.i("maxLen", 128); if (cap < 2) cap = 2; if (cap > 4096) cap = 4096;
        std::vector<char> buf((size_t)cap); snprintf(buf.data(), buf.size(), "%s", v->c_str());
        ImGuiInputTextFlags fl = n.b("password") ? ImGuiInputTextFlags_Password : 0; const char* hint = n.s("hint");
        if (n.b("multiline")) *changed = ImGui::InputTextMultiline(Label(n).c_str(), buf.data(), buf.size(), ImVec2(w, h), fl);
        else if (*hint) *changed = ImGui::InputTextWithHint(Label(n).c_str(), hint, buf.data(), buf.size(), fl);
        else *changed = ImGui::InputText(Label(n).c_str(), buf.data(), buf.size(), fl);
        if (*changed) *v = buf.data();
        break; }
    case T_InputInt: *changed = ImGui::InputInt(Label(n).c_str(), Int(P, n.s("var")), n.i("step", 1)); break;
    case T_InputFloat: *changed = ImGui::InputFloat(Label(n).c_str(), Float(P, n.s("var")), n.f("step"), 0.0f, SafeFmt(n.s("fmt"), false, "%.3f")); break;
    case T_Combo: { std::vector<std::string> it = Items(n); std::string z; for (size_t i = 0; i < it.size(); i++) { z += it[i]; z.push_back('\0'); } z.push_back('\0');
        *changed = ImGui::Combo(Label(n).c_str(), Int(P, n.s("var")), z.c_str()); break; }
    case T_ListBox: { std::vector<std::string> it = Items(n); std::vector<const char*> ptrs; for (size_t i = 0; i < it.size(); i++) ptrs.push_back(it[i].c_str());
        *changed = ImGui::ListBox(Label(n).c_str(), Int(P, n.s("var")), ptrs.empty() ? 0 : &ptrs[0], (int)ptrs.size(), n.i("rows", 4)); break; }
    case T_ColorEdit: { float* c = Color(P, n.s("var")); ImGuiColorEditFlags fl = 0; if (n.b("noInputs")) fl |= ImGuiColorEditFlags_NoInputs; if (n.b("noLabel")) fl |= ImGuiColorEditFlags_NoLabel; bool alpha = n.b("alphaCh", true);
        if (alpha) fl |= ImGuiColorEditFlags_AlphaBar;
        if (n.b("picker")) *changed = alpha ? ImGui::ColorPicker4(Label(n).c_str(), c, fl) : ImGui::ColorPicker3(Label(n).c_str(), c, fl);
        else *changed = alpha ? ImGui::ColorEdit4(Label(n).c_str(), c, fl) : ImGui::ColorEdit3(Label(n).c_str(), c, fl);
        break; }
    case T_Progress: { const char* var = n.s("var"); float frac = *var ? *Float(P, var) : n.f("value", 0.6f); std::string ov = Subst(P, n.s("overlay"));
        if (n.i("variant") == 1) ImX::ProgressBar(n.id.c_str(), frac, ImVec2(w == 0 ? -1.0f : w, h), ov.c_str(), n.col("colA", 0), n.col("colB", 0), n.f("rounding", -1.0f), n.b("stripes"));
        else ImGui::ProgressBar(frac, ImVec2(w == 0 ? -FLT_MIN : w, h), ov.empty() ? (n.b("noText") ? "" : (const char*)0) : ov.c_str());
        break; }
    case T_Separator: { const char* t = n.s("text"); if (*t) ImX::SeparatorText(t); else ImGui::Separator(); break; }
    case T_Spacing: ImGui::Spacing(); break;
    case T_Dummy: ImGui::Dummy(ImVec2(w < 1 ? 1 : w, h < 1 ? 1 : h)); break;
    case T_NewLine: ImGui::NewLine(); break;
    case T_Selectable: { bool* v = Bool(P, n.s("var")); *changed = ImGui::Selectable(Label(n).c_str(), v, 0, ImVec2(w, h)); break; }
    case T_Image: { int iw = 0, ih = 0; ImTextureID tex = (ImTextureID)0; const char* src = n.s("src");
        if (*src && P->host.loadImage) tex = P->host.loadImage(src, &iw, &ih);
        ImVec2 sz(w > 0 ? w : (iw > 0 ? (float)iw : 64.0f), h > 0 ? h : (ih > 0 ? (float)ih : 64.0f));
        ImVec2 a = ImGui::GetCursorScreenPos(); ImGui::Dummy(sz); ImVec2 b(a.x + sz.x, a.y + sz.y); ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 tint = ImX::MulAlpha(n.col("tint", IM_COL32_WHITE), ImGui::GetStyle().Alpha);
        if (tex) dl->AddImageRounded(tex, a, b, ImVec2(0, 0), ImVec2(1, 1), tint, n.f("rounding"));
        else { dl->AddRectFilled(a, b, IM_COL32(120, 120, 140, 60), n.f("rounding")); dl->AddRect(a, b, IM_COL32(160, 160, 180, 140), n.f("rounding")); dl->AddLine(a, b, IM_COL32(160, 160, 180, 90)); dl->AddLine(ImVec2(b.x, a.y), ImVec2(a.x, b.y), IM_COL32(160, 160, 180, 90)); }
        break; }
    case T_Segmented: { std::vector<std::string> it = Items(n); std::vector<const char*> ptrs; for (size_t i = 0; i < it.size(); i++) ptrs.push_back(it[i].c_str());
        *changed = ImX::Segmented(n.id.c_str(), Int(P, n.s("var")), ptrs.empty() ? 0 : &ptrs[0], (int)ptrs.size(), ImVec2(w, h), n.col("accent", 0)); break; }
    case T_Spinner: ImX::Spinner(n.id.c_str(), n.f("radius", 10.0f), n.f("thick", 3.0f), n.col("color", 0), n.f("speed", 1.0f)); break;
    case T_Badge: ImX::Badge(Subst(P, n.s("text", "NEW")).c_str(), n.col("bg", 0), n.col("fg", 0), n.f("rounding", -1.0f)); break;
    case T_Plot: { float vals[64]; int cnt = n.i("count", 48); if (cnt < 2) cnt = 2; if (cnt > 64) cnt = 64; int src = n.i("source"); float tm = (float)ImGui::GetTime() * n.f("speed", 1.0f);
        for (int i = 0; i < cnt; i++) { float x = (float)i * 0.3f + tm * 2.0f;
            vals[i] = src == 1 ? 0.5f + 0.5f * sinf(x) * cosf(x * 0.37f + 1.3f) : src == 2 ? fmodf(x * 0.25f, 1.0f) : 0.5f + 0.5f * sinf(x); }
        ImVec2 sz(w, h > 0 ? h : 60.0f);
        if (n.i("kind") == 1) ImGui::PlotHistogram(Label(n).c_str(), vals, cnt, 0, 0, 0.0f, 1.0f, sz); else ImGui::PlotLines(Label(n).c_str(), vals, cnt, 0, 0, 0.0f, 1.0f, sz);
        break; }
    case T_Draw: { ImVec2 o = ImGui::GetCursorScreenPos(); ImGui::Dummy(ImVec2(w > 0 ? w : 120.0f, h > 0 ? h : 60.0f)); DrawShapes(P, n, o); break; }
    case T_Code: {
        ImVec2 a = ImGui::GetCursorScreenPos();
#ifdef IMFORGE_LUA
        const char* code = n.s("lua"); if (*code && P->L) ImXLua::Run(P->L, n.id.c_str(), code);
#endif
        ImVec2 b = ImGui::GetCursorScreenPos();
        if (P->edit) { float aw = ImGui::GetContentRegionAvail().x; if (b.y - a.y < 4.0f) { ImGui::TextDisabled("</> %s", n.s("label", "code")); RecItem(P, n); } else Rec(P, n, a, ImVec2(a.x + aw, b.y)); *recorded = true; }
        break; }
    case T_Group: ImGui::BeginGroup(); RenderChildren(P, n); ImGui::EndGroup(); break;
    case T_Row: { ImGui::BeginGroup(); float sp = n.f("spacing", -1.0f); for (size_t i = 0; i < n.ch.size(); i++) RenderNode(P, n.ch[i], i == 0 ? 1 : 2, sp); ImGui::EndGroup(); break; }
    case T_Child: { ImGuiWindowFlags fl = 0; if (n.b("noScrollbar")) fl |= ImGuiWindowFlags_NoScrollbar; if (n.b("hScroll")) fl |= ImGuiWindowFlags_HorizontalScrollbar;
        ImGui::BeginChild(n.id.c_str(), ImVec2(w, h), n.b("border", true), fl); RenderChildren(P, n); ImGui::EndChild(); break; }
    case T_TabBar: { ImGuiTabBarFlags fl = 0; if (n.b("reorder")) fl |= ImGuiTabBarFlags_Reorderable; if (n.b("scroll")) fl |= ImGuiTabBarFlags_FittingPolicyScroll;
        ImVec2 a = ImGui::GetCursorScreenPos();
        if (ImGui::BeginTabBar(n.id.c_str(), fl)) {
            for (size_t i = 0; i < n.ch.size(); i++) { Node& c = n.ch[i]; if (c.t != T_TabItem) continue;
                if (!P->edit && !EvalCond(P, c.s("cond"))) continue;
                ImGuiTabItemFlags tf = (P->edit && c.reveal) ? ImGuiTabItemFlags_SetSelected : 0;
                bool open = ImGui::BeginTabItem(Label(c).c_str(), 0, tf); RecItem(P, c);
                if (open) { RenderChildren(P, c); ImGui::EndTabItem(); } }
            ImGui::EndTabBar(); }
        if (P->edit) { ImVec2 b = ImGui::GetCursorScreenPos(); Rec(P, n, a, ImVec2(a.x + ImGui::GetContentRegionAvail().x, b.y)); *recorded = true; }
        break; }
    case T_NavTabs: { int* sel = Int(P, n.s("var")); bool vert = n.b("vertical", true);
        ImX::NavStyle st; st.kind = n.i("navKind"); st.accent = n.col("accent", 0); st.rounding = n.f("rounding", -1.0f); st.dur = n.f("dur", 0.22f); st.itemHeight = n.f("itemH"); st.ease = n.ease("ease");
        ImGui::BeginGroup();
        ImX::BeginNav((n.id + "_nav").c_str(), vert, n.f("navSize", vert ? 140.0f : 0.0f), st);
        int count = 0;
        for (size_t i = 0; i < n.ch.size(); i++) { Node& c = n.ch[i]; if (c.t != T_Page) continue;
            if (ImX::NavItem(Label(c).c_str(), *sel == count)) { *sel = count; *changed = true; }
            RecItem(P, c); if (P->edit && c.reveal) *sel = count; count++; }
        ImX::EndNav();
        if (vert) ImGui::SameLine();
        if (*sel < 0) *sel = 0; if (*sel >= count && count > 0) *sel = count - 1;
        ImGui::BeginChild((n.id + "_page").c_str(), ImVec2(0, 0), n.b("pageBorder"));
        count = 0;
        for (size_t i = 0; i < n.ch.size(); i++) { Node& c = n.ch[i]; if (c.t != T_Page) continue; if (count++ == *sel) RenderChildren(P, c); }
        ImX::PageTransition("pt", *sel, n.i("pageAnim"), n.f("pageAnimDur", 0.25f), n.ease("pageEase"), n.f("pageDist", 24.0f));
        ImGui::EndChild();
        ImGui::EndGroup();
        break; }
    case T_Header: { if (P->edit && n.reveal) ImGui::SetNextItemOpen(true); else ImGui::SetNextItemOpen(n.b("open", true), ImGuiCond_Once);
        bool open = ImGui::CollapsingHeader(Label(n).c_str()); RecItem(P, n); *recorded = true; if (open) RenderChildren(P, n); break; }
    case T_Tree: { if (P->edit && n.reveal) ImGui::SetNextItemOpen(true); else ImGui::SetNextItemOpen(n.b("open", true), ImGuiCond_Once);
        bool open = ImGui::TreeNodeEx(Label(n).c_str(), n.b("framed") ? ImGuiTreeNodeFlags_Framed : 0); RecItem(P, n); *recorded = true; if (open) { RenderChildren(P, n); ImGui::TreePop(); } break; }
    case T_Table: { int cols = n.i("columns", 2); if (cols < 1) cols = 1; if (cols > 32) cols = 32; ImGuiTableFlags fl = 0;
        if (n.b("borders", true)) fl |= ImGuiTableFlags_Borders; if (n.b("rowBg")) fl |= ImGuiTableFlags_RowBg; if (n.b("resizable")) fl |= ImGuiTableFlags_Resizable; if (n.b("stretch", true)) fl |= ImGuiTableFlags_SizingStretchSame;
        if (ImGui::BeginTable(n.id.c_str(), cols, fl, ImVec2(w, 0))) {
            std::vector<std::string> hd = Items(n);
            if (!hd.empty()) { for (int i = 0; i < cols; i++) ImGui::TableSetupColumn(i < (int)hd.size() ? hd[(size_t)i].c_str() : ""); ImGui::TableHeadersRow(); }
            for (size_t i = 0; i < n.ch.size(); i++) { ImGui::TableNextColumn(); RenderNode(P, n.ch[i], 1, 0); }
            ImGui::EndTable(); }
        break; }
    case T_Popup: { const char* pid = n.s("popupId", "popup"); bool modal = n.b("modal");
        if (P->edit && n.reveal && !ImGui::IsPopupOpen(pid)) ImGui::OpenPopup(pid);
        bool open = modal ? ImGui::BeginPopupModal(pid, 0, ImGuiWindowFlags_AlwaysAutoResize) : ImGui::BeginPopup(pid);
        if (open) { ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize(); Rec(P, n, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), true);
            RenderChildren(P, n); if (P->edit && !n.reveal) ImGui::CloseCurrentPopup(); ImGui::EndPopup(); }
        *recorded = true; break; }
    case T_MenuBar: if (ImGui::BeginMenuBar()) { RenderChildren(P, n); ImGui::EndMenuBar(); } *recorded = true; break;
    case T_Menu: { if (P->edit && n.reveal) ImGui::SetNextWindowBgAlpha(1.0f);
        bool open = ImGui::BeginMenu(Label(n).c_str()); RecItem(P, n); *recorded = true; if (open) { RenderChildren(P, n); ImGui::EndMenu(); } break; }
    case T_MenuItem: { const char* var = n.s("var"); *clicked = ImGui::MenuItem(Label(n).c_str(), n.s("shortcut"), *var ? Bool(P, var) : (bool*)0); break; }
    default: break;
    }
}

static void RenderNode(Project* P, Node& n, int row_mode, float row_spacing) {
    if (n.t == T_Window || n.t == T_TabItem || n.t == T_Page || n.t == T_Unknown) return;
    if (!P->edit && !EvalCond(P, n.s("cond"))) return;
    float gap = n.f("gapTop"); if (gap > 0 && row_mode == 0) ImGui::Dummy(ImVec2(1, gap));
    if (row_mode == 2) ImGui::SameLine(0.0f, row_spacing);
    else if (row_mode == 0 && n.b("sameLine")) ImGui::SameLine(n.f("slOffset"), n.f("slSpacing", -1.0f));
    float indent = n.f("indent"); if (indent != 0) ImGui::Indent(indent);
    if (n.b("posAbs")) ImGui::SetCursorPos(ImVec2(n.f("x"), n.f("y")));
    else { int align = n.i("align"); if (align > 0 && n.lastW > 0) { float off = (ImGui::GetContentRegionAvail().x - n.lastW) * (align == 1 ? 0.5f : 1.0f); if (off > 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off); } }
    int vars = 0; bool font = false; int colors = PushStyle(P, n, &vars, &font);
    const char* dc = n.s("disabledCond"); bool disabled = *dc && EvalCond(P, dc);
    if (disabled) ImGui::BeginDisabled(true);
    float w = n.f("w");
    if (w != 0) switch (n.t) { case T_SliderFloat: case T_SliderInt: case T_DragFloat: case T_DragInt: case T_InputText: case T_InputInt: case T_InputFloat: case T_Combo: case T_ListBox: case T_ColorEdit: ImGui::SetNextItemWidth(w); break; default: break; }
    ImX::ItemFx fx; bool has_fx = n.t != T_Popup && n.t != T_MenuBar && NodeFx(P, n, FxKind(n.t), &fx);
    if (has_fx) ImX::BeginItemFx(n.id.c_str(), FxKind(n.t), fx);
    bool clicked = false, changed = false, recorded = false;
    RenderWidget(P, n, &clicked, &changed, &recorded);
    if (has_fx) ImX::EndItemFx();
    if (n.t != T_Popup && n.t != T_MenuBar) {
        if (!recorded) RecItem(P, n);
        n.lastW = ImGui::GetItemRectSize().x;
        const char* tip = n.s("tooltip");
        if (*tip && !P->edit && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", Subst(P, tip).c_str());
    }
    if (clicked) { DoActions(P, n); RunEvent(P, n, "click"); }
    if (changed) RunEvent(P, n, "change");
    if (disabled) ImGui::EndDisabled();
    PopStyle(colors, vars, font);
    if (indent != 0) ImGui::Unindent(indent);
}

static void RenderWindow(Project* P, Node& n) {
    if (!P->edit && !EvalCond(P, n.s("cond"))) return;
    bool* open = 0; const char* ov = n.s("openVar");
    if (*ov) open = Bool(P, ov);
    bool forced = true; bool* want = P->edit ? &forced : open;
    float x = n.f("x", 60), y = n.f("y", 60), w = n.f("w", 360), h = n.f("h", 300);
    bool geom_changed = !n.geomInit || n.gx != x || n.gy != y || n.gw != w || n.gh != h;
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoSavedSettings;
    if (n.b("noTitleBar")) fl |= ImGuiWindowFlags_NoTitleBar; if (n.b("noResize")) fl |= ImGuiWindowFlags_NoResize; if (n.b("noMove")) fl |= ImGuiWindowFlags_NoMove;
    if (n.b("noCollapse")) fl |= ImGuiWindowFlags_NoCollapse; if (n.b("noScrollbar")) fl |= ImGuiWindowFlags_NoScrollbar; if (n.b("autoResize")) fl |= ImGuiWindowFlags_AlwaysAutoResize;
    if (n.b("noBackground")) fl |= ImGuiWindowFlags_NoBackground; if (n.b("noBringToFront")) fl |= ImGuiWindowFlags_NoBringToFrontOnFocus;
    for (size_t i = 0; i < n.ch.size(); i++) if (n.ch[i].t == T_MenuBar) fl |= ImGuiWindowFlags_MenuBar;
    if (geom_changed || P->edit) {
        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
        if (!(fl & ImGuiWindowFlags_AlwaysAutoResize)) ImGui::SetNextWindowSize(ImVec2(w < 8 ? 8 : w, h < 8 ? 8 : h), ImGuiCond_Always);
        if (P->edit) ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
        n.geomInit = true; n.gx = x; n.gy = y; n.gw = w; n.gh = h;
    }
    float bga = n.f("bgAlpha", -1.0f); if (bga >= 0.0f) ImGui::SetNextWindowBgAlpha(bga);
    int vars = 0; bool font = false; int colors = PushStyle(P, n, &vars, &font);
    ImX::WindowFx fx;
    fx.openAnim = n.i("wfxOpen"); fx.openDur = n.f("wfxOpenDur", 0.25f); fx.openDist = n.f("wfxOpenDist", 40.0f); fx.openEase = n.ease("wfxOpenEase");
    fx.shadow = n.b("wfxShadow"); fx.shadowCol = n.col("wfxShadowCol", IM_COL32(0, 0, 0, 140)); fx.shadowSize = n.f("wfxShadowSize", 24.0f); fx.shadowOffset = ImVec2(n.f("wfxShadowX"), n.f("wfxShadowY", 6.0f));
    fx.grad = n.b("wfxGrad"); fx.gradA = n.col("wfxGradA", IM_COL32(30, 30, 60, 255)); fx.gradB = n.col("wfxGradB", IM_COL32(15, 15, 25, 255)); fx.gradAngle = n.f("wfxGradAngle", 90.0f); fx.gradSpeed = n.f("wfxGradSpeed");
    fx.border = n.b("wfxBorder"); fx.borderA = n.col("wfxBorderA", IM_COL32(90, 130, 255, 255)); fx.borderB = n.col("wfxBorderB", IM_COL32(200, 80, 255, 255)); fx.borderThickness = n.f("wfxBorderThick", 1.5f); fx.borderSpeed = n.f("wfxBorderSpeed", 60.0f);
    fx.particles = n.b("wfxParticles"); fx.pCount = n.i("wfxPCount", 40); fx.pCol = n.col("wfxPCol", IM_COL32(255, 255, 255, 90)); fx.pSpeed = n.f("wfxPSpeed", 18.0f); fx.pSize = n.f("wfxPSize", 1.8f);
    fx.pLinks = n.b("wfxPLinks", true); fx.pLinkDist = n.f("wfxPLinkDist", 80.0f);
    fx.topLine = n.b("wfxTopLine"); fx.topA = n.col("wfxTopA", IM_COL32(90, 130, 255, 255)); fx.topB = n.col("wfxTopB", IM_COL32(200, 80, 255, 255)); fx.topHeight = n.f("wfxTopH", 2.0f);
    std::string name = std::string(n.s("title", "Window")) + "###" + n.id;
    bool vis = ImX::BeginWindow(name.c_str(), want, fl, fx, n.b("closable"));
    if (ImX::Ctx().wstack.Size > 0 && ImX::Ctx().wstack.back().began) { ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize(); Rec(P, n, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), true); }
    if (vis) RenderChildren(P, n);
    ImX::EndWindow();
    PopStyle(colors, vars, font);
}

void Render(Project* p) {
    p->rects.clear();
#ifdef IMFORGE_LUA
    if (p->L) {
        if (!p->luaInit) { p->luaInit = true; if (!p->luaGlobal.empty() && ImXLua::Run(p->L, "global", p->luaGlobal.c_str())) ImXLua::CallGlobal(p->L, "init"); }
        ImXLua::CallGlobal(p->L, "frame");
    }
#endif
    for (size_t i = 0; i < p->nodes.size(); i++) {
        Node& n = p->nodes[i];
        if (n.t == T_Window) RenderWindow(p, n);
#ifdef IMFORGE_LUA
        else if (n.t == T_Code && p->L) { const char* code = n.s("lua"); if (*code) ImXLua::Run(p->L, n.id.c_str(), code); }
#endif
    }
    ImX::RenderNotifications();
}

// ============================================================ editor support
void SetEditMode(Project* p, bool edit) { p->edit = edit; }
static bool MarkReveal(std::vector<Node>& nodes, const std::string& id) {
    bool any = false;
    for (size_t i = 0; i < nodes.size(); i++) { Node& n = nodes[i]; bool in = MarkReveal(n.ch, id); n.reveal = in || (!id.empty() && n.id == id); any = any || n.reveal; }
    return any;
}
void SetSelection(Project* p, const char* node_id) { p->selection = node_id ? node_id : ""; MarkReveal(p->nodes, p->selection); }
const std::vector<NodeRect>& Rects(Project* p) { return p->rects; }
const NodeRect* FindRect(Project* p, const char* node_id) { for (size_t i = 0; i < p->rects.size(); i++) if (p->rects[i].id == node_id) return &p->rects[i]; return 0; }
const char* HitTest(Project* p, ImVec2 pos) {
    ImGuiContext& g = *ImGui::GetCurrentContext(); ImGuiWindow* top = 0;
    for (int i = g.Windows.Size - 1; i >= 0 && !top; i--) {
        ImGuiWindow* w = g.Windows[i];
        if (!(w->Active || w->WasActive) || w->Hidden) continue;
        if (w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip)) continue;
        if (!w->Rect().Contains(pos)) continue;
        for (size_t k = 0; k < p->rects.size(); k++) if (p->rects[k].rootWindow == w->ID) { top = w; break; }
    }
    if (!top) return "";
    const NodeRect* best = 0;
    for (size_t k = 0; k < p->rects.size(); k++) {
        const NodeRect& r = p->rects[k]; if (r.rootWindow != top->ID) continue;
        if (pos.x < r.min.x || pos.y < r.min.y || pos.x > r.max.x || pos.y > r.max.y) continue;
        if (pos.x < r.clipMin.x || pos.y < r.clipMin.y || pos.x > r.clipMax.x || pos.y > r.clipMax.y) continue;
        if (!best || r.area <= best->area) best = &r;
    }
    return best ? best->id.c_str() : "";
}
static Node* FindNode(std::vector<Node>& nodes, const char* id) {
    for (size_t i = 0; i < nodes.size(); i++) { if (nodes[i].id == id) return &nodes[i]; Node* r = FindNode(nodes[i].ch, id); if (r) return r; }
    return 0;
}
bool GetNodeGeom(Project* p, const char* node_id, float* x, float* y, float* w, float* h, bool* is_window, bool* is_abs) {
    Node* n = FindNode(p->nodes, node_id); if (!n) return false;
    bool win = n->t == T_Window;
    if (x) *x = n->f("x", win ? 60.0f : 0.0f); if (y) *y = n->f("y", win ? 60.0f : 0.0f); if (w) *w = n->f("w", win ? 360.0f : 0.0f); if (h) *h = n->f("h", win ? 300.0f : 0.0f);
    if (is_window) *is_window = win; if (is_abs) *is_abs = n->b("posAbs");
    return true;
}
void SetNodeGeom(Project* p, const char* node_id, float x, float y, float w, float h) {
    Node* n = FindNode(p->nodes, node_id); if (!n) return;
    n->p.setNum("x", x); n->p.setNum("y", y); n->p.setNum("w", w); n->p.setNum("h", h);
}

} // namespace ImForge
