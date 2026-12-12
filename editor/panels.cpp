// panels.cpp - the editor's panels (tree, palette, inspector, theme, variables, code, project) and modal sheets.
#include "editor_internal.h"
#include <algorithm>
#include <math.h>
#include <time.h>

#ifndef IMFORGE_VERSION
#define IMFORGE_VERSION "dev"
#endif

namespace Ed {
using namespace Doc;

static void Commit() { S.doc.Touch(); }
static void GridNext(int index, int cols, float gap) { if (index % cols) ImGui::SameLine(0, gap); }
static int GridCols(float w) { return w > D(700) ? 4 : (w > D(480) ? 3 : 2); }

// ============================================================ tree
static void TreeRows(JVal& arr, int depth) {
    for (size_t i = 0; i < arr.a.size(); i++) {
        JVal& n = arr.a[i]; std::string id = NodeId(n); JVal& ch = NodeChildren(n);
        const TypeDef* td = FindType(NodeType(n)); bool container = td && (td->flags & TF_Container) && !ch.a.empty();
        bool collapsed = S.collapsed.count(id) > 0, selected = id == S.sel;
        ImGui::PushID(id.c_str());
        float rowH = D(36), w = ImGui::GetContentRegionAvail().x, indent = D(6) + (float)depth * D(15);
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton("##row", ImVec2(ImMax(w, D(60)), rowH));
        bool hov = ImGui::IsItemHovered();
        if (selected && S.revealSel) { ImGui::SetScrollHereY(0.4f); S.revealSel = false; }
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (selected) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), ImX::MulAlpha(UI::pal.accent, 0.26f), D(8));
        else if (hov) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), IM_COL32(255, 255, 255, 12), D(8));
        float x = p.x + indent, cy = p.y + (rowH - ImGui::GetFontSize()) * 0.5f;
        if (container) dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(x + D(4), p.y + (rowH - UI::fontSmall->FontSize) * 0.5f), UI::pal.muted, collapsed ? ICON_CHEV_RIGHT : ICON_CHEV_DOWN);
        x += D(22);
        dl->AddText(ImVec2(x, cy), selected ? UI::pal.accentHi : UI::pal.muted, td ? td->icon : ICON_QUESTION);
        x += D(26);
        std::string name = DisplayName(n, UI::ru);
        dl->PushClipRect(ImVec2(x, p.y), ImVec2(p.x + w - D(6), p.y + rowH), true);
        dl->AddText(ImVec2(x, cy), UI::pal.text, name.c_str());
        dl->PopClipRect();
        if (clicked) {
            if (container && ImGui::GetIO().MousePos.x < p.x + indent + D(24)) { if (collapsed) S.collapsed.erase(id); else S.collapsed.insert(id); }
            else if (selected) { S.tab = Tab_Props; }
            else Select(id, false);
        }
        ImGui::PopID();
        if (container && !S.collapsed.count(id)) TreeRows(ch, depth + 1);
    }
}
void PanelTree() {
    bool has = S.doc.Find(S.sel) != 0;
    float w = ImGui::GetContentRegionAvail().x, b = ImMin(D(40), (w - D(2) * 8) / 9.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(2), D(4)));
    if (UI::IconButton("##add", ICON_PLUS, b)) S.tab = Tab_Add;
    ImGui::SameLine(); if (UI::IconButton("##up", ICON_UP, b, false, has)) ActMove(-1);
    ImGui::SameLine(); if (UI::IconButton("##down", ICON_DOWN, b, false, has)) ActMove(1);
    ImGui::SameLine(); if (UI::IconButton("##out", ICON_OUTDENT, b, false, has)) ActIndent(false);
    ImGui::SameLine(); if (UI::IconButton("##in", ICON_INDENT, b, false, has)) ActIndent(true);
    ImGui::SameLine(); if (UI::IconButton("##dup", ICON_CLONE, b, false, has)) ActDuplicate();
    ImGui::SameLine(); if (UI::IconButton("##copy", ICON_COPY, b, false, has)) ActCopy(false);
    ImGui::SameLine(); if (UI::IconButton("##paste", ICON_PASTE, b)) ActPaste();
    ImGui::SameLine(); if (UI::IconButton("##del", ICON_TRASH, b, false, has)) ActDelete();
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, D(2)));
    ImGui::BeginChild("##rows", ImVec2(0, ImMax(D(60), ImGui::GetContentRegionAvail().y - D(24))), false);
    if (S.doc.Nodes().a.empty()) UI::Hint(TR("Nothing here yet. Add a window on the + tab.", "Пока пусто. Добавьте окно на вкладке +."));
    TreeRows(S.doc.Nodes(), 0);
    ImGui::Dummy(ImVec2(1, D(12)));
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

// ============================================================ palette
void PanelAdd() {
    float w = ImGui::GetContentRegionAvail().x, gap = D(8); int cols = GridCols(w);
    ImVec2 tile((w - gap * (float)(cols - 1)) / (float)cols, D(46));
    std::vector<const TypeDef*> ctx;
    for (int i = 0; i < TypeCount(); i++) if (Type(i).cat == Cat_Hidden && strcmp(Type(i).type, "NewLine") && CanAdd(Type(i).type)) ctx.push_back(&Type(i));
    if (!ctx.empty()) {
        UI::Heading(TR("FOR THE SELECTION", "ДЛЯ ВЫБРАННОГО"));
        for (size_t i = 0; i < ctx.size(); i++) { GridNext((int)i, cols, gap); if (UI::Tile(ctx[i]->type, ctx[i]->icon, UI::ru ? ctx[i]->ru : ctx[i]->en, tile)) ActAdd(ctx[i]->type); }
    }
    for (int cat = 0; cat < Cat_Hidden; cat++) {
        UI::Heading(CategoryName(cat, UI::ru)); int k = 0;
        for (int i = 0; i < TypeCount(); i++) { const TypeDef& t = Type(i); if (t.cat != cat) continue;
            GridNext(k++, cols, gap); bool ok = CanAdd(t.type);
            if (UI::Tile(t.type, t.icon, UI::ru ? t.ru : t.en, tile, ok)) ActAdd(t.type); }
    }
    UI::Heading(TR("READY-MADE BLOCKS", "ГОТОВЫЕ БЛОКИ"));
    for (int i = 0; i < SnippetCount(); i++) { const Named& s = SnippetInfo(i); GridNext(i, cols, gap); ImGui::PushID(i); if (UI::Tile("##sn", s.icon, UI::ru ? s.ru : s.en, tile)) ActSnippet(i); ImGui::PopID(); }
}

