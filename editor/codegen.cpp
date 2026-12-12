#include "codegen.h"
#include "imgui.h"
#include "imforge_runtime.h"
#include <map>
#include <set>
#include <stdarg.h>
#include <ctype.h>
#include <math.h>
#include <algorithm>

namespace Codegen {
using Doc::JVal;

// ============================================================ helpers
struct Writer {
    std::string s; int ind;
    Writer() : ind(0) {}
    void raw(const std::string& t) { s += t; }
    static std::string vfmt(const char* fmt, va_list ap) {
        va_list cp; va_copy(cp, ap); int n = vsnprintf(0, 0, fmt, cp); va_end(cp);
        std::string r; if (n <= 0) return r; r.resize((size_t)n + 1); vsnprintf(&r[0], r.size(), fmt, ap); r.resize((size_t)n); return r;
    }
    void line(const char* fmt, ...) IM_FMTARGS(2) {
        va_list ap; va_start(ap, fmt); std::string t = vfmt(fmt, ap); va_end(ap);
        s.append((size_t)(ind * 4), ' '); s += t; s.push_back('\n');
    }
    void text(const std::string& t) { s.append((size_t)(ind * 4), ' '); s += t; s.push_back('\n'); }
    // user code, re-indented line by line
    void block(const std::string& code) {
        size_t pos = 0;
        while (pos <= code.size()) {
            size_t e = code.find('\n', pos); if (e == std::string::npos) e = code.size();
            std::string l = code.substr(pos, e - pos); while (!l.empty() && (l[l.size() - 1] == '\r' || l[l.size() - 1] == ' ')) l.erase(l.size() - 1);
            if (l.empty()) s.push_back('\n'); else text(l);
            pos = e + 1;
        }
    }
    void open(const char* fmt, ...) IM_FMTARGS(2) {
        va_list ap; va_start(ap, fmt); std::string t = vfmt(fmt, ap); va_end(ap);
        s.append((size_t)(ind * 4), ' '); s += t; s.push_back('\n'); ind++;
    }
    void close(const char* tail = "}") { ind--; text(tail); }
};
static std::string Fl(double v) {
    char b[48];
    if (v == floor(v) && fabs(v) < 1e9) snprintf(b, sizeof(b), "%.1ff", v);
    else { snprintf(b, sizeof(b), "%.6g", v); if (!strchr(b, '.') && !strchr(b, 'e')) strcat(b, ".0"); strcat(b, "f"); }
    return b;
}
static std::string Int(double v) { char b[32]; snprintf(b, sizeof(b), "%d", (int)v); return b; }
static std::string Str(const std::string& t) {
    std::string o = "\"";
    for (size_t i = 0; i < t.size(); i++) {
        unsigned char c = (unsigned char)t[i];
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') continue; else if (c == '\t') o += "\\t";
        else if (c == '?' && i + 1 < t.size() && t[i + 1] == '?') o += "?\\";      // no trigraphs
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\%03o", c); o += b; }
        else o.push_back((char)c);
    }
    return o + "\"";
}
static std::string RawStr(const std::string& t) { return t.find(")IMF\"") == std::string::npos ? "R\"IMF(" + t + ")IMF\"" : Str(t); }
static bool Col4(const JVal* v, float c[4]) {
    if (!v) return false;
    if (v->t == JVal::Str) return Doc::ParseHexColor(v->s.c_str(), c);
    if (v->t == JVal::Arr && v->a.size() >= 3) { for (int i = 0; i < 3; i++) c[i] = (float)v->a[(size_t)i].n; c[3] = v->a.size() > 3 ? (float)v->a[3].n : 1.0f; return true; }
    return false;
}
static std::string U32(const float c[4]) { char b[64]; snprintf(b, sizeof(b), "IM_COL32(%d, %d, %d, %d)", (int)(c[0] * 255 + 0.5f), (int)(c[1] * 255 + 0.5f), (int)(c[2] * 255 + 0.5f), (int)(c[3] * 255 + 0.5f)); return b; }
static std::string V4(const float c[4]) { char b[96]; snprintf(b, sizeof(b), "ImVec4(%.3ff, %.3ff, %.3ff, %.3ff)", c[0], c[1], c[2], c[3]); return b; }
static std::string V2(double x, double y) { return "ImVec2(" + Fl(x) + ", " + Fl(y) + ")"; }
static std::string EaseLit(const JVal* v) {
    std::string name = "outCubic"; double p[4] = { 0.25, 0.1, 0.25, 1.0 }; bool params = false;
    if (v && v->t == JVal::Str) name = v->s;
    else if (v && v->t == JVal::Obj) { name = v->str("t", "outCubic"); const JVal* pp = v->get("p"); if (pp && pp->t == JVal::Arr) { for (size_t i = 0; i < 4 && i < pp->a.size(); i++) p[i] = pp->a[i].n; params = true; } }
    static const char* const known[] = { "linear", "inQuad", "outQuad", "inOutQuad", "inCubic", "outCubic", "inOutCubic", "inQuart", "outQuart", "inOutQuart", "inExpo", "outExpo", "inOutExpo", "inBack", "outBack", "inOutBack",
        "outElastic", "outBounce", "inSine", "outSine", "inOutSine", "inCirc", "outCirc", "inOutCirc", "bezier", "spring" };
    bool ok = false; for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) if (name == known[i]) ok = true;
    if (!ok) name = "outCubic";
    std::string e = "ImX::Ease_"; e.push_back((char)toupper((unsigned char)name[0])); e += name.substr(1);
    if (params && (name == "bezier" || name == "spring")) return "ImX::Ease(" + e + ", " + Fl(p[0]) + ", " + Fl(p[1]) + ", " + Fl(p[2]) + ", " + Fl(p[3]) + ")";
    return "ImX::Ease(" + e + ")";
}
// Mirrors SafeFmt() of the runtime.
static std::string SafeFmt(const char* fmt, bool isInt, const char* def) {
    if (!fmt || !*fmt) return def;
    int convs = 0;
    for (const char* p = fmt; *p; p++) {
        if (*p != '%') continue;
        p++; if (*p == '%') continue;
        while (*p && strchr("-+ #0", *p)) p++;
        while (isdigit((unsigned char)*p)) p++;
        if (*p == '.') { p++; while (isdigit((unsigned char)*p)) p++; }
        if (!*p) return def;
        if (isInt ? !strchr("diuxX", *p) : !strchr("feEgG", *p)) return def;
        convs++;
    }
    return convs == 1 ? fmt : def;
}

// ============================================================ generator state
enum VT { VT_Bool = 0, VT_Int, VT_Float, VT_String, VT_Color };
static const char* const kVtNames[] = { "bool", "int", "float", "string", "color" };
struct VarInfo { std::string cname; int type; JVal def; bool declared; int strSize; };
struct Gen {
    const Doc::Document& doc; const Options& opt; Output& out;
    std::map<std::string, VarInfo> vars;            // key: "<type>:<name>" as in the runtime
    std::vector<std::string> order;                 // declaration order
    std::set<std::string> cnames;
    std::set<std::string> fonts;                    // font ids that exist
    bool needFmt, needImage, globalFx, lua; int uid;
    Gen(const Doc::Document& d, const Options& o, Output& ou) : doc(d), opt(o), out(ou), needFmt(false), needImage(false), globalFx(false), lua(false), uid(0) {}

    const JVal* declared(const std::string& name) const { return doc.FindVar(name); }
    static int typeOf(const char* t) { for (int i = 0; i < 5; i++) if (!strcmp(t, kVtNames[i])) return i; return VT_Bool; }
    std::string unique(std::string base) {
        if (!Doc::ValidIdentifier(base)) base = Doc::MakeIdentifier(base);
        std::string n = base; for (int i = 2; cnames.count(n); i++) n = base + "_" + Int(i);
        cnames.insert(n); return n;
    }
    // The C++ lvalue of a variable, exactly as the runtime resolves it: a declared variable of the same type, else a private one.
    VarInfo& var(const std::string& name, int type, const std::string& nodeId) {
        const JVal* d = name.empty() ? 0 : declared(name);
        if (d && typeOf(d->str("type", "bool")) == type) return vars[std::string(kVtNames[type]) + ":" + name];
        std::string key = std::string(kVtNames[type]) + ":" + (name.empty() ? "@" + nodeId : name);
        std::map<std::string, VarInfo>::iterator it = vars.find(key);
        if (it != vars.end()) return it->second;
        VarInfo v; v.type = type; v.declared = false; v.strSize = 128;
        v.cname = unique(name.empty() ? "v_" + nodeId : (d ? name + "_" + kVtNames[type] : name));
        vars[key] = v; order.push_back(key);
        if (!name.empty() && !d) out.warnings.push_back("variable '" + name + "' is not declared; it was added to State as " + v.cname);
        return vars[key];
    }
    std::string ref(const JVal& n, int type, const char* key = "var") { const JVal* p = n.get("p"); return "state." + var(p ? p->str(key, "") : "", type, n.str("id", "")).cname; }
    std::string named(const std::string& name, int type) { return "state." + var(name, type, "x").cname; }
};
// "Hello {name}, fov {fov:%.1f}" -> a C++ expression of type const char*.
static std::string Subst(Gen& g, const char* text) {
    std::string fmt, args; bool any = false;
    for (const char* p = text; *p;) {
        if (*p == '{') {
            const char* e = strchr(p, '}');
            if (e) {
                std::string inner(p + 1, (size_t)(e - p - 1)), f; size_t c = inner.find(':');
                if (c != std::string::npos) { f = inner.substr(c + 1); inner = inner.substr(0, c); }
                const JVal* d = g.declared(inner);
                if (d) {
                    int t = Gen::typeOf(d->str("type", "bool")); std::string r = g.named(inner, t);
                    if (t == VT_Bool) { fmt += "%s"; args += ", " + r + " ? \"ON\" : \"OFF\""; }
                    else if (t == VT_Int) { fmt += SafeFmt(f.c_str(), true, "%d"); args += ", " + r; }
                    else if (t == VT_Float) { fmt += SafeFmt(f.c_str(), false, "%.2f"); args += ", (double)" + r; }
                    else if (t == VT_String) { fmt += "%s"; args += ", " + r; }
                    any = true; p = e + 1; continue;
                }
            }
        }
        if (*p == '%') fmt += "%%"; else fmt.push_back(*p);
        p++;
    }
    if (!any) return Str(text);
    g.needFmt = true;
    return "Fmt(" + Str(fmt) + args + ")";
}
// Visibility conditions: the same grammar as the runtime's evaluator, emitted as C++ on doubles.
struct CondGen {
    Gen& g; const char* p; bool simple;
    CondGen(Gen& gg, const char* s) : g(gg), p(s), simple(true) {}
    void ws() { while (*p == ' ' || *p == '\t' || *p == '\n') p++; }
    std::string primary() {
        ws();
        if (*p == '(') { p++; std::string v = orx(); ws(); if (*p == ')') p++; return "(" + v + ")"; }
        if (*p == '!') { p++; return "(" + primary() + " == 0.0 ? 1.0 : 0.0)"; }
        if (*p == '-') { p++; return "(-" + primary() + ")"; }
        if (isdigit((unsigned char)*p) || *p == '.') { char* e; double v = strtod(p, &e); p = e; if (*p == 'f') p++; char b[48]; snprintf(b, sizeof(b), "%.9g", v); std::string s = b; if (!strpbrk(b, ".e")) s += ".0"; return s; }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char* s = p; while (isalnum((unsigned char)*p) || *p == '_') p++;
            std::string name(s, (size_t)(p - s));
            if (name == "true") return "1.0"; if (name == "false") return "0.0";
            const JVal* d = g.declared(name); if (!d) return "0.0";
            int t = Gen::typeOf(d->str("type", "bool")); std::string r = g.named(name, t);
            return t == VT_Bool ? "(" + r + " ? 1.0 : 0.0)" : t == VT_Int || t == VT_Float ? "(double)" + r : t == VT_String ? "(" + r + "[0] ? 1.0 : 0.0)" : "1.0";
        }
        if (*p) p++;
        return "0.0";
    }
    std::string mul() { std::string v = primary(); for (;;) { ws(); if (*p == '*') { p++; v = v + " * " + primary(); } else if (*p == '/') { p++; v = "Div(" + v + ", " + primary() + ")"; g.needFmt = true; } else if (*p == '%') { p++; v = "Mod(" + v + ", " + primary() + ")"; g.needFmt = true; } else return v; } }
    std::string add() { std::string v = mul(); for (;;) { ws(); if (*p == '+') { p++; v = v + " + " + mul(); } else if (*p == '-') { p++; v = v + " - " + mul(); } else return v; } }
    std::string rel(const std::string& a, const char* op, const std::string& b) { return "(" + a + " " + op + " " + b + " ? 1.0 : 0.0)"; }
    std::string cmp() { std::string v = add(); for (;;) { ws();
        if (p[0] == '<' && p[1] == '=') { p += 2; v = rel(v, "<=", add()); } else if (p[0] == '>' && p[1] == '=') { p += 2; v = rel(v, ">=", add()); }
        else if (p[0] == '=' && p[1] == '=') { p += 2; v = rel(v, "==", add()); } else if (p[0] == '!' && p[1] == '=') { p += 2; v = rel(v, "!=", add()); }
        else if (*p == '<') { p++; v = rel(v, "<", add()); } else if (*p == '>') { p++; v = rel(v, ">", add()); } else return v; } }
    std::string andx() { std::string v = cmp(); for (;;) { ws(); if (p[0] == '&' && p[1] == '&') { p += 2; std::string r = cmp(); v = "((" + v + " != 0.0 && " + r + " != 0.0) ? 1.0 : 0.0)"; } else return v; } }
    std::string orx() { std::string v = andx(); for (;;) { ws(); if (p[0] == '|' && p[1] == '|') { p += 2; std::string r = andx(); v = "((" + v + " != 0.0 || " + r + " != 0.0) ? 1.0 : 0.0)"; } else return v; } }
};
static std::string Cond(Gen& g, const char* expr) {
    if (!expr) return "";
    std::string e = expr; size_t a = e.find_first_not_of(" \t\n"); if (a == std::string::npos) return ""; e = e.substr(a); while (!e.empty() && isspace((unsigned char)e[e.size() - 1])) e.erase(e.size() - 1);
    // the common cases read better as plain booleans
    bool neg = !e.empty() && e[0] == '!'; std::string id = neg ? e.substr(1) : e;
    if (Doc::ValidIdentifier(id)) { const JVal* d = g.declared(id); if (d && !strcmp(d->str("type", ""), "bool")) return (neg ? "!" : "") + g.named(id, VT_Bool); }
    CondGen c(g, e.c_str()); return c.orx() + " != 0.0";
}