// ============================================================ inspector widgets
static bool ItemsEditor(JVal& arr) {
    bool changed = false; float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    for (size_t i = 0; i < arr.a.size(); i++) {
        if (arr.a[i].t != JVal::Str) { arr.a[i] = JVal::MakeStr(""); changed = true; }
        ImGui::PushID((int)i);
        ImGui::SetNextItemWidth(w - h - D(4));
        if (UI::InputStr("##it", &arr.a[i].s)) changed = true;
        ImGui::SameLine(0, D(4));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
        bool del = ImGui::Button(ICON_XMARK, ImVec2(h, h));
        ImGui::PopStyleVar(); ImGui::PopID();
        if (del) { arr.a.erase(arr.a.begin() + (long)i); changed = true; break; }
    }
    if (arr.a.size() < 64 && UI::Button(TR(ICON_PLUS "  Add item", ICON_PLUS "  Добавить пункт"), ImVec2(w, 0))) { char b[32]; snprintf(b, sizeof(b), "%s %d", TR("Item", "Пункт"), (int)arr.a.size() + 1); arr.a.push_back(JVal::MakeStr(b)); changed = true; }
    return changed;
}
static const char* const kEaseNames = "linear|inQuad|outQuad|inOutQuad|inCubic|outCubic|inOutCubic|inQuart|outQuart|inOutQuart|inExpo|outExpo|inOutExpo|inBack|outBack|inOutBack|outElastic|outBounce|inSine|outSine|inOutSine|inCirc|outCirc|inOutCirc|bezier|spring";
// Easing picker with a live curve; "bezier" gets draggable handles, "spring" two numbers.
static bool EaseEditor(JVal& p, const char* key) {
    const JVal* v = p.get(key); ImX::Ease e;
    if (v && v->t == JVal::Str) e.type = ImX::EaseTypeFromName(v->s.c_str());
    else if (v && v->t == JVal::Obj) { e.type = ImX::EaseTypeFromName(v->str("t", "outCubic")); const JVal* pp = v->get("p"); if (pp && pp->t == JVal::Arr) for (size_t i = 0; i < 4 && i < pp->a.size(); i++) e.p[i] = (float)pp->a[i].n; }
    else if (e.type == ImX::Ease_OutCubic) { e.p[0] = 0.25f; e.p[1] = 0.1f; e.p[2] = 0.25f; e.p[3] = 1.0f; }
    bool changed = false; int type = e.type;
    ImGui::PushID(key);
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(w);
    if (UI::Combo("##type", &type, kEaseNames)) { e.type = type; if (type == ImX::Ease_Bezier) { e.p[0] = 0.25f; e.p[1] = 0.1f; e.p[2] = 0.25f; e.p[3] = 1.0f; } if (type == ImX::Ease_Spring) { e.p[0] = 1.5f; e.p[1] = 6.0f; } changed = true; }
    float h = D(120); ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    ImGui::Dummy(ImVec2(w, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, UI::pal.surface, D(10));
    float padX = D(18), y0 = b.y - h * 0.22f, y1 = a.y + h * 0.22f, x0 = a.x + padX, x1 = b.x - padX;     // value 0 and 1
    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y0), IM_COL32(255, 255, 255, 26)); dl->AddLine(ImVec2(x0, y1), ImVec2(x1, y1), IM_COL32(255, 255, 255, 26));
    ImVec2 pts[65];
    for (int i = 0; i <= 64; i++) { float t = (float)i / 64.0f; pts[i] = ImVec2(x0 + (x1 - x0) * t, y0 + (y1 - y0) * ImX::Eval(e, t)); }
    dl->PushClipRect(a, b, true); dl->AddPolyline(pts, 65, UI::pal.accentHi, 0, D(2));
    float tm = fmodf((float)ImGui::GetTime(), 1.7f) / 1.2f; if (tm > 1.0f) tm = 1.0f;
    float ev = ImX::Eval(e, tm);
    dl->AddCircleFilled(ImVec2(x0 + (x1 - x0) * tm, y0 + (y1 - y0) * ev), D(5), IM_COL32(255, 255, 255, 255));
    dl->AddRectFilled(ImVec2(b.x - D(10), y0 + (y1 - y0) * ev - D(4)), ImVec2(b.x - D(4), y0 + (y1 - y0) * ev + D(4)), UI::pal.accent, D(2));     // the animated value itself
    dl->PopClipRect();
    if (e.type == ImX::Ease_Bezier) {
        for (int k = 0; k < 2; k++) {
            ImVec2 hp(x0 + (x1 - x0) * e.p[k * 2], y0 + (y1 - y0) * e.p[k * 2 + 1]), anchor = k == 0 ? ImVec2(x0, y0) : ImVec2(x1, y1);
            dl->AddLine(anchor, hp, IM_COL32(255, 255, 255, 90), D(1));
            ImGui::SetCursorScreenPos(ImVec2(hp.x - D(20), hp.y - D(20)));
            ImGui::PushID(k); ImGui::InvisibleButton("##h", ImVec2(D(40), D(40)));
            bool act = ImGui::IsItemActive();
            if (act) { ImX::TouchScrollLock(); ImVec2 m = ImGui::GetIO().MousePos; e.p[k * 2] = ImClamp((m.x - x0) / (x1 - x0), 0.0f, 1.0f); e.p[k * 2 + 1] = ImClamp((m.y - y0) / (y1 - y0), -0.6f, 1.6f); e.p[k * 2] = floorf(e.p[k * 2] * 100 + 0.5f) / 100; e.p[k * 2 + 1] = floorf(e.p[k * 2 + 1] * 100 + 0.5f) / 100; changed = true; }
            dl->AddCircleFilled(hp, D(act ? 9 : 7), k == 0 ? UI::pal.warn : UI::pal.ok); dl->AddCircle(hp, D(act ? 9 : 7), IM_COL32(255, 255, 255, 200), 0, D(1.5f));
            ImGui::PopID();
        }
        ImGui::SetCursorScreenPos(ImVec2(a.x, b.y + ImGui::GetStyle().ItemSpacing.y));
        static const struct { const char* name; float p[4]; } presets[] = { { "ease", { 0.25f, 0.1f, 0.25f, 1.0f } }, { "in", { 0.42f, 0, 1, 1 } }, { "out", { 0, 0, 0.58f, 1 } }, { "in-out", { 0.42f, 0, 0.58f, 1 } }, { "back", { 0.34f, 1.56f, 0.64f, 1 } }, { "snap", { 0.2f, 1.0f, 0.2f, 1 } } };
        float bw = (w - D(4) * 5) / 6.0f;
        ImGui::PushFont(UI::fontSmall); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(D(2), D(9)));
        for (int i = 0; i < 6; i++) { if (i) ImGui::SameLine(0, D(4)); if (ImGui::Button(presets[i].name, ImVec2(bw, 0))) { for (int k = 0; k < 4; k++) e.p[k] = presets[i].p[k]; changed = true; } }
        ImGui::PopStyleVar(); ImGui::PopFont();
        char buf[96]; snprintf(buf, sizeof(buf), "cubic-bezier(%.2f, %.2f, %.2f, %.2f)", e.p[0], e.p[1], e.p[2], e.p[3]); UI::Hint(buf);
    } else if (e.type == ImX::Ease_Spring) {
        ImGui::SetCursorScreenPos(ImVec2(a.x, b.y + ImGui::GetStyle().ItemSpacing.y));
        UI::RowLabel(TR("Oscillations", "Колебания")); if (UI::NumberF("##osc", &e.p[0], 0.25f, 8.0f, 0.25f)) changed = true;
        UI::RowLabel(TR("Damping", "Затухание")); if (UI::NumberF("##damp", &e.p[1], 1.0f, 20.0f, 0.5f)) changed = true;
    } else ImGui::SetCursorScreenPos(ImVec2(a.x, b.y + ImGui::GetStyle().ItemSpacing.y));
    ImGui::PopID();
    if (changed) {
        const char* name = ImX::EaseNames()[e.type];
        if (e.type == ImX::Ease_Bezier || e.type == ImX::Ease_Spring) { JVal o = JVal::MakeObj(); o.setStr("t", name); JVal arr = JVal::MakeArr(); for (int i = 0; i < 4; i++) arr.a.push_back(JVal::MakeNum(e.p[i])); o.set("p", arr); p.set(key, o); }
        else p.setStr(key, name);
    }
    return changed;
}
static bool VarPicker(JVal& p, const char* key, const char* typeSpec) {
    std::string type = typeSpec ? typeSpec : "bool"; bool optional = !type.empty() && type[type.size() - 1] == '?'; if (optional) type.erase(type.size() - 1);
    std::string cur = p.str(key, ""); bool changed = false;
    std::vector<std::string> names = S.doc.VarNames(type.c_str());
    bool known = cur.empty() || std::find(names.begin(), names.end(), cur) != names.end();
    std::string shown = cur.empty() ? TR("(none)", "(нет)") : (known ? cur : cur + " ?");
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, D(330)));
    if (ImGui::BeginCombo("##var", shown.c_str(), ImGuiComboFlags_HeightLargest)) {
        if (optional && ImGui::Selectable(TR("(none)", "(нет)"), cur.empty(), 0, ImVec2(0, D(40)))) { p.erase(key); changed = true; }
        for (size_t i = 0; i < names.size(); i++) if (ImGui::Selectable(names[i].c_str(), names[i] == cur, 0, ImVec2(0, D(40)))) { p.setStr(key, names[i]); changed = true; }
        ImGui::PushStyleColor(ImGuiCol_Text, UI::pal.accentHi);
        if (ImGui::Selectable(TR(ICON_PLUS "  New variable", ICON_PLUS "  Новая переменная"), false, 0, ImVec2(0, D(40)))) { p.setStr(key, S.doc.AddVar(type.c_str(), type == "bool" ? "flag" : type == "color" ? "color" : type == "string" ? "text" : "value")); changed = true; }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }
    return changed;
}
static bool ColorProp(JVal& p, const char* key, const char* defHex, bool optional) {
    float c[4] = { 1, 1, 1, 1 }; const JVal* v = p.get(key); bool present = v != 0;
    if (!(v && v->t == JVal::Str && ParseHexColor(v->s.c_str(), c))) { if (defHex) ParseHexColor(defHex, c); else { ImVec4 t = ImGui::ColorConvertU32ToFloat4(UI::pal.accent); c[0] = t.x; c[1] = t.y; c[2] = t.z; c[3] = 1; } }
    bool was = present;
    if (!UI::ColorField("##c", c, optional ? &present : 0)) return false;
    if (optional && was && !present) p.erase(key); else p.setStr(key, HexColor(c[0], c[1], c[2], c[3]));
    return true;
}
static std::string FirstLines(const std::string& s, int lines) {
    size_t pos = 0; for (int i = 0; i < lines && pos != std::string::npos; i++) { pos = s.find('\n', pos); if (pos != std::string::npos) pos++; }
    return pos == std::string::npos ? s : s.substr(0, pos) + "…";
}
static void CodePreview(const std::string& code, const std::string& nodeId, const char* key, int lang, const std::string& title) {
    float w = ImGui::GetContentRegionAvail().x;
    if (!code.empty()) {
        std::string pv = FirstLines(code, 4);
        ImGui::PushFont(UI::fontMono); ImVec2 ts = ImGui::CalcTextSize(pv.c_str()); ImVec2 a = ImGui::GetCursorScreenPos(); float h = ts.y + D(16);
        ImGui::PushID(key); bool tap = ImGui::InvisibleButton("##pv", ImVec2(w, h)); ImGui::PopID();
        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), IM_COL32(10, 12, 16, 255), D(8));
        dl->PushClipRect(a, ImVec2(a.x + w - D(6), a.y + h), true); dl->AddText(ImVec2(a.x + D(10), a.y + D(8)), lang == 0 ? IM_COL32(170, 220, 255, 255) : IM_COL32(190, 235, 190, 255), pv.c_str()); dl->PopClipRect();
        ImGui::PopFont();
        if (tap) OpenCode(nodeId, key, lang, title);
    } else {
        ImGui::PushID(key);
        if (UI::Button(lang == 0 ? TR(ICON_CODE "  Write Lua", ICON_CODE "  Написать Lua") : TR(ICON_CODE "  Write C++", ICON_CODE "  Написать C++"), ImVec2(w, 0))) OpenCode(nodeId, key, lang, title);
        ImGui::PopID();
    }
}
static bool ShapesEditor(JVal& arr) {
    static const char* const kinds[] = { "rect", "rectf", "grad", "glow", "circle", "circlef", "line", "text" };
    const char* names = TR("Outline|Filled rect|Gradient|Glow|Circle|Disc|Line|Text", "Контур|Прямоугольник|Градиент|Свечение|Окружность|Круг|Линия|Текст");
    bool changed = false; float w = ImGui::GetContentRegionAvail().x;
    for (size_t i = 0; i < arr.a.size(); i++) {
        JVal& s = arr.a[i]; if (s.t != JVal::Obj) { s = JVal::MakeObj(); changed = true; }
        ImGui::PushID((int)i);
        int kind = 0; std::string k = s.str("k", "rect"); for (int q = 0; q < 8; q++) if (k == kinds[q]) kind = q;
        float h = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(w - h - D(4));
        if (UI::Combo("##k", &kind, names)) { s.setStr("k", kinds[kind]); changed = true; }
        ImGui::SameLine(0, D(4)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
        bool del = ImGui::Button(ICON_TRASH, ImVec2(h, h)); ImGui::PopStyleVar();
        if (del) { arr.a.erase(arr.a.begin() + (long)i); ImGui::PopID(); changed = true; break; }
        bool circle = kind == 4 || kind == 5, text = kind == 7;
        struct F { const char* key; const char* en; const char* ru; float def, mn, mx, step; bool show; };
        F fs[] = { { "x", "X", "X", 0, -2000, 4000, 1, true }, { "y", "Y", "Y", 0, -2000, 4000, 1, true }, { "x2", "X2", "X2", 40, -2000, 4000, 1, !circle && !text }, { "y2", "Y2", "Y2", 40, -2000, 4000, 1, !circle && !text },
            { "r", "Radius", "Радиус", 12, 0, 2000, 0.5f, circle }, { "th", "Thickness", "Толщина", 1.5f, 0.5f, 40, 0.5f, kind == 0 || kind == 4 || kind == 6 }, { "round", "Rounding", "Скругление", 0, 0, 200, 0.5f, kind <= 3 },
            { "angle", "Angle", "Угол", 0, 0, 360, 1, kind == 2 }, { "size", "Glow size", "Размер свечения", 12, 0, 120, 0.5f, kind == 3 } };
        for (size_t f = 0; f < sizeof(fs) / sizeof(fs[0]); f++) { if (!fs[f].show) continue; ImGui::PushID(fs[f].key); float v = (float)s.num(fs[f].key, fs[f].def); UI::RowLabel(UI::ru ? fs[f].ru : fs[f].en); if (UI::NumberF("##n", &v, fs[f].mn, fs[f].mx, fs[f].step)) { s.setNum(fs[f].key, v); changed = true; } ImGui::PopID(); }
        if (text) { std::string t = s.str("text", "Text"); ImGui::SetNextItemWidth(w); if (UI::InputStr("##t", &t, TR("Text", "Текст"))) { s.setStr("text", t); changed = true; } }
        ImGui::PushID("c1"); UI::RowLabel(TR("Colour", "Цвет")); if (ColorProp(s, "col", "#ffffffff", false)) changed = true; ImGui::PopID();
        if (kind == 2) { ImGui::PushID("c2"); UI::RowLabel(TR("Colour 2", "Цвет 2")); if (ColorProp(s, "col2", "#4d80ffff", false)) changed = true; ImGui::PopID(); }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (arr.a.size() < 64 && UI::Button(TR(ICON_PLUS "  Add shape", ICON_PLUS "  Добавить фигуру"), ImVec2(w, 0))) { JVal s = JVal::MakeObj(); s.setStr("k", "rectf"); s.setNum("x", 0); s.setNum("y", 0); s.setNum("x2", 60); s.setNum("y2", 30); s.setStr("col", "#5b8cffff"); s.setNum("round", 6); arr.a.push_back(s); changed = true; }
    return changed;
}
static bool EditProp(JVal& p, const Prop& pr, const JVal& node) {
    const char* label = UI::ru ? pr.ru : pr.en; bool changed = false; float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushID(pr.key);
    switch (pr.kind) {
    case PK_Bool: { bool v = p.boolean(pr.key, pr.def != 0); UI::RowLabel(label, D(60)); if (UI::Toggle("##v", &v)) { p.setBool(pr.key, v); changed = true; } break; }
    case PK_Float: { float v = (float)p.num(pr.key, pr.def); UI::RowLabel(label); if (UI::NumberF("##v", &v, (float)pr.mn, (float)pr.mx, (float)pr.step)) { p.setNum(pr.key, v); changed = true; } break; }
    case PK_Int: { int v = (int)p.num(pr.key, pr.def); UI::RowLabel(label); if (UI::NumberI("##v", &v, (int)pr.mn, (int)pr.mx)) { p.setNum(pr.key, v); changed = true; } break; }
    case PK_Text: { std::string v = p.str(pr.key, ""); UI::Heading(label); ImGui::SetNextItemWidth(w); if (UI::InputStr("##v", &v)) { p.setStr(pr.key, v); changed = true; } break; }
    case PK_MText: { std::string v = p.str(pr.key, ""); UI::Heading(label);
        if (UI::InputLines("##v", &v, ImVec2(w, D(84)), false)) { p.setStr(pr.key, v); changed = true; }
        UI::Hint(TR("{name} inserts a variable, {name:%.1f} with a format", "{имя} вставляет переменную, {имя:%.1f} — с форматом")); break; }
    case PK_Color: UI::RowLabel(label); changed = ColorProp(p, pr.key, pr.opts, false); break;
    case PK_ColorOpt: UI::RowLabel(label); changed = ColorProp(p, pr.key, 0, true); break;
    case PK_Enum: { int v = (int)p.num(pr.key, pr.def); UI::RowLabel(label); if (UI::Combo("##v", &v, UI::ru && pr.optsRu ? pr.optsRu : pr.opts)) { p.setNum(pr.key, v); changed = true; } break; }
    case PK_Var: UI::RowLabel(label); changed = VarPicker(p, pr.key, pr.opts); break;
    case PK_Items: UI::Heading(label); changed = ItemsEditor(p.member(pr.key, JVal::Arr)); break;
    case PK_Ease: UI::Heading(label); changed = EaseEditor(p, pr.key); break;
    case PK_Font: {
        JVal& fonts = S.doc.Fonts(); std::string cur = p.str(pr.key, ""), shown = TR("(default)", "(по умолчанию)");
        for (size_t i = 0; i < fonts.a.size(); i++) if (cur == fonts.a[i].str("id", "")) { char b[160]; snprintf(b, sizeof(b), "%s  %.0f", fonts.a[i].str("name", ""), fonts.a[i].num("size", 16)); shown = b; }
        UI::RowLabel(label);
        if (ImGui::BeginCombo("##v", shown.c_str(), ImGuiComboFlags_HeightLargest)) {
            if (ImGui::Selectable(TR("(default)", "(по умолчанию)"), cur.empty(), 0, ImVec2(0, D(40)))) { p.erase(pr.key); changed = true; }
            for (size_t i = 0; i < fonts.a.size(); i++) { char b[160]; snprintf(b, sizeof(b), "%s  %.0f##%d", fonts.a[i].str("name", ""), fonts.a[i].num("size", 16), (int)i); if (ImGui::Selectable(b, cur == fonts.a[i].str("id", ""), 0, ImVec2(0, D(40)))) { p.setStr(pr.key, fonts.a[i].str("id", "")); changed = true; } }
            ImGui::EndCombo();
        }
        break; }
    case PK_Image: {
        std::vector<std::string> files = AssetFiles(false); std::string cur = p.str(pr.key, "");
        UI::RowLabel(label);
        if (ImGui::BeginCombo("##v", cur.empty() ? TR("(none)", "(нет)") : cur.c_str(), ImGuiComboFlags_HeightLargest)) {
            if (ImGui::Selectable(TR("(none)", "(нет)"), cur.empty(), 0, ImVec2(0, D(40)))) { p.erase(pr.key); changed = true; }
            for (size_t i = 0; i < files.size(); i++) if (ImGui::Selectable(files[i].c_str(), files[i] == cur, 0, ImVec2(0, D(40)))) { p.setStr(pr.key, files[i]); changed = true; }
            ImGui::EndCombo();
        }
        if (UI::Button(TR(ICON_UPLOAD "  Import image…", ICON_UPLOAD "  Импорт изображения…"), ImVec2(w, 0))) Cmd("pick image");
        break; }
    case PK_Lua: UI::Heading(label); CodePreview(p.str(pr.key, ""), node.str("id", ""), pr.key, 0, label); break;
    case PK_Cpp: UI::Heading(label); CodePreview(p.str(pr.key, ""), node.str("id", ""), pr.key, 1, label); break;
    case PK_Cond: { std::string v = p.str(pr.key, ""); UI::Heading(label); ImGui::SetNextItemWidth(w); if (UI::InputStr("##v", &v, TR("always · e.g. enabled && fov > 30", "всегда · напр. enabled && fov > 30"))) { if (v.empty()) p.erase(pr.key); else p.setStr(pr.key, v); changed = true; } break; }
    case PK_Shapes: UI::Heading(label); changed = ShapesEditor(p.member(pr.key, JVal::Arr)); break;
    }
    ImGui::PopID();
    return changed;
}
// Per-widget overrides of theme colours ("sc") and sizes ("sv").
static bool StyleOverrides(JVal& p) {
    bool changed = false; float w = ImGui::GetContentRegionAvail().x;
    JVal* sc = p.find("sc");
    if (sc && sc->t == JVal::Obj) for (size_t i = 0; i < sc->o.size(); i++) {
        ImGui::PushID(sc->o[i].first.c_str()); std::string key = sc->o[i].first;
        UI::RowLabel(key.c_str()); float c[4] = { 1, 1, 1, 1 }; if (sc->o[i].second.t == JVal::Str) ParseHexColor(sc->o[i].second.s.c_str(), c); bool present = true;
        if (UI::ColorField("##c", c, &present)) { if (!present) sc->erase(key.c_str()); else sc->setStr(key.c_str(), HexColor(c[0], c[1], c[2], c[3])); changed = true; ImGui::PopID(); break; }
        ImGui::PopID();
    }
    JVal* sv = p.find("sv");
    if (sv && sv->t == JVal::Obj) for (size_t i = 0; i < sv->o.size(); i++) {
        ImGui::PushID(sv->o[i].first.c_str()); std::string key = sv->o[i].first; JVal& v = sv->o[i].second; float h = ImGui::GetFrameHeight(); bool del = false;
        UI::Heading(key.c_str());
        float fw = (w - h - D(8)) * (v.t == JVal::Arr ? 0.5f : 1.0f) - (v.t == JVal::Arr ? D(2) : 0);
        if (v.t == JVal::Arr && v.a.size() >= 2) { for (int k = 0; k < 2; k++) { ImGui::PushID(k); float f = (float)v.a[(size_t)k].n; ImGui::SetNextItemWidth(fw); if (UI::NumberF("##n", &f, 0, 200, 0.5f)) { v.a[(size_t)k] = JVal::MakeNum(f); changed = true; } ImGui::SameLine(0, D(4)); ImGui::PopID(); } }
        else { float f = (float)v.n; ImGui::SetNextItemWidth(fw); if (UI::NumberF("##n", &f, 0, 200, key == "Alpha" || key == "DisabledAlpha" ? 0.05f : 0.5f)) { v = JVal::MakeNum(f); changed = true; } ImGui::SameLine(0, D(4)); }
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y)); del = ImGui::Button(ICON_XMARK, ImVec2(h, h)); ImGui::PopStyleVar();
        ImGui::PopID();
        if (del) { sv->erase(key.c_str()); changed = true; break; }
    }
    ImGui::SetNextItemWidth(w); ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, D(330)));
    if (ImGui::BeginCombo("##addc", TR(ICON_PLUS "  Override a theme colour", ICON_PLUS "  Переопределить цвет темы"), ImGuiComboFlags_HeightLargest | ImGuiComboFlags_NoArrowButton)) {
        for (int i = 0; i < ImGuiCol_COUNT; i++) { const char* name = ImGui::GetStyleColorName(i); if (sc && sc->has(name)) continue;
            if (ImGui::Selectable(name, false, 0, ImVec2(0, D(38)))) { ImVec4 c = S.pv ? S.pv->Style.Colors[i] : ImVec4(1, 1, 1, 1); p.member("sc", JVal::Obj).setStr(name, HexColor(c.x, c.y, c.z, c.w)); changed = true; } }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(w); ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, D(330)));
    if (ImGui::BeginCombo("##addv", TR(ICON_PLUS "  Override a theme size", ICON_PLUS "  Переопределить размер темы"), ImGuiComboFlags_HeightLargest | ImGuiComboFlags_NoArrowButton)) {
        for (int i = 0; i < ImForge::StyleVarCount(); i++) { const char* name = ImForge::StyleVarName(i); if (sv && sv->has(name)) continue;
            if (ImGui::Selectable(name, false, 0, ImVec2(0, D(38)))) {
                JVal& o = p.member("sv", JVal::Obj); ImGuiStyle& st = S.pv->Style; float a = 0, b = 0;
                for (int k = 0; k < ImForge::StyleFieldCount(); k++) if (!strcmp(ImForge::StyleFieldName(k), name)) { float* f = ImForge::StyleFieldPtr(&st, k); a = f[0]; if (ImForge::StyleFieldComponents(k) == 2) b = f[1]; }
                if (ImForge::StyleVarComponents(i) == 2) { JVal arr = JVal::MakeArr(); arr.a.push_back(JVal::MakeNum(a)); arr.a.push_back(JVal::MakeNum(b)); o.set(name, arr); } else o.setNum(name, a);
                changed = true; } }
        ImGui::EndCombo();
    }
    return changed;
}
void PanelProps() {
    JVal* n = S.doc.Find(S.sel);
    if (!n) { UI::Hint(TR("Tap a widget in the preview or in the Tree to edit it.\n\nDrag a window to move it, drag the orange corner to resize. Pinch to zoom, drag empty space to pan.",
                         "Нажмите на виджет в превью или в Дереве, чтобы изменить его.\n\nОкно можно перетащить, оранжевый уголок меняет размер. Щипок — масштаб, перетаскивание пустого места — сдвиг.")); return; }
    const TypeDef* td = FindType(NodeType(*n));
    if (!td) { UI::Hint(TR("Unknown widget type", "Неизвестный тип виджета")); return; }
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p0 = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(ImVec2(p0.x, p0.y + D(2)), UI::pal.accentHi, td->icon); dl->AddText(ImVec2(p0.x + D(28), p0.y + D(2)), UI::pal.text, UI::ru ? td->ru : td->en);
    ImVec2 ids = UI::fontSmall->CalcTextSizeA(UI::fontSmall->FontSize, FLT_MAX, 0, NodeId(*n)); dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(p0.x + w - ids.x, p0.y + D(4)), UI::pal.muted, NodeId(*n));
    ImGui::Dummy(ImVec2(w, D(24)));
    const char* quick = !strcmp(td->type, "TabBar") ? "TabItem" : !strcmp(td->type, "NavTabs") ? "Page" : !strcmp(td->type, "MenuBar") ? "Menu" : !strcmp(td->type, "Menu") ? "MenuItem" : 0;
    if (quick) { const TypeDef* q = FindType(quick); char b[128]; snprintf(b, sizeof(b), ICON_PLUS "  %s", UI::ru ? q->ru : q->en); if (UI::Button(b, ImVec2(w, 0))) { std::string keep = S.sel; ActAdd(quick); Select(keep); return; } }
    std::vector<Group> groups; Doc::Groups(*td, groups);
    JVal& p = NodeProps(*n); bool changed = false;
    for (size_t g = 0; g < groups.size(); g++) {
        const Group& gr = groups[g]; char hdr[128]; snprintf(hdr, sizeof(hdr), "%s###g%s", UI::ru ? gr.ru : gr.en, gr.en);
        if (!UI::Section(hdr, gr.open)) continue;
        ImGui::PushID(gr.en);
        for (int i = 0; i < gr.count; i++) {
            const Prop& pr = gr.props[i];
            if (pr.showIf && pr.showIf[0] == '@') { if (!strcmp(pr.showIf, "@w") && !(td->flags & (TF_W | TF_ItemW))) continue; if (!strcmp(pr.showIf, "@h") && !(td->flags & TF_H)) continue; }
            else if (!ShowIf(p, pr.showIf)) continue;
            if (EditProp(p, pr, *n)) changed = true;
        }
        if (!strcmp(gr.en, "Style") && StyleOverrides(p)) changed = true;
        ImGui::PopID();
    }
    if (changed) Commit();
}

// ============================================================ theme
static ImGuiStyle BaseStyle() { ImGuiStyle st; std::string base = S.doc.Theme().str("base", "dark"); if (base == "light") ImGui::StyleColorsLight(&st); else if (base == "classic") ImGui::StyleColorsClassic(&st); else ImGui::StyleColorsDark(&st); return st; }
static unsigned ToRGBA(const float c[4]) { return ((unsigned)(c[0] * 255 + 0.5f) << 24) | ((unsigned)(c[1] * 255 + 0.5f) << 16) | ((unsigned)(c[2] * 255 + 0.5f) << 8) | (unsigned)(c[3] * 255 + 0.5f); }
void PanelTheme() {
    float w = ImGui::GetContentRegionAvail().x; JVal& th = S.doc.Theme();
    ImGui::SetNextItemWidth(w); UI::Segmented("##tt", &S.themeTab, TR("Presets|Colours|Sizes|Motion", "Пресеты|Цвета|Размеры|Анимация"));
    if (S.themeTab == 0) {
        float gap = D(8); int cols = GridCols(w); ImVec2 tile((w - gap * (float)(cols - 1)) / (float)cols, D(54));
        for (int i = 0; i < ThemeCount(); i++) {
            GridNext(i, cols, gap); ImGui::PushID(i); ImVec2 a = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##t", tile)) { ApplyThemePreset(th, i); Commit(); S.doc.Checkpoint(); }
            ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 b(a.x + tile.x, a.y + tile.y);
            auto col = [&](int which) { unsigned v = ThemeSwatch(i, which); return IM_COL32((v >> 24) & 255, (v >> 16) & 255, (v >> 8) & 255, 255); };
            dl->AddRectFilled(a, b, col(0), D(10)); dl->AddRect(a, b, ImGui::IsItemHovered() ? UI::pal.accent : IM_COL32(255, 255, 255, 40), D(10));
            dl->AddRectFilled(ImVec2(a.x + D(10), b.y - D(18)), ImVec2(b.x - D(44), b.y - D(9)), col(1), D(4)); dl->AddRectFilled(ImVec2(b.x - D(38), b.y - D(18)), ImVec2(b.x - D(10), b.y - D(9)), col(2), D(4));
            dl->PushClipRect(a, b, true); dl->AddText(ImVec2(a.x + D(10), a.y + D(8)), col(3), ThemeName(i)); dl->PopClipRect();
            ImGui::PopID();
        }
        if (UI::Section(TR("Make a theme from colours", "Собрать тему из цветов"), false)) {
            static float gen[5][4]; static float rounding = 8; static bool border = false, init = false;
            if (!init) { init = true; const char* def[5] = { "#12141cff", "#222739ff", "#5b8cffff", "#b45cffff", "#e8ebf5ff" }; for (int i = 0; i < 5; i++) ParseHexColor(def[i], gen[i]); }
            const char* labels[5] = { TR("Background", "Фон"), TR("Controls", "Контролы"), TR("Accent", "Акцент"), TR("Accent 2", "Акцент 2"), TR("Text", "Текст") };
            for (int i = 0; i < 5; i++) { ImGui::PushID(i); UI::RowLabel(labels[i]); UI::ColorField("##g", gen[i]); ImGui::PopID(); }
            UI::RowLabel(TR("Rounding", "Скругление")); UI::NumberF("##r", &rounding, 0, 24, 1);
            UI::RowLabel(TR("Borders", "Рамки"), D(60)); UI::Toggle("##b", &border);
            if (UI::Button(TR(ICON_WAND "  Generate theme", ICON_WAND "  Сгенерировать тему"), ImVec2(w, 0), UI::Btn_Primary)) { GenerateTheme(th, ToRGBA(gen[0]), ToRGBA(gen[1]), ToRGBA(gen[2]), ToRGBA(gen[3]), ToRGBA(gen[4]), rounding, border); Commit(); S.doc.Checkpoint(); }
        }
    } else if (S.themeTab == 1) {
        int base = !strcmp(th.str("base", "dark"), "light") ? 1 : !strcmp(th.str("base", "dark"), "classic") ? 2 : 0;
        UI::RowLabel(TR("Base colours", "Базовые цвета")); if (UI::Combo("##base", &base, "Dark|Light|Classic")) { th.setStr("base", base == 1 ? "light" : base == 2 ? "classic" : "dark"); Commit(); }
        ImGui::SetNextItemWidth(w); UI::InputStr("##filter", &S.colorFilter, TR(ICON_SEARCH "  Filter, e.g. Button", ICON_SEARCH "  Фильтр, напр. Button"));
        ImGuiStyle bs = BaseStyle(); JVal& cols = th.member("colors", JVal::Obj); std::string filter = S.colorFilter; for (size_t i = 0; i < filter.size(); i++) filter[i] = (char)tolower((unsigned char)filter[i]);
        for (int i = 0; i < ImGuiCol_COUNT; i++) {
            const char* name = ImGui::GetStyleColorName(i);
            if (!filter.empty()) { std::string low = name; for (size_t k = 0; k < low.size(); k++) low[k] = (char)tolower((unsigned char)low[k]); if (low.find(filter) == std::string::npos) continue; }
            ImGui::PushID(i); const JVal* v = cols.get(name); bool present = v != 0; float c[4] = { bs.Colors[i].x, bs.Colors[i].y, bs.Colors[i].z, bs.Colors[i].w };
            if (v && v->t == JVal::Str) ParseHexColor(v->s.c_str(), c);
            UI::RowLabel(name);
            if (UI::ColorField("##c", c, &present)) { if (!present) cols.erase(name); else cols.setStr(name, HexColor(c[0], c[1], c[2], c[3])); Commit(); }
            ImGui::PopID();
        }
    } else if (S.themeTab == 2) {
        ImGuiStyle bs = BaseStyle(); JVal& st = th.member("style", JVal::Obj); float h = ImGui::GetFrameHeight();
        UI::Hint(TR("Values the project does not set are shown dimmed (ImGui defaults).", "Значения, не заданные в проекте, показаны приглушённо (значения ImGui по умолчанию)."));
        for (int i = 0; i < ImForge::StyleFieldCount(); i++) {
            const char* name = ImForge::StyleFieldName(i); int comps = ImForge::StyleFieldComponents(i); const JVal* v = st.get(name); float* def = ImForge::StyleFieldPtr(&bs, i);
            std::string nm = name; float mn = 0, mx = 60, step = 1;
            if (nm.find("Alpha") != std::string::npos || nm.find("Align") != std::string::npos) { mx = 1; step = 0.05f; } else if (nm.find("Rounding") != std::string::npos) { mx = 40; step = 0.5f; }
            else if (nm.find("BorderSize") != std::string::npos) { mx = 6; step = 0.5f; } else if (nm.find("Tessellation") != std::string::npos) { mn = 0.1f; mx = 5; step = 0.1f; } else if (nm == "WindowMinSize") { mn = 1; mx = 400; }
            float val[2] = { def[0], comps == 2 ? def[1] : 0 };
            if (v && comps == 1 && v->t == JVal::Num) val[0] = (float)v->n; if (v && comps == 2 && v->t == JVal::Arr && v->a.size() >= 2) { val[0] = (float)v->a[0].n; val[1] = (float)v->a[1].n; }
            ImGui::PushID(i);
            ImGui::PushStyleColor(ImGuiCol_Text, v ? UI::pal.text : UI::pal.muted); ImGui::PushFont(UI::fontSmall); ImGui::TextUnformatted(name); ImGui::PopFont(); ImGui::PopStyleColor();
            bool ch = false; float fw = comps == 2 ? (w - h - D(8)) * 0.5f - D(2) : (w - h - D(4));
            if (!v) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.6f);
            for (int k = 0; k < comps; k++) { ImGui::PushID(k); ImGui::SetNextItemWidth(fw); if (UI::NumberF("##n", &val[k], mn, mx, step)) ch = true; ImGui::SameLine(0, D(4)); ImGui::PopID(); }
            if (!v) ImGui::PopStyleVar();
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
            ImGui::BeginDisabled(!v); bool reset = ImGui::Button(ICON_ROTATE, ImVec2(h, h)); ImGui::EndDisabled();
            ImGui::PopStyleVar();
            if (reset) { st.erase(name); Commit(); }
            else if (ch) { if (comps == 2) { JVal a = JVal::MakeArr(); a.a.push_back(JVal::MakeNum(val[0])); a.a.push_back(JVal::MakeNum(val[1])); st.set(name, a); } else st.setNum(name, val[0]); Commit(); }
            ImGui::PopID();
        }
    } else {
        JVal& an = th.member("anim", JVal::Obj); bool ch = false;
        UI::Hint(TR("Hover and press animation for every button, checkbox, slider and input of the project. A widget can override it in its own \"Animation & effects\".",
                    "Анимация наведения и нажатия для всех кнопок, чекбоксов, слайдеров и полей проекта. Отдельный виджет может переопределить её в своих «Анимация и эффекты»."));
        bool on = an.boolean("on", false); UI::RowLabel(TR("Animate widgets", "Анимировать виджеты"), D(60)); if (UI::Toggle("##on", &on)) { an.setBool("on", on); ch = true; }
        if (on) {
            bool smooth = an.boolean("smooth", true); UI::RowLabel(TR("Smooth colour change", "Плавная смена цвета"), D(60)); if (UI::Toggle("##sm", &smooth)) { an.setBool("smooth", smooth); ch = true; }
            float dur = (float)an.num("hoverDur", 0.15); UI::RowLabel(TR("Duration, s", "Длительность, с")); if (UI::NumberF("##dur", &dur, 0, 2, 0.01f)) { an.setNum("hoverDur", dur); ch = true; }
            float hs = (float)an.num("hoverScale", 1.0); UI::RowLabel(TR("Scale on hover", "Масштаб при наведении")); if (UI::NumberF("##hs", &hs, 0.5f, 1.5f, 0.01f)) { an.setNum("hoverScale", hs); ch = true; }
            float ps = (float)an.num("pressScale", 1.0); UI::RowLabel(TR("Scale when pressed", "Масштаб при нажатии")); if (UI::NumberF("##ps", &ps, 0.5f, 1.5f, 0.01f)) { an.setNum("pressScale", ps); ch = true; }
            UI::Heading(TR("Easing", "Кривая")); if (EaseEditor(an, "ease")) ch = true;
        }
        JVal& opt = S.doc.Options(); bool ts = opt.boolean("touchScroll", true);
        ImGui::Separator();
        UI::RowLabel(TR("Touch scrolling (drag anywhere)", "Тач-прокрутка (тянуть в любом месте)"), D(60)); if (UI::Toggle("##ts", &ts)) { opt.setBool("touchScroll", ts); ch = true; }
        UI::Hint(TR("Window, text and page animations live in the properties of the window, text and sidebar.", "Анимации окна, текста и страниц находятся в свойствах окна, текста и сайдбара."));
        if (ch) Commit();
    }
}