static const JVal kEmpty = JVal::MakeObj();
static const JVal& P(const JVal& n) { const JVal* p = n.get("p"); return p && p->t == JVal::Obj ? *p : kEmpty; }
static double N(const JVal& n, const char* k, double def = 0) { return P(n).num(k, def); }
static bool B(const JVal& n, const char* k, bool def = false) { return P(n).boolean(k, def); }
static const char* S(const JVal& n, const char* k, const char* def = "") { return P(n).str(k, def); }
static std::string OptCol(const JVal& n, const char* k) { float c[4]; return Col4(P(n).get(k), c) ? U32(c) : "0"; }
static std::string ColOr(const JVal& n, const char* k, const char* defHex) { float c[4]; if (!Col4(P(n).get(k), c)) Doc::ParseHexColor(defHex, c); return U32(c); }
static std::string Label(const JVal& n, const char* key = "label") { return Str(std::string(S(n, key)) + "##" + n.str("id", "")); }
static bool Is(const JVal& n, const char* type) { return !strcmp(n.str("type", ""), type); }
static const std::vector<JVal>& Ch(const JVal& n) { static const std::vector<JVal> none; const JVal* c = n.get("ch"); return c && c->t == JVal::Arr ? c->a : none; }
static std::vector<std::string> Items(const JVal& n) { std::vector<std::string> o; const JVal* v = P(n).get("items"); if (v && v->t == JVal::Arr) for (size_t i = 0; i < v->a.size(); i++) if (v->a[i].t == JVal::Str) o.push_back(v->a[i].s); return o; }