// ============================================================ variables
void PanelVars() {
    float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight(); JVal& vars = S.doc.Vars();
    UI::Hint(TR("Variables hold the state of the menu. Widgets are bound to them; exported code has them in one struct.", "Переменные хранят состояние меню. Виджеты привязаны к ним; в экспорте они лежат в одной структуре."));
    static const char* const types[] = { "bool", "int", "float", "string", "color" };
    static std::string editBuf; static int editRow = -1;
    for (size_t i = 0; i < vars.a.size(); i++) {
        JVal& v = vars.a[i]; std::string name = v.str("name", ""), type = v.str("type", "bool");
        ImGui::PushID((int)i);
        ImGuiID nid = ImGui::GetID("##name"); bool active = ImGui::GetActiveID() == nid;
        if (!active && editRow == (int)i) editRow = -1;
        if (editRow != (int)i) { if (active) { editRow = (int)i; editBuf = name; } }
        std::string shown = editRow == (int)i ? editBuf : name;
        float tw = D(64);
        ImGui::SetNextItemWidth(w - tw - h - D(8));
        if (UI::InputStr("##name", editRow == (int)i ? &editBuf : &shown, 0, ImGuiInputTextFlags_CharsNoBlank)) { if (editRow != (int)i) { editRow = (int)i; editBuf = shown; } }
        if (ImGui::IsItemDeactivatedAfterEdit() && editRow == (int)i) {
            if (editBuf != name) { if (S.doc.RenameVar(name, editBuf)) S.doc.Checkpoint(); else UI::Toast(TR("Use a unique name of Latin letters, digits and _", "Нужно уникальное имя из латинских букв, цифр и _"), 2); }
            editRow = -1;
        }
        ImGui::SameLine(0, D(4));
        ImVec2 tp = ImGui::GetCursorScreenPos(); ImGui::Dummy(ImVec2(tw, h));
        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(tp, ImVec2(tp.x + tw, tp.y + h), IM_COL32(255, 255, 255, 12), D(8));
        ImVec2 ts = UI::fontSmall->CalcTextSizeA(UI::fontSmall->FontSize, FLT_MAX, 0, type.c_str()); dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(tp.x + (tw - ts.x) * 0.5f, tp.y + (h - ts.y) * 0.5f), UI::pal.accentHi, type.c_str());
        ImGui::SameLine(0, D(4));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y)); bool del = ImGui::Button(ICON_TRASH, ImVec2(h, h)); ImGui::PopStyleVar();
        bool ch = false;
        UI::RowLabel(TR("Initial value", "Начальное значение"), type == "bool" ? D(60) : 0);
        if (type == "bool") { bool b = v.boolean("val", false); if (UI::Toggle("##v", &b)) { v.setBool("val", b); ch = true; } }
        else if (type == "int") { int n = (int)v.num("val", 0); if (UI::NumberI("##v", &n, 0, 0)) { v.setNum("val", n); ch = true; } }
        else if (type == "float") { float f = (float)v.num("val", 0); if (UI::NumberF("##v", &f, 0, 0, 0.1f)) { v.setNum("val", f); ch = true; } }
        else if (type == "string") { std::string s = v.str("val", ""); if (UI::InputStr("##v", &s)) { v.setStr("val", s); ch = true; } }
        else { float c[4] = { 1, 1, 1, 1 }; ParseHexColor(v.str("val", "#ffffffff"), c); if (UI::ColorField("##v", c)) { v.setStr("val", HexColor(c[0], c[1], c[2], c[3])); ch = true; } }
        ImGui::Separator();
        ImGui::PopID();
        if (ch) Commit();
        if (del) { S.doc.RemoveVar(name); S.doc.Checkpoint(); break; }
    }
    UI::Heading(TR("ADD A VARIABLE", "ДОБАВИТЬ ПЕРЕМЕННУЮ"));
    float bw = (w - D(4) * 4) / 5.0f;
    for (int i = 0; i < 5; i++) { if (i) ImGui::SameLine(0, D(4)); ImGui::PushFont(UI::fontSmall); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(D(2), D(11))); bool add = ImGui::Button(types[i], ImVec2(bw, 0)); ImGui::PopStyleVar(); ImGui::PopFont();
        if (add) { S.doc.AddVar(types[i], i == 0 ? "flag" : i == 4 ? "color" : i == 3 ? "text" : "value"); S.doc.Checkpoint(); ImGui::SetScrollHereY(1.0f); } }
}

// ============================================================ code
static const char* kLuaHelp =
    "vars.name            read / write a project variable\n"
    "function init()      runs once after the script loads\n"
    "function frame()     runs every frame, before the windows\n"
    "print(...), notify(text, 'info'|'success'|'warning'|'error')\n"
    "rgba(r, g, b, a), hsv(h, s, v, a)   colours\n\n"
    "imgui.text(s) textColored(col, s) textDisabled(s) textWrapped(s) bulletText(s)\n"
    "imgui.textFx(s, 'gradient'|'rainbow'|'glow'|'shadow'|'typewriter'|'wave'|'pulse', colA, colB, speed)\n"
    "imgui.button(label, w, h) -> clicked   smallButton(label)   invisibleButton(id, w, h)\n"
    "v, changed = imgui.checkbox(label, v)   toggle(label, v)\n"
    "v, changed = imgui.sliderFloat(label, v, min, max)   sliderInt   dragFloat(label, v, speed, min, max)\n"
    "s, changed = imgui.inputText(label, s)\n"
    "i, changed = imgui.combo(label, i, {'a', 'b'})      (1-based)\n"
    "col, changed = imgui.colorEdit(label, col)\n"
    "imgui.progressBar(fraction, w, h, text)  spinner(id, radius, thickness, col)  badge(text, bg, fg)\n"
    "imgui.sameLine() separator() separatorText(s) spacing() newLine() dummy(w, h) indent(w) unindent(w)\n"
    "imgui.beginGroup() endGroup()   beginChild(id, w, h, border) endChild()\n"
    "imgui.beginWindow(title, flags) endWindow()   setNextWindowPos(x, y) setNextWindowSize(w, h)\n"
    "imgui.collapsingHeader(label)   treeNode(label) treePop()   selectable(label, selected)\n"
    "imgui.openPopup(id) beginPopup(id) endPopup() closeCurrentPopup()   setTooltip(s)\n"
    "imgui.pushStyleColor('Button', col) popStyleColor(n)   pushID(x) popID()   setNextItemWidth(w)\n"
    "imgui.isItemHovered() isItemActive() isItemClicked()   getItemRect() -> x1, y1, x2, y2\n"
    "imgui.getCursorScreenPos() setCursorScreenPos(x, y)   getContentRegionAvail() -> w, h\n"
    "imgui.getWindowPos() getWindowSize() getDisplaySize() getMousePos() isMouseDown()\n"
    "imgui.getTime() getDeltaTime() getFontSize() getFrameHeight() calcTextSize(s) getStyleColor('Text')\n"
    "imgui.tween(id, target, seconds, 'outCubic') -> value     ease(name, t)\n\n"
    "draw.layer('window'|'foreground'|'background')\n"
    "draw.line(x1, y1, x2, y2, col, thickness)   rect(x1, y1, x2, y2, col, rounding, thickness)\n"
    "draw.rectFilled(x1, y1, x2, y2, col, rounding)   gradient(x1, y1, x2, y2, colA, colB, angle, rounding)\n"
    "draw.glow(x1, y1, x2, y2, col, size, rounding)   circle(x, y, r, col, thickness)   circleFilled(x, y, r, col)\n"
    "draw.triangleFilled(x1, y1, x2, y2, x3, y3, col)   text(x, y, col, s)\n";