static const char* ColorEnum(const std::string& name, int* minVersion) {
    static const struct { const char* name; int ver; } special[] = { { "TabSelectedOverline", 19100 }, { "TabDimmedSelectedOverline", 19100 }, { "TextLink", 19100 } };
    *minVersion = 0;
    static const char* const alias[][2] = { { "TabActive", "TabSelected" }, { "TabUnfocused", "TabDimmed" }, { "TabUnfocusedActive", "TabDimmedSelected" }, { "NavHighlight", "NavCursor" } };
    const char* n = name.c_str();
    for (size_t i = 0; i < 4; i++) if (name == alias[i][0]) n = alias[i][1];
    for (size_t i = 0; i < 3; i++) if (!strcmp(n, special[i].name)) *minVersion = special[i].ver;
    for (int i = 0; i < ImGuiCol_COUNT; i++) if (!strcmp(ImGui::GetStyleColorName(i), n)) return ImGui::GetStyleColorName(i);
    return 0;
}
// Per-node style overrides. Returns the statements that undo them.
static std::vector<std::string> PushStyle(Gen& g, Writer& w, const JVal& n) {
    std::vector<std::string> pops; int colors = 0, vars = 0;
    const JVal* sc = P(n).get("sc");
    if (sc && sc->t == JVal::Obj) for (size_t i = 0; i < sc->o.size(); i++) {
        int ver; const char* en = ColorEnum(sc->o[i].first, &ver); float c[4];
        if (!en || ver || !Col4(&sc->o[i].second, c)) continue;
        w.line("ImGui::PushStyleColor(ImGuiCol_%s, %s);", en, V4(c).c_str()); colors++;
    }
    const JVal* sv = P(n).get("sv");
    if (sv && sv->t == JVal::Obj) for (int i = 0; i < ImForge::StyleVarCount(); i++) {
        const JVal* v = sv->get(ImForge::StyleVarName(i)); if (!v) continue;
        if (ImForge::StyleVarComponents(i) == 1 && v->t == JVal::Num) { w.line("ImGui::PushStyleVar(ImGuiStyleVar_%s, %s);", ImForge::StyleVarName(i), Fl(v->n).c_str()); vars++; }
        else if (ImForge::StyleVarComponents(i) == 2 && v->t == JVal::Arr && v->a.size() >= 2) { w.line("ImGui::PushStyleVar(ImGuiStyleVar_%s, %s);", ImForge::StyleVarName(i), V2(v->a[0].n, v->a[1].n).c_str()); vars++; }
    }
    double alpha = N(n, "alpha", 1.0);
    if (alpha < 1.0) { w.line("ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * %s);", Fl(alpha < 0.02 ? 0.02 : alpha).c_str()); vars++; }
    std::string font = S(n, "font");
    if (!font.empty() && g.fonts.count(font)) { w.line("if (font_%s) IMF_PUSH_FONT(font_%s);", font.c_str(), font.c_str()); pops.push_back("if (font_" + font + ") ImGui::PopFont();"); }
    if (vars) pops.push_back(vars == 1 ? "ImGui::PopStyleVar();" : "ImGui::PopStyleVar(" + Int(vars) + ");");
    if (colors) pops.push_back(colors == 1 ? "ImGui::PopStyleColor();" : "ImGui::PopStyleColor(" + Int(colors) + ");");
    return pops;
}
static int FxKind(const JVal& n) {
    static const char* const frame[] = { "Checkbox", "SliderFloat", "SliderInt", "DragFloat", "DragInt", "InputText", "InputInt", "InputFloat", "Combo", "Radio" };
    if (Is(n, "Button")) return 1;
    for (size_t i = 0; i < sizeof(frame) / sizeof(frame[0]); i++) if (Is(n, frame[i])) return 2;
    if (Is(n, "Selectable") || Is(n, "Header") || Is(n, "Tree")) return 3;
    return 0;
}
static const char* const kFxKindNames[] = { "ImX::Kind_None", "ImX::Kind_Button", "ImX::Kind_Frame", "ImX::Kind_Header" };
static void EmitItemFxFields(Writer& w, const JVal& p, const char* v) {
    if (!p.boolean("fxSmooth", true)) w.line("%s.smooth = false;", v);
    if (p.num("fxHoverDur", 0.15) != 0.15) w.line("%s.hoverDur = %s;", v, Fl(p.num("fxHoverDur", 0.15)).c_str());
    if (p.get("fxEase")) w.line("%s.hoverEase = %s;", v, EaseLit(p.get("fxEase")).c_str());
    if (p.num("fxHoverScale", 1) != 1) w.line("%s.hoverScale = %s;", v, Fl(p.num("fxHoverScale", 1)).c_str());
    if (p.num("fxPressScale", 1) != 1) w.line("%s.pressScale = %s;", v, Fl(p.num("fxPressScale", 1)).c_str());
    if (p.boolean("fxGlow", false)) {
        float c[4]; if (!Col4(p.get("fxGlowCol"), c)) Doc::ParseHexColor("#508cffa0", c);
        w.line("%s.glow = true; %s.glowHoverOnly = %s; %s.glowCol = %s; %s.glowSize = %s;", v, v, p.boolean("fxGlowHover", false) ? "true" : "false", v, U32(c).c_str(), v, Fl(p.num("fxGlowSize", 14)).c_str());
    }
    if ((int)p.num("fxAppear", 0)) {
        w.line("%s.appear = %d; %s.appearDur = %s; %s.appearDelay = %s; %s.appearDist = %s;", v, (int)p.num("fxAppear", 0), v, Fl(p.num("fxAppearDur", 0.35)).c_str(), v, Fl(p.num("fxAppearDelay", 0)).c_str(), v, Fl(p.num("fxAppearDist", 18)).c_str());
        if (p.get("fxAppearEase")) w.line("%s.appearEase = %s;", v, EaseLit(p.get("fxAppearEase")).c_str());
    }
    if ((int)p.num("fxLoop", 0)) w.line("%s.loop = %d; %s.loopSpeed = %s; %s.loopAmount = %s;", v, (int)p.num("fxLoop", 0), v, Fl(p.num("fxLoopSpeed", 1)).c_str(), v, Fl(p.num("fxLoopAmt", 0.5)).c_str());
}
static void EmitUserCode(Gen& g, Writer& w, const JVal& n, const char* cppKey, const char* luaKey, const char* chunk) {
    std::string cpp = S(n, cppKey), lua = S(n, luaKey);
    if (!cpp.empty()) { w.block(cpp); return; }
    if (lua.empty()) return;
    if (g.lua) w.line("ImXLua::Run(L, %s, %s);", Str(std::string(n.str("id", "")) + chunk).c_str(), RawStr(lua).c_str());
    else w.line("// Lua code of this event is not exported (enable \"Lua scripts\" in the export options or write C++ for it).");
}
static void EmitNode(Gen& g, Writer& w, const JVal& n, int rowMode, double rowSpacing, bool rowDynamic);
static void EmitChildren(Gen& g, Writer& w, const JVal& n) { const std::vector<JVal>& ch = Ch(n); for (size_t i = 0; i < ch.size(); i++) EmitNode(g, w, ch[i], 0, 0, false); }
static void SliderStyle(Writer& w, const JVal& n) {
    w.line("ImX::SliderStyle st;");
    if (OptCol(n, "colA") != "0") w.line("st.colA = %s;", OptCol(n, "colA").c_str());
    if (OptCol(n, "colB") != "0") w.line("st.colB = %s;", OptCol(n, "colB").c_str());
    if (N(n, "trackH", 5) != 5) w.line("st.trackHeight = %s;", Fl(N(n, "trackH", 5)).c_str());
    if (N(n, "knobR", 8) != 8) w.line("st.knobRadius = %s;", Fl(N(n, "knobR", 8)).c_str());
    if (!B(n, "showValue", true)) w.line("st.showValue = false;");
}
static std::string ItemArray(Writer& w, const JVal& n) {
    std::vector<std::string> it = Items(n); std::string name = std::string("items_") + n.str("id", ""), list;
    for (size_t i = 0; i < it.size(); i++) { if (i) list += ", "; list += Str(it[i]); }
    w.line("static const char* const %s[] = { %s };", name.c_str(), it.empty() ? "\"\"" : list.c_str());
    return name;
}
// Emits the widget itself. res: "" or "name = " to capture the bool result.
static void EmitWidget(Gen& g, Writer& w, const JVal& n, const std::string& res) {
    const char* id = n.str("id", ""); double ww = N(n, "w"), hh = N(n, "h"); const char* r = res.c_str();
    std::string type = n.str("type", "");
    if (type == "Text") {
        std::string t = Subst(g, S(n, "text", "Text")); int kind = (int)N(n, "kind"), tfx = (int)N(n, "tfx"); bool colored = B(n, "colored");
        if (colored) w.line("ImGui::PushStyleColor(ImGuiCol_Text, %s);", ColOr(n, "color", "#ffffffff").c_str());
        if (tfx > 0) w.line("ImX::TextFx(%s, %d, %s, %s, %s);", t.c_str(), tfx, OptCol(n, "tfxA").c_str(), OptCol(n, "tfxB").c_str(), Fl(N(n, "tfxSpeed", 1)).c_str());
        else if (kind == 1) w.line("ImGui::TextWrapped(\"%%s\", %s);", t.c_str());
        else if (kind == 2) w.line("ImGui::TextDisabled(\"%%s\", %s);", t.c_str());
        else if (kind == 3) w.line("ImGui::BulletText(\"%%s\", %s);", t.c_str());
        else w.line("ImGui::TextUnformatted(%s);", t.c_str());
        if (colored) w.line("ImGui::PopStyleColor();");
    } else if (type == "Button") {
        int variant = (int)N(n, "variant");
        if (variant == 0) w.line("%sImGui::Button(%s, %s);", r, Label(n).c_str(), V2(ww, hh).c_str());
        else if (variant == 1) w.line("%sImGui::SmallButton(%s);", r, Label(n).c_str());
        else w.line("%sImX::Button(%s, %s, %d, %s, %s, %s, %s);", r, Label(n).c_str(), V2(ww, hh).c_str(), variant, OptCol(n, "colA").c_str(), OptCol(n, "colB").c_str(), Fl(N(n, "gradAngle")).c_str(), Fl(N(n, "rounding", -1)).c_str());
    } else if (type == "Checkbox") {
        if ((int)N(n, "variant") == 1) w.line("%sImX::Checkbox(%s, &%s, %s);", r, Label(n).c_str(), g.ref(n, VT_Bool).c_str(), OptCol(n, "accent").c_str());
        else w.line("%sImGui::Checkbox(%s, &%s);", r, Label(n).c_str(), g.ref(n, VT_Bool).c_str());
    } else if (type == "Toggle") {
        w.open("{"); w.line("ImX::ToggleStyle st;");
        if (N(n, "tw")) w.line("st.width = %s;", Fl(N(n, "tw")).c_str()); if (N(n, "th")) w.line("st.height = %s;", Fl(N(n, "th")).c_str());
        if (OptCol(n, "colOn") != "0") w.line("st.colOn = %s;", OptCol(n, "colOn").c_str()); if (OptCol(n, "colOff") != "0") w.line("st.colOff = %s;", OptCol(n, "colOff").c_str());
        if (OptCol(n, "colKnob") != "0") w.line("st.colKnob = %s;", OptCol(n, "colKnob").c_str()); if (B(n, "labelLeft")) w.line("st.labelLeft = true;");
        if (N(n, "dur", 0.18) != 0.18) w.line("st.dur = %s;", Fl(N(n, "dur", 0.18)).c_str()); if (P(n).get("ease")) w.line("st.ease = %s;", EaseLit(P(n).get("ease")).c_str());
        w.line("%sImX::Toggle(%s, &%s, st);", r, Label(n).c_str(), g.ref(n, VT_Bool).c_str()); w.close();
    } else if (type == "Radio") w.line("%sImGui::RadioButton(%s, &%s, %d);", r, Label(n).c_str(), g.ref(n, VT_Int).c_str(), (int)N(n, "value"));
    else if (type == "SliderFloat" || type == "SliderInt") {
        bool isInt = type == "SliderInt"; std::string fmt = Str(SafeFmt(S(n, "fmt"), isInt, isInt ? "%d" : "%.2f"));
        std::string mn = isInt ? Int(N(n, "min")) : Fl(N(n, "min")), mx = isInt ? Int(N(n, "max", 100)) : Fl(N(n, "max", 1));
        std::string v = g.ref(n, isInt ? VT_Int : VT_Float);
        if ((int)N(n, "variant") == 1) { w.open("{"); SliderStyle(w, n); w.line("%sImX::%s(%s, &%s, %s, %s, %s, st);", r, type.c_str(), Label(n).c_str(), v.c_str(), mn.c_str(), mx.c_str(), fmt.c_str()); w.close(); }
        else w.line("%sImGui::%s(%s, &%s, %s, %s, %s);", r, type.c_str(), Label(n).c_str(), v.c_str(), mn.c_str(), mx.c_str(), fmt.c_str());
    } else if (type == "DragFloat") w.line("%sImGui::DragFloat(%s, &%s, %s, %s, %s, %s);", r, Label(n).c_str(), g.ref(n, VT_Float).c_str(), Fl(N(n, "speed", 0.1)).c_str(), Fl(N(n, "min")).c_str(), Fl(N(n, "max")).c_str(), Str(SafeFmt(S(n, "fmt"), false, "%.2f")).c_str());
    else if (type == "DragInt") w.line("%sImGui::DragInt(%s, &%s, %s, %d, %d, %s);", r, Label(n).c_str(), g.ref(n, VT_Int).c_str(), Fl(N(n, "speed", 1)).c_str(), (int)N(n, "min"), (int)N(n, "max"), Str(SafeFmt(S(n, "fmt"), true, "%d")).c_str());
    else if (type == "InputText") {
        std::string v = g.ref(n, VT_String); const char* fl = B(n, "password") ? "ImGuiInputTextFlags_Password" : "0"; std::string hint = S(n, "hint");
        if (B(n, "multiline")) w.line("%sImGui::InputTextMultiline(%s, %s, sizeof(%s), %s, %s);", r, Label(n).c_str(), v.c_str(), v.c_str(), V2(ww, hh).c_str(), fl);
        else if (!hint.empty()) w.line("%sImGui::InputTextWithHint(%s, %s, %s, sizeof(%s), %s);", r, Label(n).c_str(), Str(hint).c_str(), v.c_str(), v.c_str(), fl);
        else w.line("%sImGui::InputText(%s, %s, sizeof(%s), %s);", r, Label(n).c_str(), v.c_str(), v.c_str(), fl);
    } else if (type == "InputInt") w.line("%sImGui::InputInt(%s, &%s, %d);", r, Label(n).c_str(), g.ref(n, VT_Int).c_str(), (int)N(n, "step", 1));
    else if (type == "InputFloat") w.line("%sImGui::InputFloat(%s, &%s, %s, 0.0f, %s);", r, Label(n).c_str(), g.ref(n, VT_Float).c_str(), Fl(N(n, "step")).c_str(), Str(SafeFmt(S(n, "fmt"), false, "%.3f")).c_str());
    else if (type == "Combo") {
        std::vector<std::string> it = Items(n); std::string z = "\"";
        for (size_t i = 0; i < it.size(); i++) { std::string q = Str(it[i]); z += q.substr(1, q.size() - 2) + "\\000"; }
        z += "\"";
        w.line("%sImGui::Combo(%s, &%s, %s);", r, Label(n).c_str(), g.ref(n, VT_Int).c_str(), z.c_str());
    } else if (type == "ListBox") {
        w.open("{"); std::string arr = ItemArray(w, n);
        w.line("%sImGui::ListBox(%s, &%s, %s, %d, %d);", r, Label(n).c_str(), g.ref(n, VT_Int).c_str(), arr.c_str(), (int)Items(n).size(), (int)N(n, "rows", 4)); w.close();
    } else if (type == "ColorEdit") {
        std::string fl; if (B(n, "noInputs")) fl += " | ImGuiColorEditFlags_NoInputs"; if (B(n, "noLabel")) fl += " | ImGuiColorEditFlags_NoLabel"; bool alpha = B(n, "alphaCh", true); if (alpha) fl += " | ImGuiColorEditFlags_AlphaBar";
        fl = fl.empty() ? "0" : fl.substr(3);
        w.line("%sImGui::Color%s%c(%s, %s, %s);", r, B(n, "picker") ? "Picker" : "Edit", alpha ? '4' : '3', Label(n).c_str(), g.ref(n, VT_Color).c_str(), fl.c_str());
    } else if (type == "Progress") {
        std::string var = S(n, "var"), frac = var.empty() ? Fl(N(n, "value", 0.6)) : g.ref(n, VT_Float), ovText = S(n, "overlay"), ov = Subst(g, ovText.c_str());
        if ((int)N(n, "variant") == 1) w.line("ImX::ProgressBar(%s, %s, %s, %s, %s, %s, %s, %s);", Str(id).c_str(), frac.c_str(), V2(ww == 0 ? -1.0 : ww, hh).c_str(), ov.c_str(), OptCol(n, "colA").c_str(), OptCol(n, "colB").c_str(), Fl(N(n, "rounding", -1)).c_str(), B(n, "stripes") ? "true" : "false");
        else w.line("ImGui::ProgressBar(%s, ImVec2(%s, %s), %s);", frac.c_str(), ww == 0 ? "-FLT_MIN" : Fl(ww).c_str(), Fl(hh).c_str(), ovText.empty() ? (B(n, "noText") ? "\"\"" : "NULL") : ov.c_str());
    } else if (type == "Separator") { std::string t = S(n, "text"); if (!t.empty()) w.line("ImX::SeparatorText(%s);", Str(t).c_str()); else w.line("ImGui::Separator();"); }
    else if (type == "Spacing") w.line("ImGui::Spacing();");
    else if (type == "Dummy") w.line("ImGui::Dummy(%s);", V2(ww < 1 ? 1 : ww, hh < 1 ? 1 : hh).c_str());
    else if (type == "NewLine") w.line("ImGui::NewLine();");
    else if (type == "Selectable") w.line("%sImGui::Selectable(%s, &%s, 0, %s);", r, Label(n).c_str(), g.ref(n, VT_Bool).c_str(), V2(ww, hh).c_str());
    else if (type == "Image") {
        g.needImage = true; std::string src = S(n, "src"); if (!src.empty() && std::find(g.out.imageFiles.begin(), g.out.imageFiles.end(), src) == g.out.imageFiles.end()) g.out.imageFiles.push_back(src);
        w.line("{ static Image img; DrawImage(img, %s, %s, %s, %s); }", Str(src.empty() ? "" : "assets/" + src).c_str(), V2(ww, hh).c_str(), ColOr(n, "tint", "#ffffffff").c_str(), Fl(N(n, "rounding")).c_str());
    } else if (type == "Segmented") {
        w.open("{"); std::string arr = ItemArray(w, n);
        w.line("%sImX::Segmented(%s, &%s, %s, %d, %s, %s);", r, Str(id).c_str(), g.ref(n, VT_Int).c_str(), arr.c_str(), (int)Items(n).size(), V2(ww, hh).c_str(), OptCol(n, "accent").c_str()); w.close();
    } else if (type == "Spinner") w.line("ImX::Spinner(%s, %s, %s, %s, %s);", Str(id).c_str(), Fl(N(n, "radius", 10)).c_str(), Fl(N(n, "thick", 3)).c_str(), OptCol(n, "color").c_str(), Fl(N(n, "speed", 1)).c_str());
    else if (type == "Badge") w.line("ImX::Badge(%s, %s, %s, %s);", Subst(g, S(n, "text", "NEW")).c_str(), OptCol(n, "bg").c_str(), OptCol(n, "fg").c_str(), Fl(N(n, "rounding", -1)).c_str());
    else if (type == "Plot") {
        int cnt = (int)N(n, "count", 48); if (cnt < 2) cnt = 2; if (cnt > 64) cnt = 64; int src = (int)N(n, "source");
        w.open("{"); w.line("// Demo data: replace it with your own values.");
        w.line("float values[%d]; const float tm = (float)ImGui::GetTime() * %s;", cnt, Fl(N(n, "speed", 1)).c_str());
        w.line("for (int i = 0; i < %d; i++) { const float x = (float)i * 0.3f + tm * 2.0f; values[i] = %s; }", cnt, src == 1 ? "0.5f + 0.5f * sinf(x) * cosf(x * 0.37f + 1.3f)" : src == 2 ? "fmodf(x * 0.25f, 1.0f)" : "0.5f + 0.5f * sinf(x)");
        w.line("ImGui::Plot%s(%s, values, %d, 0, NULL, 0.0f, 1.0f, %s);", (int)N(n, "kind") == 1 ? "Histogram" : "Lines", Label(n).c_str(), cnt, V2(ww, hh > 0 ? hh : 60).c_str()); w.close();
    } else if (type == "Draw") {
        w.open("{"); w.line("const ImVec2 o = ImGui::GetCursorScreenPos(); ImGui::Dummy(%s);", V2(ww > 0 ? ww : 120, hh > 0 ? hh : 60).c_str());
        w.line("ImDrawList* dl = ImGui::GetWindowDrawList(); const float al = ImGui::GetStyle().Alpha; (void)dl; (void)al;");
        const JVal* sh = P(n).get("shapes");
        if (sh && sh->t == JVal::Arr) for (size_t i = 0; i < sh->a.size(); i++) {
            const JVal& s = sh->a[i]; if (s.t != JVal::Obj) continue;
            std::string k = s.str("k", "rect"); float c1[4], c2[4]; if (!Col4(s.get("col"), c1)) Doc::ParseHexColor("#ffffffff", c1); if (!Col4(s.get("col2"), c2)) Doc::ParseHexColor("#4d80ffff", c2);
            std::string a = "ImVec2(o.x + " + Fl(s.num("x", 0)) + ", o.y + " + Fl(s.num("y", 0)) + ")", b = "ImVec2(o.x + " + Fl(s.num("x2", 40)) + ", o.y + " + Fl(s.num("y2", 40)) + ")";
            std::string c = "ImX::MulAlpha(" + U32(c1) + ", al)", cc = "ImX::MulAlpha(" + U32(c2) + ", al)", th = Fl(s.num("th", 1.5)), rd = Fl(s.num("round", 0)), rr = Fl(s.num("r", 12));
            if (k == "rect") w.line("dl->AddRect(%s, %s, %s, %s, 0, %s);", a.c_str(), b.c_str(), c.c_str(), rd.c_str(), th.c_str());
            else if (k == "rectf") w.line("dl->AddRectFilled(%s, %s, %s, %s);", a.c_str(), b.c_str(), c.c_str(), rd.c_str());
            else if (k == "grad") w.line("ImX::GradientRect(dl, %s, %s, %s, %s, %s, %s);", a.c_str(), b.c_str(), c.c_str(), cc.c_str(), Fl(s.num("angle", 0)).c_str(), rd.c_str());
            else if (k == "glow") w.line("ImX::Glow(dl, %s, %s, %s, %s, %s);", a.c_str(), b.c_str(), c.c_str(), Fl(s.num("size", 12)).c_str(), rd.c_str());
            else if (k == "circle") w.line("dl->AddCircle(%s, %s, %s, 0, %s);", a.c_str(), rr.c_str(), c.c_str(), th.c_str());
            else if (k == "circlef") w.line("dl->AddCircleFilled(%s, %s, %s);", a.c_str(), rr.c_str(), c.c_str());
            else if (k == "line") w.line("dl->AddLine(%s, %s, %s, %s);", a.c_str(), b.c_str(), c.c_str(), th.c_str());
            else if (k == "text") w.line("dl->AddText(%s, %s, %s);", a.c_str(), c.c_str(), Subst(g, s.str("text", "Text")).c_str());
        }
        w.close();
    } else if (type == "Code") {
        std::string cpp = S(n, "cpp"), lua = S(n, "lua");
        w.line("// code block: %s", Str(S(n, "label", "code")).c_str());
        if (!cpp.empty()) { w.open("{"); w.block(cpp); w.close(); }
        else if (!lua.empty() && g.lua) w.line("ImXLua::Run(L, %s, %s);", Str(id).c_str(), RawStr(lua).c_str());
        else if (!lua.empty()) w.line("// (its Lua code is not exported: enable \"Lua scripts\" in the export options or give it C++ code)");
    } else if (type == "Group") { w.line("ImGui::BeginGroup();"); EmitChildren(g, w, n); w.line("ImGui::EndGroup();"); }
    else if (type == "Row") {
        const std::vector<JVal>& ch = Ch(n); bool dyn = false; for (size_t i = 0; i < ch.size(); i++) if (*S(ch[i], "cond")) dyn = true;
        w.line("ImGui::BeginGroup();");
        if (dyn) { w.open("{"); w.line("bool first = true;"); }
        for (size_t i = 0; i < ch.size(); i++) EmitNode(g, w, ch[i], i == 0 ? 1 : 2, N(n, "spacing", -1), dyn);
        if (dyn) w.close();
        w.line("ImGui::EndGroup();");
    } else if (type == "Child") {
        std::string fl; if (B(n, "noScrollbar")) fl += " | ImGuiWindowFlags_NoScrollbar"; if (B(n, "hScroll")) fl += " | ImGuiWindowFlags_HorizontalScrollbar"; fl = fl.empty() ? "0" : fl.substr(3);
        w.line("ImGui::BeginChild(%s, %s, %s, %s);", Str(id).c_str(), V2(ww, hh).c_str(), B(n, "border", true) ? "true" : "false", fl.c_str());
        EmitChildren(g, w, n); w.line("ImGui::EndChild();");
    } else if (type == "TabBar") {
        std::string fl; if (B(n, "reorder")) fl += " | ImGuiTabBarFlags_Reorderable"; if (B(n, "scroll")) fl += " | ImGuiTabBarFlags_FittingPolicyScroll"; fl = fl.empty() ? "0" : fl.substr(3);
        w.open("if (ImGui::BeginTabBar(%s, %s)) {", Str(id).c_str(), fl.c_str());
        const std::vector<JVal>& ch = Ch(n);
        for (size_t i = 0; i < ch.size(); i++) { if (!Is(ch[i], "TabItem")) continue;
            std::string c = Cond(g, S(ch[i], "cond"));
            if (c.empty()) w.open("if (ImGui::BeginTabItem(%s)) {", Label(ch[i]).c_str()); else w.open("if ((%s) && ImGui::BeginTabItem(%s)) {", c.c_str(), Label(ch[i]).c_str());
            EmitChildren(g, w, ch[i]); w.line("ImGui::EndTabItem();"); w.close(); }
        w.line("ImGui::EndTabBar();"); w.close();
    } else if (type == "NavTabs") {
        std::string sel = g.ref(n, VT_Int); bool vert = B(n, "vertical", true); const std::vector<JVal>& ch = Ch(n); int count = 0;
        for (size_t i = 0; i < ch.size(); i++) if (Is(ch[i], "Page")) count++;
        w.line("ImGui::BeginGroup();"); w.open("{"); w.line("ImX::NavStyle st;");
        if ((int)N(n, "navKind")) w.line("st.kind = %d;", (int)N(n, "navKind")); if (OptCol(n, "accent") != "0") w.line("st.accent = %s;", OptCol(n, "accent").c_str());
        if (N(n, "rounding", -1) != -1) w.line("st.rounding = %s;", Fl(N(n, "rounding", -1)).c_str()); if (N(n, "dur", 0.22) != 0.22) w.line("st.dur = %s;", Fl(N(n, "dur", 0.22)).c_str());
        if (N(n, "itemH")) w.line("st.itemHeight = %s;", Fl(N(n, "itemH")).c_str()); if (P(n).get("ease")) w.line("st.ease = %s;", EaseLit(P(n).get("ease")).c_str());
        w.line("ImX::BeginNav(%s, %s, %s, st);", Str(std::string(id) + "_nav").c_str(), vert ? "true" : "false", Fl(vert ? N(n, "navSize", 140) : N(n, "navH", 0)).c_str()); w.close();
        int k = 0;
        for (size_t i = 0; i < ch.size(); i++) if (Is(ch[i], "Page")) { w.line("if (ImX::NavItem(%s, %s == %d)) { %s = %d; %s}", Label(ch[i]).c_str(), sel.c_str(), k, sel.c_str(), k, res.empty() ? "" : (res.substr(0, res.size() - 3) + " = true; ").c_str()); k++; }
        w.line("ImX::EndNav();"); if (vert) w.line("ImGui::SameLine();");
        w.line("if (%s < 0) %s = 0;", sel.c_str(), sel.c_str()); if (count > 0) w.line("if (%s > %d) %s = %d;", sel.c_str(), count - 1, sel.c_str(), count - 1);
        w.line("ImGui::BeginChild(%s, ImVec2(0.0f, 0.0f), %s);", Str(std::string(id) + "_page").c_str(), B(n, "pageBorder") ? "true" : "false");
        w.open("switch (%s) {", sel.c_str()); k = 0;
        for (size_t i = 0; i < ch.size(); i++) if (Is(ch[i], "Page")) { w.open("case %d: { // %s", k++, S(ch[i], "label")); EmitChildren(g, w, ch[i]); w.line("break;"); w.close(); }
        w.close();
        if ((int)N(n, "pageAnim")) w.line("ImX::PageTransition(\"pt\", %s, %d, %s, %s, %s);", sel.c_str(), (int)N(n, "pageAnim"), Fl(N(n, "pageAnimDur", 0.25)).c_str(), EaseLit(P(n).get("pageEase")).c_str(), Fl(N(n, "pageDist", 24)).c_str());
        w.line("ImGui::EndChild();"); w.line("ImGui::EndGroup();");
    } else if (type == "Header") {
        w.line("ImGui::SetNextItemOpen(%s, ImGuiCond_Once);", B(n, "open", true) ? "true" : "false");
        w.open("if (ImGui::CollapsingHeader(%s)) {", Label(n).c_str()); EmitChildren(g, w, n); w.close();
    } else if (type == "Tree") {
        w.line("ImGui::SetNextItemOpen(%s, ImGuiCond_Once);", B(n, "open", true) ? "true" : "false");
        w.open("if (ImGui::TreeNodeEx(%s, %s)) {", Label(n).c_str(), B(n, "framed") ? "ImGuiTreeNodeFlags_Framed" : "0"); EmitChildren(g, w, n); w.line("ImGui::TreePop();"); w.close();
    } else if (type == "Table") {
        int cols = (int)N(n, "columns", 2); if (cols < 1) cols = 1; if (cols > 32) cols = 32; std::string fl;
        if (B(n, "borders", true)) fl += " | ImGuiTableFlags_Borders"; if (B(n, "rowBg")) fl += " | ImGuiTableFlags_RowBg"; if (B(n, "resizable")) fl += " | ImGuiTableFlags_Resizable"; if (B(n, "stretch", true)) fl += " | ImGuiTableFlags_SizingStretchSame";
        fl = fl.empty() ? "0" : fl.substr(3);
        w.open("if (ImGui::BeginTable(%s, %d, %s, %s)) {", Str(id).c_str(), cols, fl.c_str(), V2(ww, 0).c_str());
        std::vector<std::string> hd = Items(n);
        if (!hd.empty()) { for (int i = 0; i < cols; i++) w.line("ImGui::TableSetupColumn(%s);", Str(i < (int)hd.size() ? hd[(size_t)i] : "").c_str()); w.line("ImGui::TableHeadersRow();"); }
        const std::vector<JVal>& ch = Ch(n);
        for (size_t i = 0; i < ch.size(); i++) { w.line("ImGui::TableNextColumn();"); EmitNode(g, w, ch[i], 1, 0, false); }
        w.line("ImGui::EndTable();"); w.close();
    } else if (type == "Popup") {
        std::string pid = Str(S(n, "popupId", "popup"));
        if (B(n, "modal")) w.open("if (ImGui::BeginPopupModal(%s, NULL, ImGuiWindowFlags_AlwaysAutoResize)) {", pid.c_str()); else w.open("if (ImGui::BeginPopup(%s)) {", pid.c_str());
        EmitChildren(g, w, n); w.line("ImGui::EndPopup();"); w.close();
    } else if (type == "MenuBar") { w.open("if (ImGui::BeginMenuBar()) {"); EmitChildren(g, w, n); w.line("ImGui::EndMenuBar();"); w.close(); }
    else if (type == "Menu") { w.open("if (ImGui::BeginMenu(%s)) {", Label(n).c_str()); EmitChildren(g, w, n); w.line("ImGui::EndMenu();"); w.close(); }
    else if (type == "MenuItem") { std::string var = S(n, "var"); w.line("%sImGui::MenuItem(%s, %s, %s);", r, Label(n).c_str(), Str(S(n, "shortcut")).c_str(), var.empty() ? "(bool*)NULL" : ("&" + g.ref(n, VT_Bool)).c_str()); }
    else w.line("// unknown widget type: %s", type.c_str());
}
static bool HasClickActions(const JVal& n) { return B(n, "actClosePopup") || *S(n, "actOpenPopup") || *S(n, "actToggle") || *S(n, "actSetVar") || *S(n, "actNotify") || *S(n, "onClickLua") || *S(n, "onClickCpp"); }
static void EmitNode(Gen& g, Writer& w, const JVal& n, int rowMode, double rowSpacing, bool rowDynamic) {
    std::string type = n.str("type", ""); const char* id = n.str("id", "");
    if (type == "Window" || type == "TabItem" || type == "Page" || !Doc::FindType(type.c_str())) return;
    const Doc::TypeDef* td = Doc::FindType(type.c_str());
    std::string cond = Cond(g, S(n, "cond"));
    if (!cond.empty()) w.open("if (%s) {", cond.c_str());
    if (N(n, "gapTop") > 0 && rowMode == 0) w.line("ImGui::Dummy(ImVec2(1.0f, %s));", Fl(N(n, "gapTop")).c_str());
    if (rowDynamic) w.line("if (!first) ImGui::SameLine(0.0f, %s); first = false;", Fl(rowSpacing).c_str());
    else if (rowMode == 2) w.line("ImGui::SameLine(0.0f, %s);", Fl(rowSpacing).c_str());
    else if (rowMode == 0 && B(n, "sameLine")) { if (N(n, "slOffset") == 0 && N(n, "slSpacing", -1) == -1) w.line("ImGui::SameLine();"); else w.line("ImGui::SameLine(%s, %s);", Fl(N(n, "slOffset")).c_str(), Fl(N(n, "slSpacing", -1)).c_str()); }
    double indent = N(n, "indent"); if (indent != 0) w.line("ImGui::Indent(%s);", Fl(indent).c_str());
    int align = (int)N(n, "align"); bool tracksWidth = false;
    if (B(n, "posAbs")) w.line("ImGui::SetCursorPos(%s);", V2(N(n, "x"), N(n, "y")).c_str());
    else if (align > 0) {
        tracksWidth = true;
        w.line("static float width_%s = 0.0f;   // measured last frame, used to align the item", id);
        w.line("if (width_%s > 0.0f) { const float off = (ImGui::GetContentRegionAvail().x - width_%s) * %s; if (off > 0.0f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off); }", id, id, align == 1 ? "0.5f" : "1.0f");
    }
    std::vector<std::string> pops = PushStyle(g, w, n);
    std::string dis = Cond(g, S(n, "disabledCond"));
    if (!dis.empty()) w.line("ImGui::BeginDisabled(%s);", dis.c_str());
    if (N(n, "w") != 0 && (td->flags & Doc::TF_ItemW)) w.line("ImGui::SetNextItemWidth(%s);", Fl(N(n, "w")).c_str());
    bool special = type == "Popup" || type == "MenuBar";
    int kind = FxKind(n); bool fx = false;
    if (!special && B(n, "fxOn")) { fx = true; w.line("{ ImX::ItemFx fx;"); w.ind++; EmitItemFxFields(w, P(n), "fx"); w.line("ImX::BeginItemFx(%s, %s, fx); }", Str(id).c_str(), kFxKindNames[kind]); w.ind--; }
    else if (!special && g.globalFx && kind != 0 && !B(n, "fxOff")) { fx = true; w.line("ImX::BeginItemFx(%s, %s, g_fx);", Str(id).c_str(), kFxKindNames[kind]); }
    bool click = (td->flags & Doc::TF_Click) && HasClickActions(n);
    bool change = (td->flags & Doc::TF_Change) && (*S(n, "onChangeLua") || *S(n, "onChangeCpp"));
    std::string tip = S(n, "tooltip");
    std::string resName = click ? std::string("clicked_") + id : (change ? std::string("changed_") + id : "");
    if (!resName.empty()) w.line("bool %s = false;", resName.c_str());
    EmitWidget(g, w, n, resName.empty() ? "" : resName + " = ");
    if (fx) w.line("ImX::EndItemFx();");
    if (!special) {
        if (tracksWidth) w.line("width_%s = ImGui::GetItemRectSize().x;", id);
        if (!tip.empty()) w.line("if (ImGui::IsItemHovered()) ImGui::SetTooltip(\"%%s\", %s);", Subst(g, tip.c_str()).c_str());
    }
    if (click) {
        w.open("if (%s) {", resName.c_str());
        if (B(n, "actClosePopup")) w.line("ImGui::CloseCurrentPopup();");
        if (*S(n, "actOpenPopup")) w.line("ImGui::OpenPopup(%s);", Str(S(n, "actOpenPopup")).c_str());
        if (*S(n, "actToggle")) { std::string v = g.named(S(n, "actToggle"), VT_Bool); w.line("%s = !%s;", v.c_str(), v.c_str()); }
        if (*S(n, "actSetVar")) w.line("%s = %d;", g.named(S(n, "actSetVar"), VT_Int).c_str(), (int)N(n, "actSetVal"));
        if (*S(n, "actNotify")) w.line("ImX::Notify(%s, %d, 3.0f);", Subst(g, S(n, "actNotify")).c_str(), (int)N(n, "actNotifyKind"));
        EmitUserCode(g, w, n, "onClickCpp", "onClickLua", ".click");
        w.close();
    }
    if (change) { w.open("if (%s) {", resName.c_str()); EmitUserCode(g, w, n, "onChangeCpp", "onChangeLua", ".change"); w.close(); }
    if (!dis.empty()) w.line("ImGui::EndDisabled();");
    for (size_t i = 0; i < pops.size(); i++) w.text(pops[i]);
    if (indent != 0) w.line("ImGui::Unindent(%s);", Fl(indent).c_str());
    if (!cond.empty()) w.close();
}
static bool WindowHasFx(const JVal& n) { return (int)N(n, "wfxOpen") || B(n, "wfxShadow") || B(n, "wfxGrad") || B(n, "wfxBorder") || B(n, "wfxParticles") || B(n, "wfxTopLine"); }
static void EmitWindow(Gen& g, Writer& w, const JVal& n) {
    const char* id = n.str("id", "");
    w.open("static void Window_%s() {", id);
    std::string cond = Cond(g, S(n, "cond"));
    if (!cond.empty()) w.line("if (!(%s)) return;", cond.c_str());
    std::string fl;
    static const struct { const char* key; const char* flag; } flags[] = { { "noTitleBar", "NoTitleBar" }, { "noResize", "NoResize" }, { "noMove", "NoMove" }, { "noCollapse", "NoCollapse" }, { "noScrollbar", "NoScrollbar" },
        { "autoResize", "AlwaysAutoResize" }, { "noBackground", "NoBackground" }, { "noBringToFront", "NoBringToFrontOnFocus" } };
    for (size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); i++) if (B(n, flags[i].key)) fl += std::string(" | ImGuiWindowFlags_") + flags[i].flag;
    const std::vector<JVal>& ch = Ch(n); bool menuBar = false; for (size_t i = 0; i < ch.size(); i++) if (Is(ch[i], "MenuBar")) menuBar = true;
    if (menuBar) fl += " | ImGuiWindowFlags_MenuBar";
    fl = fl.empty() ? "0" : fl.substr(3);
    std::string openVar = S(n, "openVar"), open = openVar.empty() ? "" : g.named(openVar, VT_Bool);
    bool fx = WindowHasFx(n);
    if (!fx && !open.empty()) w.line("if (!%s) return;", open.c_str());
    if (B(n, "center")) w.line("{ const ImVec2 ds = ImGui::GetIO().DisplaySize; ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f)); }");
    else w.line("ImGui::SetNextWindowPos(%s, ImGuiCond_FirstUseEver);", V2(N(n, "x", 60), N(n, "y", 60)).c_str());
    if (!B(n, "autoResize")) w.line("ImGui::SetNextWindowSize(%s, ImGuiCond_FirstUseEver);", V2(N(n, "w", 360) < 8 ? 8 : N(n, "w", 360), N(n, "h", 300) < 8 ? 8 : N(n, "h", 300)).c_str());
    if (N(n, "bgAlpha", -1) >= 0) w.line("ImGui::SetNextWindowBgAlpha(%s);", Fl(N(n, "bgAlpha", -1)).c_str());
    std::vector<std::string> pops = PushStyle(g, w, n);
    std::string name = Str(std::string(S(n, "title", "Window")) + "###" + id);
    bool closable = B(n, "closable");
    if (fx) {
        w.line("ImX::WindowFx fx;");
        if ((int)N(n, "wfxOpen")) { w.line("fx.openAnim = %d; fx.openDur = %s; fx.openDist = %s;", (int)N(n, "wfxOpen"), Fl(N(n, "wfxOpenDur", 0.25)).c_str(), Fl(N(n, "wfxOpenDist", 40)).c_str()); if (P(n).get("wfxOpenEase")) w.line("fx.openEase = %s;", EaseLit(P(n).get("wfxOpenEase")).c_str()); }
        if (B(n, "wfxShadow")) w.line("fx.shadow = true; fx.shadowCol = %s; fx.shadowSize = %s; fx.shadowOffset = %s;", ColOr(n, "wfxShadowCol", "#0000008c").c_str(), Fl(N(n, "wfxShadowSize", 24)).c_str(), V2(N(n, "wfxShadowX"), N(n, "wfxShadowY", 6)).c_str());
        if (B(n, "wfxGrad")) w.line("fx.grad = true; fx.gradA = %s; fx.gradB = %s; fx.gradAngle = %s; fx.gradSpeed = %s;", ColOr(n, "wfxGradA", "#1e1e3cff").c_str(), ColOr(n, "wfxGradB", "#0f0f19ff").c_str(), Fl(N(n, "wfxGradAngle", 90)).c_str(), Fl(N(n, "wfxGradSpeed")).c_str());
        if (B(n, "wfxBorder")) w.line("fx.border = true; fx.borderA = %s; fx.borderB = %s; fx.borderThickness = %s; fx.borderSpeed = %s;", ColOr(n, "wfxBorderA", "#5a82ffff").c_str(), ColOr(n, "wfxBorderB", "#c850ffff").c_str(), Fl(N(n, "wfxBorderThick", 1.5)).c_str(), Fl(N(n, "wfxBorderSpeed", 60)).c_str());
        if (B(n, "wfxParticles")) w.line("fx.particles = true; fx.pCount = %d; fx.pCol = %s; fx.pSpeed = %s; fx.pSize = %s; fx.pLinks = %s; fx.pLinkDist = %s;", (int)N(n, "wfxPCount", 40), ColOr(n, "wfxPCol", "#ffffff5a").c_str(), Fl(N(n, "wfxPSpeed", 18)).c_str(), Fl(N(n, "wfxPSize", 1.8)).c_str(), B(n, "wfxPLinks", true) ? "true" : "false", Fl(N(n, "wfxPLinkDist", 80)).c_str());
        if (B(n, "wfxTopLine")) w.line("fx.topLine = true; fx.topA = %s; fx.topB = %s; fx.topHeight = %s;", ColOr(n, "wfxTopA", "#5a82ffff").c_str(), ColOr(n, "wfxTopB", "#c850ffff").c_str(), Fl(N(n, "wfxTopH", 2)).c_str());
        w.open("if (ImX::BeginWindow(%s, %s, %s, fx, %s)) {", name.c_str(), open.empty() ? "NULL" : ("&" + open).c_str(), fl.c_str(), closable ? "true" : "false");
        EmitChildren(g, w, n); w.close(); w.line("ImX::EndWindow();");
    } else {
        w.open("if (ImGui::Begin(%s, %s, %s)) {", name.c_str(), (closable && !open.empty()) ? ("&" + open).c_str() : "NULL", fl.c_str());
        EmitChildren(g, w, n); w.close(); w.line("ImGui::End();");
    }
    for (size_t i = 0; i < pops.size(); i++) w.text(pops[i]);
    w.close(); w.raw("\n");
}
static bool AnyLua(const JVal& arr) {
    for (size_t i = 0; i < arr.a.size(); i++) {
        const JVal& n = arr.a[i]; const JVal* p = n.get("p");
        if (p && (*p->str("lua", "") || *p->str("onClickLua", "") || *p->str("onChangeLua", ""))) return true;
        const JVal* ch = n.get("ch"); if (ch && AnyLua(*ch)) return true;
    }
    return false;
}
bool UsesLua(const Doc::Document& doc) {
    const JVal* code = doc.root.get("code"); if (code && *code->str("lua", "")) return true;
    const JVal* nodes = doc.root.get("nodes"); return nodes && AnyLua(*nodes);
}
static void CollectStringSizes(Gen& g, const JVal& arr) {
    for (size_t i = 0; i < arr.a.size(); i++) {
        const JVal& n = arr.a[i];
        if (Is(n, "InputText")) { int cap = (int)N(n, "maxLen", 128); if (cap < 2) cap = 2; if (cap > 4096) cap = 4096; VarInfo& v = g.var(S(n, "var"), VT_String, n.str("id", "")); if (cap > v.strSize) v.strSize = cap; }
        const JVal* ch = n.get("ch"); if (ch) CollectStringSizes(g, *ch);
    }
}
static std::string FontRanges(const JVal& f) {
    std::string r = "0x0020, 0x00FF, ";
    if (f.boolean("cyr", true)) r += "0x0400, 0x052F, 0x2DE0, 0x2DFF, 0xA640, 0xA69F, ";
    if (f.boolean("ext", false)) r += "0x0100, 0x024F, 0x2010, 0x205E, 0x20A0, 0x20BF, 0x2190, 0x21FF, 0x2500, 0x25FF, ";
    return r + "0";
}
static std::string FontSymbol(const std::string& file) { std::string s = "font_data_"; for (size_t i = 0; i < file.size(); i++) s.push_back(isalnum((unsigned char)file[i]) ? (char)tolower(file[i]) : '_'); return s; }