void PanelCode() {
    float w = ImGui::GetContentRegionAvail().x; JVal& code = S.doc.Code();
    ImGui::SetNextItemWidth(w); UI::Segmented("##ct", &S.codeTab, TR("Lua|C++|Console|API", "Lua|C++|Консоль|API"));
    if (S.codeTab == 0) {
        UI::Hint(TR("Lua runs live in the preview. The global script may define init() and frame(). Widgets have their own Lua in \"On click\" / \"On change\", and the Code block widget draws anything.",
                    "Lua работает прямо в превью. В глобальном скрипте можно определить init() и frame(). У виджетов есть свой Lua в «При нажатии» / «При изменении», а виджет «Блок кода» рисует что угодно."));
        UI::Heading(TR("GLOBAL SCRIPT", "ГЛОБАЛЬНЫЙ СКРИПТ"));
        CodePreview(code.str("lua", ""), "", "lua", 0, TR("Global Lua script", "Глобальный Lua-скрипт"));
        if (UI::Button(TR(ICON_PLUS "  Add a Code block to the menu", ICON_PLUS "  Добавить в меню блок кода"), ImVec2(w, 0))) ActAdd("Code");
    } else if (S.codeTab == 1) {
        UI::Hint(TR("C++ is pasted into the exported menu.cpp as is; the preview does not run it. Use it for the real logic of your menu.", "C++ вставляется в экспортируемый menu.cpp как есть; в превью он не выполняется. Здесь — настоящая логика вашего меню."));
        UI::Heading(TR("INCLUDES", "ПОДКЛЮЧЕНИЯ (#include)")); CodePreview(code.str("cppIncludes", ""), "", "cppIncludes", 1, "#include");
        UI::Heading(TR("DECLARATIONS (before the menu functions)", "ОБЪЯВЛЕНИЯ (перед функциями меню)")); CodePreview(code.str("cppGlobals", ""), "", "cppGlobals", 1, TR("Declarations", "Объявления"));
        UI::Heading(TR("EVERY FRAME (start of Draw)", "КАЖДЫЙ КАДР (начало Draw)")); CodePreview(code.str("cppFrame", ""), "", "cppFrame", 1, TR("Per-frame code", "Код каждого кадра"));
    } else if (S.codeTab == 2) {
        if (UI::Button(TR(ICON_TRASH "  Clear", ICON_TRASH "  Очистить"), ImVec2(0, 0))) S.console.clear();
        ImGui::SameLine(); if (UI::Button(TR(ICON_COPY "  Copy", ICON_COPY "  Копировать"), ImVec2(0, 0))) { std::string all; for (size_t i = 0; i < S.console.size(); i++) all += S.console[i] + "\n"; ImGui::SetClipboardText(all.c_str()); }
        if (S.console.empty()) UI::Hint(TR("print() output and script errors appear here.", "Здесь появляется вывод print() и ошибки скриптов."));
        ImGui::PushFont(UI::fontMono);
        for (size_t i = 0; i < S.console.size(); i++) { bool err = S.console[i].find("[lua]") != std::string::npos || S.console[i].find("error") != std::string::npos; ImGui::PushStyleColor(ImGuiCol_Text, err ? UI::pal.danger : UI::pal.text); ImGui::TextWrapped("%s", S.console[i].c_str()); ImGui::PopStyleColor(); }
        ImGui::PopFont();
    } else {
        ImGui::PushFont(UI::fontMono); ImGui::PushTextWrapPos(0.0f); ImGui::TextUnformatted(kLuaHelp); ImGui::PopTextWrapPos(); ImGui::PopFont();
    }
}

// ============================================================ project
void PanelProject() {
    float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    ImGui::SetNextItemWidth(w); UI::Segmented("##pt", &S.projectTab, TR("Canvas|Fonts|Images|Options", "Холст|Шрифты|Картинки|Опции"));
    if (S.projectTab == 0) {
        JVal& cv = S.doc.Canvas(); bool ch = false;
        UI::Hint(TR("The canvas is the screen your menu will run on: 1 unit = 1 pixel.", "Холст — это экран, на котором будет работать меню: 1 единица = 1 пиксель."));
        static const struct { const char* name; int w, h; } presets[] = { { "1280 × 720", 1280, 720 }, { "1920 × 1080", 1920, 1080 }, { "2400 × 1080", 2400, 1080 }, { "1600 × 720", 1600, 720 }, { "720 × 1280", 720, 1280 }, { "1080 × 1920", 1080, 1920 }, { "1080 × 2400", 1080, 2400 }, { "800 × 600", 800, 600 } };
        int cur = -1, cw = (int)cv.num("w", 1280), chh = (int)cv.num("h", 720); for (int i = 0; i < 8; i++) if (presets[i].w == cw && presets[i].h == chh) cur = i;
        std::string names; for (int i = 0; i < 8; i++) { if (i) names += "|"; names += presets[i].name; }
        UI::RowLabel(TR("Size preset", "Готовый размер")); int pick = cur; if (UI::Combo("##preset", &pick, names.c_str()) && pick >= 0) { cv.setNum("w", presets[pick].w); cv.setNum("h", presets[pick].h); ch = true; S.autoFit = true; }
        UI::RowLabel(TR("Width", "Ширина")); if (UI::NumberI("##w", &cw, 64, 8192)) { cv.setNum("w", cw); ch = true; S.autoFit = true; }
        UI::RowLabel(TR("Height", "Высота")); if (UI::NumberI("##h", &chh, 64, 8192)) { cv.setNum("h", chh); ch = true; S.autoFit = true; }
        int kind = (int)cv.num("bgKind", 2); UI::RowLabel(TR("Backdrop", "Фон превью")); if (UI::Combo("##kind", &kind, TR("Checkerboard|Solid colour|Game scene", "Шахматка|Сплошной цвет|Игровая сцена"))) { cv.setNum("bgKind", kind); ch = true; }
        ImGui::PushID("bg"); UI::RowLabel(TR("Backdrop colour", "Цвет фона")); if (ColorProp(cv, "bg", "#14161cff", false)) ch = true; ImGui::PopID();
        if (UI::Button(TR(ICON_EXPAND "  Fit the canvas to the view", ICON_EXPAND "  Вписать холст в экран"), ImVec2(w, 0))) FitView();
        if (ch) Commit();
    } else if (S.projectTab == 1) {
        JVal& fonts = S.doc.Fonts(); std::vector<std::string> files = AssetFiles(true); std::string def = S.doc.root.str("defFont", "");
        for (size_t i = 0; i < fonts.a.size(); i++) {
            JVal& f = fonts.a[i]; std::string id = f.str("id", ""); bool ch = false, isDef = id == def;
            ImGui::PushID((int)i);
            std::string name = f.str("name", ""); ImGui::SetNextItemWidth(w - h * 2 - D(8)); if (UI::InputStr("##name", &name, TR("Name", "Название"))) { f.setStr("name", name); ch = true; }
            ImGui::SameLine(0, D(4)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
            ImGui::PushStyleColor(ImGuiCol_Text, isDef ? UI::pal.warn : UI::pal.muted); if (ImGui::Button(ICON_STAR, ImVec2(h, h)) && !isDef) { S.doc.root.setStr("defFont", id); ch = true; } ImGui::PopStyleColor();
            ImGui::SameLine(0, D(4)); ImGui::BeginDisabled(fonts.a.size() <= 1); bool del = ImGui::Button(ICON_TRASH, ImVec2(h, h)); ImGui::EndDisabled(); ImGui::PopStyleVar();
            std::string file = f.str("file", "");
            UI::RowLabel(TR("File", "Файл"));
            if (ImGui::BeginCombo("##file", file.empty() ? "ProggyClean (ImGui)" : file.c_str(), ImGuiComboFlags_HeightLargest)) {
                if (ImGui::Selectable("ProggyClean (ImGui)", file.empty(), 0, ImVec2(0, D(40)))) { f.setStr("file", ""); ch = true; }
                for (size_t k = 0; k < files.size(); k++) if (ImGui::Selectable(files[k].c_str(), files[k] == file, 0, ImVec2(0, D(40)))) { f.setStr("file", files[k]); ch = true; }
                ImGui::EndCombo();
            }
            float size = (float)f.num("size", 16); UI::RowLabel(TR("Size", "Размер")); if (UI::NumberF("##size", &size, 6, 96, 1)) { f.setNum("size", size); ch = true; }
            bool cyr = f.boolean("cyr", true); UI::RowLabel(TR("Cyrillic glyphs", "Кириллица"), D(60)); if (UI::Toggle("##cyr", &cyr)) { f.setBool("cyr", cyr); ch = true; }
            bool ext = f.boolean("ext", false); UI::RowLabel(TR("Extended Latin, arrows, symbols", "Расширенная латиница, стрелки, символы"), D(60)); if (UI::Toggle("##ext", &ext)) { f.setBool("ext", ext); ch = true; }
            ImGui::Separator();
            ImGui::PopID();
            if (ch) Commit();
            if (del) { if (isDef) S.doc.root.setStr("defFont", fonts.a[i == 0 ? 1 : 0].str("id", "")); fonts.a.erase(fonts.a.begin() + (long)i); Commit(); S.doc.Checkpoint(); break; }
        }
        UI::Hint(TR("The star marks the default font. Other fonts are picked per widget: Style > Font.", "Звезда — шрифт по умолчанию. Остальные выбираются у виджета: Стиль > Шрифт."));
        if (UI::Button(TR(ICON_PLUS "  Add a font size", ICON_PLUS "  Добавить шрифт / размер"), ImVec2(w, 0))) { S.doc.AddFont("Roboto-Medium.ttf", 22); S.doc.Checkpoint(); }
        if (UI::Button(TR(ICON_UPLOAD "  Import .ttf / .otf…", ICON_UPLOAD "  Импорт .ttf / .otf…"), ImVec2(w, 0))) Cmd("pick font");
    } else if (S.projectTab == 2) {
        std::vector<std::string> files = AssetFiles(false);
        if (files.empty()) UI::Hint(TR("No images yet. Import PNG, JPEG or BMP, then add an Image widget.", "Картинок пока нет. Импортируйте PNG, JPEG или BMP и добавьте виджет «Изображение»."));
        for (size_t i = 0; i < files.size(); i++) {
            ImGui::PushID((int)i); ImGui::AlignTextToFramePadding(); UI::TextEllipsis(files[i].c_str(), w - h - D(12), UI::pal.text); ImGui::SameLine(w - h);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y)); if (ImGui::Button(ICON_TRASH, ImVec2(h, h))) { S.confirm = Confirm_DeleteAsset; S.confirmArg = files[i]; } ImGui::PopStyleVar();
            ImGui::PopID();
        }
        if (UI::Button(TR(ICON_UPLOAD "  Import image…", ICON_UPLOAD "  Импорт изображения…"), ImVec2(w, 0))) Cmd("pick image");
    } else {
        JVal& opt = S.doc.Options();
        static std::string nsBuf; static bool nsActive = false; if (!nsActive) nsBuf = opt.str("ns", "Menu");
        UI::RowLabel(TR("C++ namespace of the export", "C++ namespace экспорта")); UI::InputStr("##ns", &nsBuf, "Menu", ImGuiInputTextFlags_CharsNoBlank); nsActive = ImGui::IsItemActive();
        if (ImGui::IsItemDeactivatedAfterEdit()) { if (ValidIdentifier(nsBuf)) { opt.setStr("ns", nsBuf); Commit(); S.doc.Checkpoint(); } else UI::Toast(TR("Not a valid C++ identifier", "Это не идентификатор C++"), 2); }
        ImGui::Separator();
        UI::Heading(TR("EDITOR", "РЕДАКТОР"));
        int lang = UI::ru ? 1 : 0; UI::RowLabel(TR("Language", "Язык")); if (UI::Segmented("##lang", &lang, "English|Русский")) { UI::ru = lang == 1; SaveSettings(); }
        static float scale = 0; if (scale == 0 || !ImGui::IsAnyItemActive()) scale = S.uiScale;
        UI::RowLabel(TR("Interface size", "Размер интерфейса")); UI::NumberF("##scale", &scale, 0.7f, 1.6f, 0.05f);
        if (scale != S.uiScale && !ImGui::IsAnyItemActive()) { S.uiScale = scale; S.edFontsDirty = true; SaveSettings(); }
        if (UI::Button(TR(ICON_INFO "  About ImForge", ICON_INFO "  О программе"), ImVec2(w, 0))) S.shAbout = true;
    }
}