void Generate(const Doc::Document& doc, const Options& opt, Output& out) {
    out = Output(); Gen g(doc, opt, out);
    out.usesLua = UsesLua(doc); g.lua = opt.lua && out.usesLua;
    std::string ns = Doc::ValidIdentifier(opt.ns) ? opt.ns : "Menu";
    const JVal* root = &doc.root; const JVal* nodes = root->get("nodes"); const JVal* th = root->get("theme"); const JVal* code = root->get("code"); const JVal* options = root->get("options");
    static const JVal emptyArr = JVal::MakeArr(); if (!nodes) nodes = &emptyArr;
    // declared variables keep their names and order
    const JVal* vars = root->get("vars");
    if (vars) for (size_t i = 0; i < vars->a.size(); i++) {
        const JVal& v = vars->a[i]; std::string name = v.str("name", ""); if (!Doc::ValidIdentifier(name)) continue;
        VarInfo info; info.cname = name; info.type = Gen::typeOf(v.str("type", "bool")); info.declared = true; info.strSize = 128; const JVal* val = v.get("val"); if (val) info.def = *val;
        if (info.type == VT_String && val && val->t == JVal::Str && (int)val->s.size() + 1 > info.strSize) info.strSize = (int)val->s.size() + 1;
        std::string key = std::string(kVtNames[info.type]) + ":" + name; g.vars[key] = info; g.order.push_back(key); g.cnames.insert(name);
    }
    const JVal* fonts = root->get("fonts");
    if (fonts) for (size_t i = 0; i < fonts->a.size(); i++) { std::string id = fonts->a[i].str("id", ""); bool ok = !id.empty(); for (size_t k = 0; k < id.size(); k++) if (!isalnum((unsigned char)id[k]) && id[k] != '_') ok = false; if (ok) { g.fonts.insert(id); std::string file = fonts->a[i].str("file", ""); if (!file.empty() && std::find(out.fontFiles.begin(), out.fontFiles.end(), file) == out.fontFiles.end()) out.fontFiles.push_back(file); } }
    const JVal* anim = th ? th->get("anim") : 0; g.globalFx = anim && anim->boolean("on", false);
    CollectStringSizes(g, *nodes);

    // ---- body first: it discovers the variables and helpers that are needed
    Writer body; std::vector<std::string> calls;
    for (size_t i = 0; i < nodes->a.size(); i++) {
        const JVal& n = nodes->a[i];
        if (Is(n, "Window")) { EmitWindow(g, body, n); calls.push_back(std::string("Window_") + n.str("id", "") + "();"); }
        else if (Is(n, "Code")) {
            Writer c; c.ind = 1; EmitWidget(g, c, n, "");
            body.open("static void Code_%s() {", n.str("id", "")); body.raw(c.s); body.close(); body.raw("\n");
            calls.push_back(std::string("Code_") + n.str("id", "") + "();");
        }
    }

    // ---- header
    Writer h;
    h.line("// %s.h - generated by ImForge (https://github.com/iHOWi2/imforge). Project: %s", "menu", Str(doc.name).c_str());
    h.line("// Call %s::Draw() every frame between ImGui::NewFrame() and ImGui::Render().", ns.c_str());
    h.line("#pragma once"); h.line("#include \"imgui.h\""); h.raw("\n");
    h.open("namespace %s {", ns.c_str()); h.ind = 0; h.raw("\n");
    h.line("// Everything the menu reads and writes. Use it from your own code: if (%s::state.some_flag) ...", ns.c_str());
    h.open("struct State {");
    for (size_t i = 0; i < g.order.size(); i++) {
        const VarInfo& v = g.vars[g.order[i]]; const JVal& d = v.def;
        switch (v.type) {
        case VT_Bool: h.line("bool  %s = %s;", v.cname.c_str(), (d.t == JVal::Bool ? d.b : d.n != 0) ? "true" : "false"); break;
        case VT_Int: h.line("int   %s = %d;", v.cname.c_str(), (int)d.n); break;
        case VT_Float: h.line("float %s = %s;", v.cname.c_str(), Fl(d.n).c_str()); break;
        case VT_String: h.line("char  %s[%d] = %s;", v.cname.c_str(), v.strSize, Str(d.t == JVal::Str ? d.s : "").c_str()); break;
        case VT_Color: { float c[4] = { 1, 1, 1, 1 }; Col4(&d, c); h.line("float %s[4] = { %.3ff, %.3ff, %.3ff, %.3ff };", v.cname.c_str(), c[0], c[1], c[2], c[3]); break; }
        }
    }
    if (g.order.empty()) h.line("int unused = 0;");
    h.close("};"); h.line("extern State state;"); h.raw("\n");
    h.line("// Colours and sizes of the project. Call once after ImGui::CreateContext().");
    h.line("void ApplyTheme();");
    if (opt.embedFonts) { h.line("// Adds the project's fonts (embedded in menu_fonts.h) to the atlas. Call before the first frame."); h.line("// scale: multiplies the font sizes, e.g. the display density."); h.line("void LoadFonts(float scale = 1.0f);"); }
    else { h.line("// Adds the project's fonts to the atlas. Call before the first frame."); h.line("// dir: folder with the .ttf files, with a trailing slash. scale: multiplies the font sizes."); h.line("void LoadFonts(const char* dir = \"assets/\", float scale = 1.0f);"); }
    if (g.needImage) { h.line("// Images: set this to a function that returns a texture for a path like \"assets/logo.png\" (0 when it is missing)."); h.line("extern ImTextureID (*LoadTexture)(const char* path, int* width, int* height);"); }
    h.line("void Draw();"); h.raw("\n"); h.line("} // namespace %s", ns.c_str());
    out.header = h.s;

    // ---- source
    Writer s;
    s.line("// menu.cpp - generated by ImForge. Project: %s", Str(doc.name).c_str());
    s.line("// Needs: Dear ImGui 1.89 or newer, imx.h%s. Edits here are lost when you export again:", g.lua ? ", imx_lua.h and Lua 5.4" : "");
    s.line("// keep the project file (project.imforge.json) and change the menu in the editor instead.");
    s.line("#include \"menu.h\""); s.line("#include \"imx.h\""); if (g.lua) s.line("#include \"imx_lua.h\""); if (opt.embedFonts && !out.fontFiles.empty()) s.line("#include \"menu_fonts.h\"");
    s.line("#include <stdio.h>"); s.line("#include <stdarg.h>"); s.line("#include <math.h>"); s.line("#include <float.h>");
    std::string inc = code ? code->str("cppIncludes", "") : ""; if (!inc.empty()) { s.line("// ---- your includes"); s.block(inc); }
    s.raw("\n");
    s.line("#if IMGUI_VERSION_NUM < 19090"); s.line("#define ImGuiCol_TabSelected ImGuiCol_TabActive"); s.line("#define ImGuiCol_TabDimmed ImGuiCol_TabUnfocused"); s.line("#define ImGuiCol_TabDimmedSelected ImGuiCol_TabUnfocusedActive"); s.line("#endif");
    s.line("#if IMGUI_VERSION_NUM < 19140"); s.line("#define ImGuiCol_NavCursor ImGuiCol_NavHighlight"); s.line("#endif");
    s.line("#if IMGUI_VERSION_NUM >= 19200"); s.line("#define IMF_PUSH_FONT(f) ImGui::PushFont(f, (f)->LegacySize)"); s.line("#else"); s.line("#define IMF_PUSH_FONT(f) ImGui::PushFont(f)"); s.line("#endif");
    s.raw("\n"); s.open("namespace %s {", ns.c_str()); s.ind = 0; s.raw("\n");
    s.line("State state;");
    if (fonts) for (size_t i = 0; i < fonts->a.size(); i++) if (g.fonts.count(fonts->a[i].str("id", ""))) s.line("static ImFont* font_%s = NULL;   // %s", fonts->a[i].str("id", ""), fonts->a[i].str("name", ""));
    if (g.needImage) s.line("ImTextureID (*LoadTexture)(const char* path, int* width, int* height) = NULL;");
    if (g.lua) s.line("static lua_State* L = NULL;");
    s.raw("\n");
    if (g.needFmt) {
        s.line("// printf into one of a few rotating buffers: good for one ImGui call.");
        s.open("static const char* Fmt(const char* fmt, ...) IM_FMTARGS(1);"); s.ind = 0;
        s.open("static const char* Fmt(const char* fmt, ...) {"); s.line("static char bufs[4][512]; static int next = 0;"); s.line("char* buf = bufs[next]; next = (next + 1) & 3;");
        s.line("va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(bufs[0]), fmt, ap); va_end(ap);"); s.line("return buf;"); s.close();
        s.line("static inline double Div(double a, double b) { return b != 0.0 ? a / b : 0.0; }"); s.line("static inline double Mod(double a, double b) { return b != 0.0 ? fmod(a, b) : 0.0; }");
        s.line("static inline void UnusedHelpers() { (void)Fmt; (void)Div; (void)Mod; }"); s.raw("\n");
    }
    if (g.needImage) {
        s.line("struct Image { ImTextureID tex; int w, h; bool tried; };");
        s.open("static void DrawImage(Image& img, const char* path, ImVec2 size, ImU32 tint, float rounding) {");
        s.line("if (!img.tried && LoadTexture && path[0]) { img.tex = LoadTexture(path, &img.w, &img.h); img.tried = true; }");
        s.line("if (size.x <= 0.0f) size.x = img.w > 0 ? (float)img.w : 64.0f;"); s.line("if (size.y <= 0.0f) size.y = img.h > 0 ? (float)img.h : 64.0f;");
        s.line("const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);"); s.line("ImGui::Dummy(size);"); s.line("ImDrawList* dl = ImGui::GetWindowDrawList();");
        s.line("if (img.tex) dl->AddImageRounded(img.tex, a, b, ImVec2(0, 0), ImVec2(1, 1), ImX::MulAlpha(tint, ImGui::GetStyle().Alpha), rounding);");
        s.line("else {   // placeholder until LoadTexture provides the image");
        s.line("    dl->AddRectFilled(a, b, IM_COL32(120, 120, 140, 60), rounding); dl->AddRect(a, b, IM_COL32(160, 160, 180, 140), rounding);");
        s.line("    dl->AddLine(a, b, IM_COL32(160, 160, 180, 90)); dl->AddLine(ImVec2(b.x, a.y), ImVec2(a.x, b.y), IM_COL32(160, 160, 180, 90));");
        s.line("}"); s.close(); s.raw("\n");
    }
    if (g.globalFx) {
        s.line("// Hover / press animation shared by all widgets (Theme > Animation in the editor).");
        s.open("static ImX::ItemFx MakeGlobalFx() {"); s.line("ImX::ItemFx fx;");
        JVal p = JVal::MakeObj(); p.setBool("fxSmooth", anim->boolean("smooth", true)); p.setNum("fxHoverDur", anim->num("hoverDur", 0.15)); if (anim->get("ease")) p.set("fxEase", *anim->get("ease"));
        p.setNum("fxHoverScale", anim->num("hoverScale", 1)); p.setNum("fxPressScale", anim->num("pressScale", 1));
        EmitItemFxFields(s, p, "fx"); s.line("return fx;"); s.close(); s.line("static const ImX::ItemFx g_fx = MakeGlobalFx();"); s.raw("\n");
    }
    std::string globals = code ? code->str("cppGlobals", "") : ""; if (!globals.empty()) { s.line("// ---- your declarations"); s.block(globals); s.raw("\n"); }
    // theme
    s.open("void ApplyTheme() {"); s.line("ImGuiStyle& style = ImGui::GetStyle();"); s.line("style = ImGuiStyle();");
    std::string base = th ? th->str("base", "dark") : "dark";
    s.line("ImGui::StyleColors%s(&style);", base == "light" ? "Light" : base == "classic" ? "Classic" : "Dark");
    const JVal* sv = th ? th->get("style") : 0;
    if (sv && sv->t == JVal::Obj) for (int i = 0; i < ImForge::StyleFieldCount(); i++) {
        const JVal* v = sv->get(ImForge::StyleFieldName(i)); if (!v) continue; std::string name = ImForge::StyleFieldName(i), val; double x = 0, y = 0;
        if (ImForge::StyleFieldComponents(i) == 1) { if (v->t != JVal::Num) continue; x = v->n;
            if (name == "Alpha" && x < 0.05) x = 0.05; if ((name == "CurveTessellationTol" || name == "CircleTessellationMaxError") && x < 0.1) x = 0.1; val = Fl(x); }
        else { if (v->t != JVal::Arr || v->a.size() < 2) continue; x = v->a[0].n; y = v->a[1].n; if (name == "WindowMinSize") { if (x < 1) x = 1; if (y < 1) y = 1; } val = V2(x, y); }
        int ver = ImForge::StyleFieldMinVersion(i);
        if (ver) s.raw("#if IMGUI_VERSION_NUM >= " + Int(ver) + "\n");
        s.line("style.%s = %s;", name.c_str(), val.c_str());
        if (ver) s.raw("#endif\n");
    }
    const JVal* cols = th ? th->get("colors") : 0;
    if (cols && cols->t == JVal::Obj && !cols->o.empty()) {
        s.line("ImVec4* c = style.Colors;");
        for (size_t i = 0; i < cols->o.size(); i++) {
            int ver; const char* en = ColorEnum(cols->o[i].first, &ver); float c[4]; if (!en || !Col4(&cols->o[i].second, c)) continue;
            if (ver) s.raw("#if IMGUI_VERSION_NUM >= " + Int(ver) + "\n");
            s.line("c[ImGuiCol_%s] = %s;", en, V4(c).c_str());
            if (ver) s.raw("#endif\n");
        }
    }
    s.close(); s.raw("\n");
    // fonts
    std::string defFont = root->str("defFont", "");
    if (opt.embedFonts) s.open("void LoadFonts(float scale) {"); else s.open("void LoadFonts(const char* dir, float scale) {");
    s.line("ImGuiIO& io = ImGui::GetIO();"); bool anyFont = false;
    if (fonts) for (size_t i = 0; i < fonts->a.size(); i++) {
        const JVal& f = fonts->a[i]; std::string id = f.str("id", ""), file = f.str("file", ""); if (!g.fonts.count(id)) continue;
        double size = f.num("size", 16); if (size < 6) size = 6; if (size > 96) size = 96; anyFont = true;
        s.open("{"); s.line("static const ImWchar ranges[] = { %s };", FontRanges(f).c_str());
        if (file.empty()) s.line("ImFontConfig cfg; cfg.SizePixels = %s * scale;", Fl(size < 13 ? 13 : size).c_str()), s.line("font_%s = io.Fonts->AddFontDefault(&cfg); (void)ranges;", id.c_str());
        else if (opt.embedFonts) { s.line("ImFontConfig cfg; cfg.FontDataOwnedByAtlas = false;");
            s.line("font_%s = io.Fonts->AddFontFromMemoryTTF((void*)%s, (int)sizeof(%s), %s * scale, &cfg, ranges);", id.c_str(), FontSymbol(file).c_str(), FontSymbol(file).c_str(), Fl(size).c_str()); }
        else { s.line("char path[512]; snprintf(path, sizeof(path), \"%%s%%s\", dir ? dir : \"\", %s);", Str(file).c_str()); s.line("font_%s = io.Fonts->AddFontFromFileTTF(path, %s * scale, NULL, ranges);", id.c_str(), Fl(size).c_str()); }
        s.line("if (!font_%s) font_%s = io.Fonts->AddFontDefault();", id.c_str(), id.c_str());
        if (id == defFont) s.line("io.FontDefault = font_%s;", id.c_str());
        s.close();
    }
    if (!anyFont) s.line("io.Fonts->AddFontDefault(); (void)scale;%s", opt.embedFonts ? "" : " (void)dir;");
    s.close(); s.raw("\n");
    if (g.lua) {
        s.open("static void InitLua() {"); s.line("L = ImXLua::Create();");
        for (size_t i = 0; i < g.order.size(); i++) { const VarInfo& v = g.vars[g.order[i]]; if (!v.declared) continue; const char* n = v.cname.c_str();
            switch (v.type) { case VT_Bool: s.line("ImXLua::BindBool(\"%s\", &state.%s);", n, n); break; case VT_Int: s.line("ImXLua::BindInt(\"%s\", &state.%s);", n, n); break; case VT_Float: s.line("ImXLua::BindFloat(\"%s\", &state.%s);", n, n); break;
                case VT_String: s.line("ImXLua::BindString(\"%s\", state.%s, (int)sizeof(state.%s));", n, n, n); break; case VT_Color: s.line("ImXLua::BindColor(\"%s\", state.%s);", n, n); break; } }
        std::string lg = code ? code->str("lua", "") : "";
        if (!lg.empty()) s.line("if (ImXLua::Run(L, \"global\", %s)) ImXLua::CallGlobal(L, \"init\");", RawStr(lg).c_str());
        s.close(); s.raw("\n");
    }
    s.raw(body.s);
    s.open("void Draw() {");
    if (!options || options->boolean("touchScroll", true)) s.line("ImX::TouchScroll();   // drag anywhere to scroll, like on a touch screen");
    if (g.lua) { s.line("if (!L) InitLua();"); s.line("ImXLua::CallGlobal(L, \"frame\");"); }
    std::string frame = code ? code->str("cppFrame", "") : ""; if (!frame.empty()) { s.line("// ---- your per-frame code"); s.block(frame); }
    for (size_t i = 0; i < calls.size(); i++) s.text(calls[i]);
    s.line("ImX::RenderNotifications();"); s.close(); s.raw("\n"); s.line("} // namespace %s", ns.c_str());
    out.source = s.s;
    if (out.usesLua && !opt.lua) out.warnings.push_back("the project has Lua code that is not exported (turn on \"Lua scripts\" or give those places C++ code)");
}

// ============================================================ archive
static void AddDir(std::vector<ZipIO::Entry>& files, const std::string& dir, const std::string& prefix, bool recursive, int* count) {
    std::vector<ZipIO::DirItem> items = ZipIO::ListDir(dir);
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].dir) { if (recursive) AddDir(files, dir + "/" + items[i].name, prefix + items[i].name + "/", true, count); continue; }
        ZipIO::Entry e; e.path = prefix + items[i].name; if (ZipIO::ReadFile(dir + "/" + items[i].name, e.data)) { files.push_back(e); if (count) (*count)++; }
    }
}
static bool FindAsset(const std::vector<std::string>& dirs, const std::string& name, std::string& data) {
    std::string safe = ZipIO::SafeName(name); if (safe.empty()) return false;
    for (size_t i = 0; i < dirs.size(); i++) if (ZipIO::ReadFile(dirs[i] + "/" + safe, data)) return true;
    return false;
}
static std::string Replace(std::string s, const std::string& from, const std::string& to) { for (size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size()) s.replace(p, from.size(), to); return s; }
bool BuildArchive(const Doc::Document& doc, const Options& optIn, const std::string& bundleDir, const std::vector<std::string>& assetDirs, std::vector<ZipIO::Entry>& files, Output& out, std::string* error) {
    Options opt = optIn; if (!Doc::ValidIdentifier(opt.ns)) opt.ns = "Menu";
    Generate(doc, opt, out);
    bool lua = opt.lua && out.usesLua;
    files.clear();
    std::string root = ZipIO::SafeName(doc.name); if (root.empty()) root = "imforge-menu"; root += "/";
    ZipIO::Entry e;
    e.path = root + "project.imforge.json"; e.data = doc.Serialize(2); files.push_back(e);
    e.path = root + "src/menu.h"; e.data = out.header; files.push_back(e);
    e.path = root + "src/menu.cpp"; e.data = out.source; files.push_back(e);
    std::string rt = bundleDir + "/bundle/runtime/";
    const char* always[] = { "imx.h" };
    for (size_t i = 0; i < 1; i++) { e.path = root + "src/" + always[i]; if (!ZipIO::ReadFile(rt + always[i], e.data)) { if (error) *error = std::string("missing bundled file: ") + always[i]; return false; } files.push_back(e); }
    if (lua || opt.jsonRuntime) { e.path = root + "src/imx_lua.h"; if (ZipIO::ReadFile(rt + "imx_lua.h", e.data)) files.push_back(e); }
    // assets
    std::string fontsHeader = "// menu_fonts.h - the project's fonts as C arrays. Generated by ImForge.\n#pragma once\n\n";
    bool anyEmbedded = false;
    for (size_t i = 0; i < out.fontFiles.size(); i++) {
        std::string data;
        if (!FindAsset(assetDirs, out.fontFiles[i], data)) { out.warnings.push_back("font file not found: " + out.fontFiles[i]); if (opt.embedFonts) { fontsHeader += "static const unsigned char " + FontSymbol(out.fontFiles[i]) + "[1] = { 0 };   // file was missing at export time\n"; anyEmbedded = true; } continue; }
        e.path = root + "assets/" + ZipIO::SafeName(out.fontFiles[i]); e.data = data; files.push_back(e);
        if (opt.embedFonts) {
            anyEmbedded = true;
            std::string arr; arr.reserve(data.size() * 4 + 256);
            char b[8];
            for (size_t k = 0; k < data.size(); k++) { snprintf(b, sizeof(b), "%u,", (unsigned)(unsigned char)data[k]); arr += b; if ((k & 31) == 31) arr.push_back('\n'); }
            fontsHeader += "// " + out.fontFiles[i] + "\nstatic const unsigned char " + FontSymbol(out.fontFiles[i]) + "[] = {\n" + arr + "\n};\n\n";
        }
    }
    if (opt.embedFonts && anyEmbedded) { e.path = root + "src/menu_fonts.h"; e.data = fontsHeader; files.push_back(e); }
    for (size_t i = 0; i < out.imageFiles.size(); i++) {
        std::string data; if (!FindAsset(assetDirs, out.imageFiles[i], data)) { out.warnings.push_back("image file not found: " + out.imageFiles[i]); continue; }
        e.path = root + "assets/" + ZipIO::SafeName(out.imageFiles[i]); e.data = data; files.push_back(e);
    }
    if (opt.jsonRuntime) {
        const char* rf[] = { "imforge_runtime.h", "imforge_runtime.cpp", "imforge_json.h", "imx.h" };
        for (size_t i = 0; i < 4; i++) { e.path = root + "runtime/" + rf[i]; if (ZipIO::ReadFile(rt + rf[i], e.data)) files.push_back(e); }
        e.path = root + "runtime/imx_lua.h"; if (ZipIO::ReadFile(rt + "imx_lua.h", e.data)) files.push_back(e);
        e.path = root + "runtime/project_json.h";
        e.data = "// The project as a string, for ImForge::Load(). Generated by ImForge.\n#pragma once\nstatic const char* const kImForgeProject =\n";
        std::string json = doc.Serialize();
        for (size_t p = 0; p < json.size();) { size_t n = 1800; if (p + n > json.size()) n = json.size() - p; while (p + n < json.size() && ((unsigned char)json[p + n] & 0xC0) == 0x80) n++; e.data += "    " + Str(json.substr(p, n)) + "\n"; p += n; }
        e.data += ";\n"; files.push_back(e);
    }
    if (opt.imguiSources) { int c = 0; AddDir(files, bundleDir + "/bundle/imgui", root + "third_party/imgui/", true, &c); if (!c) out.warnings.push_back("Dear ImGui sources are not bundled with this build"); }
    if (opt.luaSources || (lua && opt.example)) { int c = 0; AddDir(files, bundleDir + "/bundle/lua", root + "third_party/lua/", false, &c); if (!c) out.warnings.push_back("Lua sources are not bundled with this build"); }
    std::string tpl = bundleDir + "/bundle/templates/";
    if (opt.example) {
        std::string main, cmake;
        if (ZipIO::ReadFile(tpl + "example_main.cpp", main) && ZipIO::ReadFile(tpl + "example_CMakeLists.txt", cmake)) {
            main = Replace(main, "@NS@", opt.ns); main = Replace(main, "@LOAD_FONTS@", opt.embedFonts ? opt.ns + "::LoadFonts(1.0f);" : opt.ns + "::LoadFonts(\"assets/\", 1.0f);");
            cmake = Replace(cmake, "@LUA@", lua ? "ON" : "OFF");
            e.path = root + "example/main.cpp"; e.data = main; files.push_back(e);
            e.path = root + "CMakeLists.txt"; e.data = cmake; files.push_back(e);
        }
    }
    std::string readme;
    if (ZipIO::ReadFile(tpl + "README.md", readme)) {
        readme = Replace(readme, "@NS@", opt.ns); readme = Replace(readme, "@NAME@", doc.name);
        readme = Replace(readme, "@LOAD_FONTS@", opt.embedFonts ? opt.ns + "::LoadFonts(1.0f);" : opt.ns + "::LoadFonts(\"assets/\", 1.0f);");
        std::string notes;
        if (lua) notes += "- Lua scripts are exported: add `src/imx_lua.h` and Lua 5.4 (`third_party/lua`) to your build.\n";
        for (size_t i = 0; i < out.warnings.size(); i++) notes += "- Note: " + out.warnings[i] + "\n";
        readme = Replace(readme, "@NOTES@", notes);
        out.readme = readme; e.path = root + "README.md"; e.data = readme; files.push_back(e);
    }
    return true;
}

} // namespace Codegen