// ============================================================ sheets
static bool MenuRow(const char* icon, const char* label, const char* sub = 0) {
    float w = ImGui::GetContentRegionAvail().x, h = sub ? D(58) : D(50); ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(label); bool r = ImGui::InvisibleButton("##row", ImVec2(w, h)); ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::IsItemActive() ? IM_COL32(58, 66, 90, 255) : (ImGui::IsItemHovered() ? UI::pal.surfaceHi : UI::pal.surface), D(10));
    ImVec2 is = ImGui::CalcTextSize(icon); dl->AddText(ImVec2(p.x + D(16), p.y + (h - is.y) * 0.5f), UI::pal.accentHi, icon);
    dl->PushClipRect(p, ImVec2(p.x + w - D(8), p.y + h), true);
    if (sub) { dl->AddText(ImVec2(p.x + D(50), p.y + D(10)), UI::pal.text, label); dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(p.x + D(50), p.y + D(12) + ImGui::GetFontSize()), UI::pal.muted, sub); }
    else dl->AddText(ImVec2(p.x + D(50), p.y + (h - ImGui::GetFontSize()) * 0.5f), UI::pal.text, label);
    dl->PopClipRect();
    return r;
}
static void LoadCodeBuffer() {
    S.codeLoaded = true; S.codeBuf.clear();
    if (S.codeNode.empty()) S.codeBuf = S.doc.Code().str(S.codeKey.c_str(), "");
    else if (JVal* n = S.doc.Find(S.codeNode)) S.codeBuf = NodeProps(*n).str(S.codeKey.c_str(), "");
}
static void StoreCodeBuffer() {
    if (S.codeNode.empty()) { if (S.codeBuf.empty()) S.doc.Code().erase(S.codeKey.c_str()); else S.doc.Code().setStr(S.codeKey.c_str(), S.codeBuf); }
    else if (JVal* n = S.doc.Find(S.codeNode)) { if (S.codeBuf.empty()) NodeProps(*n).erase(S.codeKey.c_str()); else NodeProps(*n).setStr(S.codeKey.c_str(), S.codeBuf); }
    else return;
    Commit();
}
void SetCodeFromHost(const std::string& text) { if (!S.shCode) return; S.codeBuf = text; StoreCodeBuffer(); S.doc.Checkpoint(); }
static std::string TimeStr(long long t) { time_t tt = (time_t)t; struct tm tmv; localtime_r(&tt, &tmv); char b[48]; strftime(b, sizeof(b), "%d.%m.%Y %H:%M", &tmv); return b; }
void DrawSheets() {
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    // ---- main menu
    if (S.shMenu && UI::BeginSheet(TR("Menu", "Меню"), &S.shMenu, ImVec2(D(420), D(470)))) {
        if (MenuRow(ICON_FILE, TR("New project", "Новый проект"), TR("Start from a template", "Начать с шаблона"))) { S.shMenu = false; S.shNew = true; }
        if (MenuRow(ICON_FOLDER, TR("Projects", "Проекты"), TR("Open, rename, duplicate, delete", "Открыть, переименовать, копировать, удалить"))) { S.shMenu = false; S.shProjects = true; }
        if (MenuRow(ICON_IMPORT, TR("Import", "Импорт"), TR("An exported .zip or a .imforge.json", "Экспортированный .zip или .imforge.json"))) Cmd("pick project");
        if (MenuRow(ICON_EXPORT, TR("Export to ZIP", "Экспорт в ZIP"), TR("C++ code, fonts, project file", "C++ код, шрифты, файл проекта"))) { S.shMenu = false; S.shExport = true; }
        if (MenuRow(ICON_LANGUAGE, UI::ru ? "English" : "Русский", TR("Switch the interface language", "Сменить язык интерфейса"))) { UI::ru = !UI::ru; SaveSettings(); S.shMenu = false; }
        if (MenuRow(ICON_INFO, TR("About", "О программе"))) { S.shMenu = false; S.shAbout = true; }
        UI::EndSheet();
    }
    // ---- templates
    if (S.shNew && UI::BeginSheet(TR("New project", "Новый проект"), &S.shNew, ImVec2(D(440), D(520)))) {
        for (int i = 0; i < TemplateCount(); i++) { const Named& t = TemplateInfo(i); if (MenuRow(t.icon, UI::ru ? t.ru : t.en, UI::ru ? t.descRu : t.descEn)) { NewProject(i); S.shNew = false; } }
        UI::EndSheet();
    }
    // ---- projects
    if (S.shProjects && UI::BeginSheet(TR("Projects", "Проекты"), &S.shProjects, ImVec2(D(460), D(560)))) {
        float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
        if (UI::Button(TR(ICON_PLUS "  New", ICON_PLUS "  Новый"), ImVec2((w - D(8)) * 0.5f, 0), UI::Btn_Primary)) { S.shProjects = false; S.shNew = true; }
        ImGui::SameLine(); if (UI::Button(TR(ICON_IMPORT "  Import", ICON_IMPORT "  Импорт"), ImVec2((w - D(8)) * 0.5f, 0))) Cmd("pick project");
        std::vector<ZipIO::DirItem> list = ProjectList();
        for (size_t i = 0; i < list.size(); i++) {
            ImGui::PushID((int)i); bool current = list[i].name == S.doc.name;
            if (S.renameFrom == list[i].name) {
                ImGui::SetNextItemWidth(w - h * 2 - D(8)); UI::InputStr("##rn", &S.renameBuf, 0, ImGuiInputTextFlags_AutoSelectAll);
                ImGui::SameLine(0, D(4)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
                bool ok = ImGui::Button(ICON_CHECK, ImVec2(h, h)); ImGui::SameLine(0, D(4)); bool cancel = ImGui::Button(ICON_XMARK, ImVec2(h, h)); ImGui::PopStyleVar();
                if (ok) {
                    std::string nn = ZipIO::SafeName(S.renameBuf);
                    if (nn.empty() || (nn != list[i].name && ZipIO::Exists(ProjectPath(nn)))) UI::Toast(TR("This name is taken or empty", "Имя занято или пустое"), 2);
                    else { if (current) { SaveNow(); ZipIO::Remove(ProjectPath(list[i].name)); S.doc.name = nn; S.doc.unsaved = true; SaveNow(); SaveSettings(); } else { std::string data; if (ZipIO::ReadFile(ProjectPath(list[i].name), data) && ZipIO::WriteFile(ProjectPath(nn), data) && nn != list[i].name) ZipIO::Remove(ProjectPath(list[i].name)); } S.renameFrom.clear(); }
                }
                if (cancel) S.renameFrom.clear();
            } else {
                float bw = D(38); ImVec2 p = ImGui::GetCursorScreenPos(); float rh = D(54), tw = w - bw * 3 - D(6);
                bool open = ImGui::InvisibleButton("##open", ImVec2(tw, rh));
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rh), current ? ImX::MulAlpha(UI::pal.accent, 0.22f) : UI::pal.surface, D(10));
                dl->PushClipRect(p, ImVec2(p.x + tw, p.y + rh), true);
                dl->AddText(ImVec2(p.x + D(14), p.y + D(8)), UI::pal.text, list[i].name.c_str());
                char sub[96]; snprintf(sub, sizeof(sub), "%s  ·  %.1f KB", TimeStr(list[i].mtime).c_str(), (double)list[i].size / 1024.0);
                dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(p.x + D(14), p.y + D(10) + ImGui::GetFontSize()), UI::pal.muted, sub);
                dl->PopClipRect();
                ImGui::SameLine(0, D(2)); ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (rh - bw) * 0.5f); if (UI::IconButton("##ren", ICON_PEN, bw)) { S.renameFrom = list[i].name; S.renameBuf = list[i].name; }
                ImGui::SameLine(0, D(2)); if (UI::IconButton("##dup", ICON_CLONE, bw)) { if (current) SaveNow(); std::string data; std::string nn = list[i].name; for (int k = 2; ZipIO::Exists(ProjectPath(nn)); k++) { char s[16]; snprintf(s, sizeof(s), " %d", k); nn = list[i].name + s; } if (ZipIO::ReadFile(ProjectPath(list[i].name), data)) ZipIO::WriteFile(ProjectPath(nn), data); }
                ImGui::SameLine(0, D(2)); if (UI::IconButton("##del", ICON_TRASH, bw)) { S.confirm = Confirm_DeleteProject; S.confirmArg = list[i].name; }
                if (open && !current) { if (OpenProject(list[i].name)) S.shProjects = false; else UI::Toast(TR("Cannot open this project", "Не удалось открыть проект"), 3); }
                else if (open) S.shProjects = false;
            }
            ImGui::PopID();
        }
        UI::EndSheet();
    }
    // ---- export
    static Codegen::Output exportInfo; static std::string exportKey;
    if (S.shExport && UI::BeginSheet(TR("Export to ZIP", "Экспорт в ZIP"), &S.shExport, ImVec2(D(460), D(640)))) {
        float w = ImGui::GetContentRegionAvail().x; Codegen::Options& o = S.exportOpt; o.ns = S.doc.Options().str("ns", "Menu");
        char key[64]; snprintf(key, sizeof(key), "%d%d%d|%zu|%d", o.lua, o.embedFonts, o.jsonRuntime, S.doc.checkpoint.size(), (int)S.doc.undo.size());
        if (exportKey != key) { exportKey = key; Codegen::Generate(S.doc, o, exportInfo); }
        UI::Hint(TR("The archive holds plain Dear ImGui C++ (menu.h, menu.cpp, imx.h), the assets and the project file for importing back.",
                    "В архиве — обычный C++ для Dear ImGui (menu.h, menu.cpp, imx.h), ресурсы и файл проекта для обратного импорта."));
        if (UI::Button(TR(ICON_DOWNLOAD "  Save ZIP…", ICON_DOWNLOAD "  Сохранить ZIP…"), ImVec2(w, D(46)), UI::Btn_Primary)) DoExport(false);
        float bw = (w - D(8)) * 0.5f;
        if (UI::Button(TR(ICON_SHARE "  Share", ICON_SHARE "  Поделиться"), ImVec2(bw, 0))) DoExport(true);
        ImGui::SameLine(); if (UI::Button(TR(ICON_CODE "  View code", ICON_CODE "  Смотреть код"), ImVec2(bw, 0))) { S.codeView = "// ===== menu.h =====\n" + exportInfo.header + "\n// ===== menu.cpp =====\n" + exportInfo.source; S.shCodeView = true; }
        UI::Heading(TR("WHAT GOES INTO THE ARCHIVE", "ЧТО ПОЛОЖИТЬ В АРХИВ"));
        struct Opt { bool* v; const char* en; const char* ru; const char* subEn; const char* subRu; };
        Opt opts[] = { { &o.embedFonts, "Embed fonts into the code", "Встроить шрифты в код", "No font files needed at run time (best for Android)", "Файлы шрифтов не нужны при запуске (удобно для Android)" },
            { &o.lua, "Lua scripts", "Lua-скрипты", exportInfo.usesLua ? "The project uses Lua: adds imx_lua.h, needs Lua 5.4" : "The project has no Lua code", exportInfo.usesLua ? "В проекте есть Lua: добавит imx_lua.h, нужен Lua 5.4" : "В проекте нет Lua-кода" },
            { &o.example, "Desktop example", "Пример для ПК", "main.cpp + CMake (GLFW, OpenGL 3)", "main.cpp + CMake (GLFW, OpenGL 3)" },
            { &o.imguiSources, "Dear ImGui sources", "Исходники Dear ImGui", "v1.91.9b with the GLFW / OpenGL3 / Android backends", "v1.91.9b с бэкендами GLFW / OpenGL3 / Android" },
            { &o.luaSources, "Lua 5.4 sources", "Исходники Lua 5.4", "", "" },
            { &o.jsonRuntime, "JSON runtime", "JSON-рантайм", "Renders the project file without generated code", "Рисует файл проекта без генерации кода" } };
        for (size_t i = 0; i < sizeof(opts) / sizeof(opts[0]); i++) {
            ImGui::PushID((int)i); ImVec2 p = ImGui::GetCursorScreenPos(); float rh = D(52);
            bool tap = ImGui::InvisibleButton("##o", ImVec2(w, rh)); if (tap) { *opts[i].v = !*opts[i].v; SaveSettings(); }
            ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rh), UI::pal.surface, D(10));
            float t = ImX::Tween(ImGui::GetItemID(), *opts[i].v ? 1.0f : 0.0f, 0.15f); float sw = D(40), sh = D(22); ImVec2 sp(p.x + w - sw - D(12), p.y + (rh - sh) * 0.5f);
            dl->AddRectFilled(sp, ImVec2(sp.x + sw, sp.y + sh), ImX::MixU32(UI::pal.surfaceHi, UI::pal.accent, t), sh * 0.5f); dl->AddCircleFilled(ImVec2(sp.x + sh * 0.5f + (sw - sh) * t, sp.y + sh * 0.5f), sh * 0.5f - D(2.5f), IM_COL32(255, 255, 255, 255));
            dl->PushClipRect(p, ImVec2(sp.x - D(6), p.y + rh), true);
            const char* sub = UI::ru ? opts[i].subRu : opts[i].subEn;
            dl->AddText(ImVec2(p.x + D(14), p.y + (*sub ? D(8) : (rh - ImGui::GetFontSize()) * 0.5f)), UI::pal.text, UI::ru ? opts[i].ru : opts[i].en);
            if (*sub) dl->AddText(UI::fontSmall, UI::fontSmall->FontSize, ImVec2(p.x + D(14), p.y + D(10) + ImGui::GetFontSize()), UI::pal.muted, sub);
            dl->PopClipRect(); ImGui::PopID();
        }
        for (size_t i = 0; i < exportInfo.warnings.size(); i++) { ImGui::PushStyleColor(ImGuiCol_Text, UI::pal.warn); ImGui::PushFont(UI::fontSmall); ImGui::TextWrapped(ICON_INFO "  %s", exportInfo.warnings[i].c_str()); ImGui::PopFont(); ImGui::PopStyleColor(); }
        char info[160]; snprintf(info, sizeof(info), "namespace %s  ·  menu.cpp: %.1f KB", o.ns.c_str(), (double)exportInfo.source.size() / 1024.0); UI::Hint(info);
        UI::EndSheet();
    }
    if (S.shCodeView && UI::BeginSheet(TR("Generated code", "Сгенерированный код"), &S.shCodeView, ImVec2(ds.x - D(16), ds.y - D(16)))) {
        if (UI::Button(TR(ICON_COPY "  Copy all", ICON_COPY "  Копировать всё"), ImVec2(0, 0))) { ImGui::SetClipboardText(S.codeView.c_str()); UI::Toast(TR("Copied", "Скопировано"), 1); }
        ImGui::PushFont(UI::fontMono); ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(200, 215, 235, 255));
        ImGui::BeginChild("##code", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar); ImGui::TextUnformatted(S.codeView.c_str(), S.codeView.c_str() + S.codeView.size()); ImGui::EndChild();
        ImGui::PopStyleColor(); ImGui::PopFont();
        UI::EndSheet();
    }
    // ---- code editor
    if (S.shCode && UI::BeginSheet(S.codeLang == 0 ? "Lua" : "C++", &S.shCode, ImVec2(ds.x - D(16), ds.y - D(16)))) {
        if (!S.codeLoaded) LoadCodeBuffer();
        float w = ImGui::GetContentRegionAvail().x; bool changed = false;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(4), D(6)));
        if (UI::Button(ICON_PASTE, ImVec2(D(46), 0))) { S.codeBuf += S.clipboard; changed = true; }
        ImGui::SameLine(); if (UI::Button(ICON_COPY, ImVec2(D(46), 0))) { ImGui::SetClipboardText(S.codeBuf.c_str()); UI::Toast(TR("Copied", "Скопировано"), 1); }
        ImGui::SameLine(); if (UI::Button(ICON_TRASH, ImVec2(D(46), 0))) { S.codeBuf.clear(); changed = true; }
        if (S.nativeEdit) { ImGui::SameLine(); if (UI::Button(TR(ICON_KEYBOARD "  System editor", ICON_KEYBOARD "  Системный редактор"), ImVec2(0, 0))) Cmd("edit " + S.codeTitle + "\t" + S.codeBuf); }
        ImGui::SameLine(); UI::TextEllipsis(S.codeTitle.c_str(), ImMax(D(20), ImGui::GetContentRegionAvail().x), UI::pal.muted);
        ImGui::PopStyleVar();
        if (S.codeLang == 0) {
            static const struct { const char* name; const char* code; } ins[] = { { "text", "imgui.text('Hello')\n" }, { "button", "if imgui.button('Click') then\n  notify('clicked', 'success')\nend\n" }, { "vars", "vars.name = vars.name\n" },
                { "frame()", "function frame()\n  \nend\n" }, { "draw", "local x, y = imgui.getCursorScreenPos()\ndraw.rectFilled(x, y, x + 80, y + 24, rgba(91, 140, 255), 6)\nimgui.dummy(80, 24)\n" }, { "tween", "local a = imgui.tween('my_anim', vars.flag and 1 or 0, 0.3, 'outCubic')\n" } };
            ImGui::PushFont(UI::fontSmall); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(D(9), D(8))); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(D(4), D(6)));
            for (size_t i = 0; i < sizeof(ins) / sizeof(ins[0]); i++) { if (i) ImGui::SameLine(); if (ImGui::GetContentRegionAvail().x < D(60)) ImGui::NewLine(); if (ImGui::Button(ins[i].name)) { if (!S.codeBuf.empty() && S.codeBuf[S.codeBuf.size() - 1] != '\n') S.codeBuf += "\n"; S.codeBuf += ins[i].code; changed = true; } }
            ImGui::PopStyleVar(2); ImGui::PopFont();
        }
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(10, 12, 16, 255));
        if (UI::InputLines("##code", &S.codeBuf, ImVec2(w, ImMax(D(80), ImGui::GetContentRegionAvail().y - D(4))), true)) changed = true;
        ImGui::PopStyleColor();
        if (changed) StoreCodeBuffer();
        UI::EndSheet();
    }
    // ---- about
    if (S.shAbout && UI::BeginSheet(TR("About ImForge", "О программе"), &S.shAbout, ImVec2(D(440), D(520)))) {
        ImGui::TextUnformatted("ImForge " IMFORGE_VERSION);
        UI::Hint(TR("A Dear ImGui menu editor. The preview is rendered by Dear ImGui itself, and so is this editor.", "Редактор меню для Dear ImGui. Превью рисует сам Dear ImGui — как и весь этот редактор."));
        if (UI::Button(ICON_LINK "  github.com/iHOWi2/imforge", ImVec2(ImGui::GetContentRegionAvail().x, 0))) Cmd("url https://github.com/iHOWi2/imforge");
        ImGui::Separator();
        UI::Heading(TR("BUILT WITH", "ИСПОЛЬЗУЕТСЯ"));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted("Dear ImGui " IMGUI_VERSION " — Omar Cornut and contributors (MIT)\nLua 5.4 — PUC-Rio (MIT)\nminiz — Rich Geldreich and contributors (MIT)\nstb_image — Sean Barrett (public domain / MIT)\nFont Awesome 6 Free — Fonticons (SIL OFL 1.1)\nRoboto, Cousine, Droid Sans (Apache 2.0), Karla (SIL OFL 1.1)");
        ImGui::PopTextWrapPos();
        UI::Hint(TR("ImForge itself, imx.h and the runtime are MIT licensed. The code you export is yours.", "Сам ImForge, imx.h и рантайм распространяются под лицензией MIT. Экспортированный код — ваш."));
        UI::EndSheet();
    }
    // ---- confirmation
    if (S.confirm) {
        if (!ImGui::IsPopupOpen("##confirm")) ImGui::OpenPopup("##confirm");
        ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f)); ImGui::SetNextWindowSize(ImVec2(ImMin(D(340), ds.x - D(24)), 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, D(16)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(18), D(16)));
        if (ImGui::BeginPopupModal("##confirm", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::PushTextWrapPos(0.0f); ImGui::Text("%s\n«%s»?", S.confirm == Confirm_DeleteProject ? TR("Delete the project", "Удалить проект") : TR("Delete the file", "Удалить файл"), S.confirmArg.c_str()); ImGui::PopTextWrapPos();
            UI::Hint(TR("This cannot be undone.", "Это действие нельзя отменить."));
            float bw = (ImGui::GetContentRegionAvail().x - D(8)) * 0.5f;
            if (UI::Button(TR("Cancel", "Отмена"), ImVec2(bw, 0))) S.confirm = 0;
            ImGui::SameLine();
            if (UI::Button(TR("Delete", "Удалить"), ImVec2(bw, 0), UI::Btn_Danger)) {
                if (S.confirm == Confirm_DeleteProject) {
                    bool current = S.confirmArg == S.doc.name; ZipIO::Remove(ProjectPath(S.confirmArg));
                    if (current) { S.doc.unsaved = false; std::vector<ZipIO::DirItem> list = ProjectList(); if (list.empty() || !OpenProject(list[0].name)) NewProject(0); }
                } else if (S.confirm == Confirm_DeleteAsset) { ZipIO::Remove(S.dataDir + "/assets/" + ZipIO::SafeName(S.confirmArg)); ReloadAssets(); S.doc.dirty = true; }
                S.confirm = 0;
            }
            if (!S.confirm) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
    }
}

} // namespace Ed
