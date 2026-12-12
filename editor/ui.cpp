#include "ui.h"
#include "icons.h"
#include "imgui_internal.h"
#include "imx.h"
#include <vector>
#include <stdio.h>
#include <math.h>

namespace UI {

Palette pal = { IM_COL32(13, 15, 20, 255), IM_COL32(21, 24, 32, 255), IM_COL32(32, 37, 49, 255), IM_COL32(44, 50, 66, 255), IM_COL32(52, 58, 76, 255), IM_COL32(232, 235, 244, 255),
    IM_COL32(139, 148, 170, 255), IM_COL32(104, 136, 255, 255), IM_COL32(139, 164, 255, 255), IM_COL32(255, 96, 110, 255), IM_COL32(74, 204, 140, 255), IM_COL32(245, 180, 70, 255) };
float dp = 1.0f; bool ru = false; ImFont *fontUI = 0, *fontSmall = 0, *fontMono = 0; int kbdWant = 0; int scrollToActive = 0;

static ImVec4 V(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
static bool FileExists(const std::string& p) { FILE* f = fopen(p.c_str(), "rb"); if (!f) return false; fclose(f); return true; }
void BuildFonts(const std::string& dir, float density) {
    ImGuiIO& io = ImGui::GetIO(); io.Fonts->Clear();
    static ImVector<ImWchar> ranges, iconRanges;
    if (ranges.empty()) {
        ImFontGlyphRangesBuilder b; b.AddRanges(io.Fonts->GetGlyphRangesDefault()); b.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
        static const ImWchar extra[] = { 0x2013, 0x2026, 0x2190, 0x2193, 0x00B7, 0x00B7, 0x00B0, 0x00B0, 0x2022, 0x2022, 0 }; b.AddRanges(extra); b.BuildRanges(&ranges);
        ImFontGlyphRangesBuilder ib; for (const unsigned short* g = kIconGlyphs; *g; g++) ib.AddChar((ImWchar)*g); ib.BuildRanges(&iconRanges);
    }
    std::string text = dir + "/Roboto-Medium.ttf", icons = dir + "/fa-solid-900.ttf", mono = dir + "/Cousine-Regular.ttf";
    const float sizes[2] = { 15.0f, 12.0f }; ImFont* out[2] = { 0, 0 };
    for (int i = 0; i < 2; i++) {
        float px = floorf(sizes[i] * density + 0.5f);
        if (FileExists(text)) out[i] = io.Fonts->AddFontFromFileTTF(text.c_str(), px, 0, ranges.Data);
        if (!out[i]) { ImFontConfig c; c.SizePixels = px < 13 ? 13 : px; out[i] = io.Fonts->AddFontDefault(&c); }
        if (FileExists(icons)) { ImFontConfig c; c.MergeMode = true; c.GlyphMinAdvanceX = px; c.GlyphOffset.y = floorf(px * 0.06f); c.PixelSnapH = true; io.Fonts->AddFontFromFileTTF(icons.c_str(), floorf(px * 0.92f), &c, iconRanges.Data); }
    }
    fontUI = out[0]; fontSmall = out[1]; fontMono = 0;
    if (FileExists(mono)) fontMono = io.Fonts->AddFontFromFileTTF(mono.c_str(), floorf(13.0f * density + 0.5f), 0, ranges.Data);
    if (!fontMono) fontMono = fontUI;
    io.FontDefault = fontUI;
}
void ApplyStyle() {
    ImGuiStyle st; ImGui::StyleColorsDark(&st);
    st.WindowPadding = ImVec2(12, 12); st.FramePadding = ImVec2(11, 10); st.ItemSpacing = ImVec2(8, 8); st.ItemInnerSpacing = ImVec2(8, 6); st.CellPadding = ImVec2(6, 6);
    st.WindowRounding = 0; st.ChildRounding = 10; st.FrameRounding = 9; st.PopupRounding = 12; st.GrabRounding = 9; st.TabRounding = 8; st.ScrollbarRounding = 6;
    st.ScrollbarSize = 5; st.GrabMinSize = 22; st.WindowBorderSize = 0; st.ChildBorderSize = 0; st.PopupBorderSize = 1; st.FrameBorderSize = 0; st.IndentSpacing = 16;
    st.SelectableTextAlign = ImVec2(0.0f, 0.5f); st.WindowMinSize = ImVec2(8, 8); st.DisabledAlpha = 0.4f; st.TouchExtraPadding = ImVec2(2, 2);
    st.ScaleAllSizes(dp);
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = V(pal.text); c[ImGuiCol_TextDisabled] = V(pal.muted); c[ImGuiCol_WindowBg] = V(pal.panel); c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_PopupBg] = V(IM_COL32(26, 30, 40, 252));
    c[ImGuiCol_Border] = V(pal.border); c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0); c[ImGuiCol_FrameBg] = V(pal.surface); c[ImGuiCol_FrameBgHovered] = V(pal.surfaceHi); c[ImGuiCol_FrameBgActive] = V(pal.surfaceHi);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBgCollapsed] = V(pal.panel); c[ImGuiCol_MenuBarBg] = V(pal.panel);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_ScrollbarGrab] = V(IM_COL32(70, 78, 100, 160)); c[ImGuiCol_ScrollbarGrabHovered] = V(IM_COL32(90, 100, 128, 200)); c[ImGuiCol_ScrollbarGrabActive] = V(pal.accent);
    c[ImGuiCol_CheckMark] = V(pal.accent); c[ImGuiCol_SliderGrab] = V(pal.accent); c[ImGuiCol_SliderGrabActive] = V(pal.accentHi);
    c[ImGuiCol_Button] = V(pal.surface); c[ImGuiCol_ButtonHovered] = V(pal.surfaceHi); c[ImGuiCol_ButtonActive] = V(IM_COL32(58, 66, 90, 255));
    c[ImGuiCol_Header] = V(IM_COL32(104, 136, 255, 60)); c[ImGuiCol_HeaderHovered] = V(IM_COL32(104, 136, 255, 40)); c[ImGuiCol_HeaderActive] = V(IM_COL32(104, 136, 255, 90));
    c[ImGuiCol_Separator] = V(pal.border); c[ImGuiCol_SeparatorHovered] = V(pal.accent); c[ImGuiCol_SeparatorActive] = V(pal.accent);
    c[ImGuiCol_ResizeGrip] = c[ImGuiCol_ResizeGripHovered] = c[ImGuiCol_ResizeGripActive] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Tab] = V(pal.surface); c[ImGuiCol_TabHovered] = V(pal.surfaceHi); c[ImGuiCol_TabSelected] = V(pal.accent);
    c[ImGuiCol_TextSelectedBg] = V(IM_COL32(104, 136, 255, 100)); c[ImGuiCol_NavCursor] = ImVec4(0, 0, 0, 0); c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.62f);
    c[ImGuiCol_PlotLines] = V(pal.accent); c[ImGuiCol_PlotHistogram] = V(pal.accent); c[ImGuiCol_DragDropTarget] = V(pal.accent);
    ImGui::GetStyle() = st;
}

void TextEllipsis(const char* text, float maxW, ImU32 col) {
    ImVec2 pos = ImGui::GetCursorScreenPos(); ImVec2 ts = ImGui::CalcTextSize(text, 0, true);
    float h = ImGui::GetTextLineHeight();
    ImGui::Dummy(ImVec2(ImMin(ts.x, maxW), h));
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), pos, ImVec2(pos.x + maxW, pos.y + h), pos.x + maxW, pos.x + maxW, text, ImGui::FindRenderedTextEnd(text), &ts);
    ImGui::PopStyleColor();
}
bool Button(const char* label, ImVec2 size, int style, bool enabled) {
    ImU32 bg = pal.surface, hov = pal.surfaceHi, act = IM_COL32(58, 66, 90, 255), text = pal.text;
    if (style == Btn_Primary) { bg = pal.accent; hov = pal.accentHi; act = IM_COL32(84, 112, 224, 255); text = IM_COL32(255, 255, 255, 255); }
    else if (style == Btn_Danger) { bg = IM_COL32(255, 96, 110, 40); hov = IM_COL32(255, 96, 110, 70); act = IM_COL32(255, 96, 110, 110); text = pal.danger; }
    else if (style == Btn_Ghost) { bg = IM_COL32(0, 0, 0, 0); hov = IM_COL32(255, 255, 255, 16); act = IM_COL32(255, 255, 255, 30); }
    ImGui::PushStyleColor(ImGuiCol_Button, bg); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov); ImGui::PushStyleColor(ImGuiCol_ButtonActive, act); ImGui::PushStyleColor(ImGuiCol_Text, text);
    if (!enabled) ImGui::BeginDisabled();
    bool r = ImGui::Button(label, size);
    if (!enabled) ImGui::EndDisabled();
    ImGui::PopStyleColor(4);
    return r;
}
bool IconButton(const char* id, const char* icon, float size, bool active, bool enabled) {
    if (size <= 0) size = D(40);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    if (!enabled) ImGui::BeginDisabled();
    bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
    bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList(); float al = ImGui::GetStyle().Alpha;
    ImVec2 b(pos.x + size, pos.y + size); float pad = D(3);
    if (active) dl->AddRectFilled(ImVec2(pos.x + pad, pos.y + pad), ImVec2(b.x - pad, b.y - pad), ImX::MulAlpha(pal.accent, al), D(9));
    else if (held) dl->AddRectFilled(ImVec2(pos.x + pad, pos.y + pad), ImVec2(b.x - pad, b.y - pad), IM_COL32(255, 255, 255, 34), D(9));
    else if (hov) dl->AddRectFilled(ImVec2(pos.x + pad, pos.y + pad), ImVec2(b.x - pad, b.y - pad), IM_COL32(255, 255, 255, 16), D(9));
    ImVec2 ts = ImGui::CalcTextSize(icon);
    dl->AddText(ImVec2(pos.x + (size - ts.x) * 0.5f, pos.y + (size - ts.y) * 0.5f), ImX::MulAlpha(active ? IM_COL32(255, 255, 255, 255) : pal.text, al), icon);
    if (!enabled) ImGui::EndDisabled();
    return pressed && enabled;
}
bool TabButton(const char* id, const char* icon, const char* label, bool selected, ImVec2 size) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(id, size);
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float t = ImX::Tween(ImGui::GetItemID(), selected ? 1.0f : 0.0f, 0.18f);
    ImU32 col = ImX::MixU32(hov ? pal.text : pal.muted, pal.accentHi, t);
    if (t > 0.01f) dl->AddRectFilled(ImVec2(pos.x + D(4), pos.y + D(4)), ImVec2(pos.x + size.x - D(4), pos.y + size.y - D(4)), ImX::MulAlpha(pal.accent, 0.16f * t), D(9));
    ImVec2 is = ImGui::CalcTextSize(icon);
    bool wide = label && *label && size.x > D(84);        // icon and label side by side
    if (wide) {
        ImVec2 ls = ImGui::CalcTextSize(label); float total = is.x + D(7) + ls.x, x = pos.x + (size.x - total) * 0.5f;
        dl->AddText(ImVec2(x, pos.y + (size.y - is.y) * 0.5f), col, icon); dl->AddText(ImVec2(x + is.x + D(7), pos.y + (size.y - ls.y) * 0.5f), col, label);
    } else if (label && *label && size.y > D(46)) {
        ImGui::PushFont(fontSmall); ImVec2 ls = ImGui::CalcTextSize(label); ImGui::PopFont();
        float total = is.y + D(2) + ls.y, y = pos.y + (size.y - total) * 0.5f;
        dl->AddText(ImVec2(pos.x + (size.x - is.x) * 0.5f, y), col, icon);
        dl->PushClipRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), true);
        dl->AddText(fontSmall, fontSmall->FontSize, ImVec2(pos.x + ImMax(D(1), (size.x - ls.x) * 0.5f), y + is.y + D(2)), col, label);
        dl->PopClipRect();
    } else dl->AddText(ImVec2(pos.x + (size.x - is.x) * 0.5f, pos.y + (size.y - is.y) * 0.5f), col, icon);
    return pressed;
}
bool Tile(const char* id, const char* icon, const char* label, ImVec2 size, bool enabled) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(id, size);
    bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 b(pos.x + size.x, pos.y + size.y);
    float a = enabled ? 1.0f : 0.38f;
    dl->AddRectFilled(pos, b, held ? IM_COL32(58, 66, 90, 255) : (hov ? pal.surfaceHi : pal.surface), D(10));
    ImVec2 is = ImGui::CalcTextSize(icon);
    dl->AddText(ImVec2(pos.x + D(12), pos.y + (size.y - is.y) * 0.5f), ImX::MulAlpha(pal.accentHi, a), icon);
    ImGui::PushStyleColor(ImGuiCol_Text, ImX::MulAlpha(pal.text, a));
    ImVec2 tp(pos.x + D(12) + ImMax(is.x, D(18)) + D(9), pos.y);
    ImVec2 ls = ImGui::CalcTextSize(label, 0, false, b.x - D(8) - tp.x);
    dl->PushClipRect(pos, b, true);
    dl->AddText(0, 0.0f, ImVec2(tp.x, pos.y + ImMax(D(2), (size.y - ls.y) * 0.5f)), ImGui::GetColorU32(ImGuiCol_Text), label, 0, b.x - D(8) - tp.x);
    dl->PopClipRect();
    ImGui::PopStyleColor();
    return pressed;
}
bool Section(const char* label, bool defaultOpen) {
    ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(255, 255, 255, 10)); ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(255, 255, 255, 18)); ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(255, 255, 255, 28));
    ImGui::PushStyleColor(ImGuiCol_Text, pal.accentHi);
    bool open = ImGui::CollapsingHeader(label, defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0);
    ImGui::PopStyleColor(4);
    return open;
}
void RowLabel(const char* label, float controlW) {
    float avail = ImGui::GetContentRegionAvail().x, startX = ImGui::GetCursorPosX();
    if (controlW <= 0) controlW = ImClamp(avail * 0.46f, D(150), D(260));
    if (controlW > avail * 0.7f) controlW = avail * 0.7f;
    float lw = avail - controlW;
    ImGui::BeginGroup();
    float fh = ImGui::GetFrameHeight(), th = ImGui::CalcTextSize(label, 0, false, lw - D(8)).y;
    if (th < fh) ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (fh - th) * 0.5f);
    ImGui::PushTextWrapPos(startX + lw - D(8)); ImGui::TextUnformatted(label); ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    ImGui::SameLine(startX + lw);
    ImGui::SetNextItemWidth(controlW);
}
void Hint(const char* text) { ImGui::PushStyleColor(ImGuiCol_Text, pal.muted); ImGui::PushFont(fontSmall); ImGui::TextWrapped("%s", text); ImGui::PopFont(); ImGui::PopStyleColor(); }
void Heading(const char* text) { ImGui::PushStyleColor(ImGuiCol_Text, pal.muted); ImGui::PushFont(fontSmall); ImGui::TextUnformatted(text); ImGui::PopFont(); ImGui::PopStyleColor(); }
bool Toggle(const char* id, bool* v) {
    float w = ImGui::CalcItemWidth(); ImX::ToggleStyle st; st.height = D(26); st.width = D(46); st.colOn = pal.accent; st.colOff = pal.surfaceHi;
    float fh = ImGui::GetFrameHeight();
    ImVec2 cur = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(cur.x + ImMax(0.0f, w - st.width), cur.y + (fh - st.height) * 0.5f));
    bool r = ImX::Toggle(id, v, st);
    ImGui::SetCursorPos(ImVec2(cur.x, cur.y)); ImGui::Dummy(ImVec2(w, fh));
    return r;
}
// [-] [ value: tap to type, drag sideways to scrub ] [+]
static bool NumberEx(const char* id, double* v, bool isInt, double mn, double mx, double step) {
    ImGuiWindow* window = ImGui::GetCurrentWindow(); if (window->SkipItems) return false;
    ImGuiContext& g = *ImGui::GetCurrentContext(); const ImGuiStyle& style = g.Style;
    static ImGuiID editId = 0, scrubId = 0; static double scrubStart = 0; static bool scrubbing = false;
    float w = ImGui::CalcItemWidth(), h = ImGui::GetFrameHeight(), bw = h * 0.86f, gap = D(2);
    float fw = w - (bw + gap) * 2; if (fw < D(40)) fw = D(40);
    bool bounded = mn < mx; if (step <= 0) step = isInt ? 1 : 0.1;
    ImGui::PushID(id);
    ImGuiID fid = window->GetID("##f");
    ImVec2 pos = window->DC.CursorPos; bool changed = false; double nv = *v;
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, style.FramePadding.y));
    if (ImGui::Button(ICON_MINUS "##m", ImVec2(bw, h))) { nv = *v - step; changed = true; }
    ImGui::PopStyleVar(); ImGui::PopItemFlag();
    ImGui::SameLine(0, gap);
    ImRect bb(window->DC.CursorPos, ImVec2(window->DC.CursorPos.x + fw, window->DC.CursorPos.y + h));
    bool editing = ImGui::TempInputIsActive(fid) || editId == fid;
    if (editing) {
        if (editId == fid) editId = 0;
        ImGui::ItemSize(bb, style.FramePadding.y);
        if (ImGui::ItemAdd(bb, fid, 0, ImGuiItemFlags_Inputable)) {
            if (isInt) { int iv = (int)*v; if (ImGui::TempInputScalar(bb, fid, "##t", ImGuiDataType_S32, &iv, "%d")) { nv = iv; changed = true; } }
            else { float fv = (float)*v; if (ImGui::TempInputScalar(bb, fid, "##t", ImGuiDataType_Float, &fv, "%.4g")) { nv = fv; changed = true; } }
            if (ImGui::TempInputIsActive(fid)) { kbdWant = 2; if (scrollToActive > 0) ImGui::SetScrollHereY(0.3f); }
        }
    } else {
        ImGui::ItemSize(bb, style.FramePadding.y);
        if (ImGui::ItemAdd(bb, fid)) {
            bool hov, held; bool pressed = ImGui::ButtonBehavior(bb, fid, &hov, &held, ImGuiButtonFlags_PressedOnClickRelease);
            if (held) {
                ImVec2 d = ImGui::GetMouseDragDelta(0, 0.0f);
                if (!(scrubbing && scrubId == fid) && fabsf(d.x) > D(7) && fabsf(d.x) > fabsf(d.y)) { scrubbing = true; scrubId = fid; scrubStart = *v; ImGui::ResetMouseDragDelta(0); d = ImVec2(0, 0); }
                if (scrubbing && scrubId == fid) {
                    double per = bounded ? (mx - mn) / (double)(fw * 2.2f) : step * 0.12 / (double)dp;
                    double raw = scrubStart + (double)d.x * per;
                    raw = floor(raw / step + 0.5) * step;
                    if (raw != *v) { nv = raw; changed = true; }
                }
            } else if (scrubId == fid) {
                if (!pressed) { scrubbing = false; scrubId = 0; }
            }
            if (pressed) { if (scrubbing && scrubId == fid) { scrubbing = false; scrubId = 0; } else editId = fid; }
            ImDrawList* dl = window->DrawList;
            dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(held ? ImGuiCol_FrameBgActive : (hov ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg)), style.FrameRounding);
            if (bounded) { float f = ImSaturate((float)((*v - mn) / (mx - mn))); if (f > 0.001f) { dl->PushClipRect(bb.Min, ImVec2(bb.Min.x + fw * f, bb.Max.y), true); dl->AddRectFilled(bb.Min, bb.Max, ImX::MulAlpha(pal.accent, 0.30f * style.Alpha), style.FrameRounding); dl->PopClipRect(); } }
            char buf[48]; if (isInt) snprintf(buf, sizeof(buf), "%d", (int)*v); else { snprintf(buf, sizeof(buf), "%.3f", *v); char* e = buf + strlen(buf) - 1; while (e > buf && *e == '0') *e-- = 0; if (*e == '.') *e = 0; }
            ImGui::RenderTextClipped(bb.Min, bb.Max, buf, 0, 0, ImVec2(0.5f, 0.5f));
        }
    }
    ImGui::SameLine(0, gap);
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, style.FramePadding.y));
    if (ImGui::Button(ICON_PLUS "##p", ImVec2(bw, h))) { nv = *v + step; changed = true; }
    ImGui::PopStyleVar(); ImGui::PopItemFlag();
    ImGui::PopID();
    (void)pos;
    if (changed) {
        if (isInt) nv = floor(nv + 0.5); else nv = floor(nv * 10000.0 + 0.5) / 10000.0;
        if (bounded) nv = nv < mn ? mn : (nv > mx ? mx : nv);
        if (nv == *v) return false;
        *v = nv;
    }
    return changed;
}
bool NumberF(const char* id, float* v, float mn, float mx, float step) { double d = *v; if (!NumberEx(id, &d, false, mn, mx, step)) return false; *v = (float)d; return true; }
bool NumberI(const char* id, int* v, int mn, int mx) { double d = *v; if (!NumberEx(id, &d, true, mn, mx, 1)) return false; *v = (int)d; return true; }

static void SplitOpts(const char* opts, std::vector<std::string>& out) {
    out.clear(); const char* s = opts ? opts : "";
    for (;;) { const char* e = strchr(s, '|'); if (!e) { out.push_back(s); break; } out.push_back(std::string(s, (size_t)(e - s))); s = e + 1; }
}
bool Combo(const char* id, int* v, const char* opts) {
    std::vector<std::string> o; SplitOpts(opts, o);
    int cur = *v < 0 || *v >= (int)o.size() ? -1 : *v; bool changed = false;
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, D(330)));
    if (ImGui::BeginCombo(id, cur < 0 ? "" : o[(size_t)cur].c_str(), ImGuiComboFlags_HeightLargest)) {
        for (int i = 0; i < (int)o.size(); i++) {
            ImGui::PushID(i);
            if (ImGui::Selectable(o[(size_t)i].c_str(), i == cur, 0, ImVec2(0, D(40)))) { *v = i; changed = true; }
            if (i == cur && ImGui::IsWindowAppearing()) ImGui::SetScrollHereY(0.5f);
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}
bool Segmented(const char* id, int* v, const char* opts) {
    std::vector<std::string> o; SplitOpts(opts, o); std::vector<const char*> p; for (size_t i = 0; i < o.size(); i++) p.push_back(o[i].c_str());
    return ImX::Segmented(id, v, p.data(), (int)p.size(), ImVec2(ImGui::CalcItemWidth(), ImGui::GetFrameHeight()), pal.accent);
}
static int StrCallback(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag == ImGuiInputTextFlags_CallbackResize) { std::string* s = (std::string*)d->UserData; s->resize((size_t)d->BufTextLen); d->Buf = (char*)s->c_str(); }
    return 0;
}
bool InputStr(const char* id, std::string* s, const char* hint, ImGuiInputTextFlags flags) {
    bool r = ImGui::InputTextWithHint(id, hint ? hint : "", (char*)s->c_str(), s->capacity() + 1, flags | ImGuiInputTextFlags_CallbackResize, StrCallback, s);
    if (ImGui::IsItemActive()) { kbdWant = ImMax(kbdWant, 1); if (scrollToActive > 0) ImGui::SetScrollHereY(0.3f); }
    return r;
}
bool InputLines(const char* id, std::string* s, ImVec2 size, bool mono) {
    if (mono) ImGui::PushFont(fontMono);
    bool r = ImGui::InputTextMultiline(id, (char*)s->c_str(), s->capacity() + 1, size, ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_AllowTabInput, StrCallback, s);
    if (mono) ImGui::PopFont();
    if (ImGui::IsItemActive()) kbdWant = ImMax(kbdWant, 1);
    return r;
}
void Swatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float rounding) {
    if ((col >> IM_COL32_A_SHIFT) < 255) {
        dl->AddRectFilled(a, b, IM_COL32(200, 200, 200, 255), rounding);
        dl->PushClipRect(a, b, true); float s = D(6);
        for (int y = 0; a.y + (float)y * s < b.y; y++) for (int x = y & 1; a.x + (float)x * s < b.x; x += 2) dl->AddRectFilled(ImVec2(a.x + (float)x * s, a.y + (float)y * s), ImVec2(a.x + (float)x * s + s, a.y + (float)y * s + s), IM_COL32(120, 120, 120, 255));
        dl->PopClipRect();
    }
    dl->AddRectFilled(a, b, col, rounding); dl->AddRect(a, b, IM_COL32(255, 255, 255, 40), rounding);
}
bool ColorField(const char* id, float col[4], bool* present) {
    ImGui::PushID(id);
    float w = ImGui::CalcItemWidth(), h = ImGui::GetFrameHeight(); bool changed = false; bool has = !present || *present;
    ImVec2 pos = ImGui::GetCursorScreenPos(); float clearW = (present && has) ? h * 0.86f + D(2) : 0.0f;
    if (ImGui::InvisibleButton("##sw", ImVec2(w - clearW, h))) ImGui::OpenPopup("##pick");
    ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 b(pos.x + w - clearW, pos.y + h);
    dl->AddRectFilled(pos, b, ImGui::GetColorU32(ImGui::IsItemHovered() ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);
    float sw = h - D(12);
    if (has) {
        Swatch(dl, ImVec2(pos.x + D(6), pos.y + D(6)), ImVec2(pos.x + D(6) + sw * 1.5f, pos.y + D(6) + sw), ImGui::ColorConvertFloat4ToU32(ImVec4(col[0], col[1], col[2], col[3])), D(5));
        char hex[16]; snprintf(hex, sizeof(hex), "%02X%02X%02X", (int)(col[0] * 255 + 0.5f), (int)(col[1] * 255 + 0.5f), (int)(col[2] * 255 + 0.5f));
        dl->PushClipRect(pos, b, true); dl->AddText(fontSmall, fontSmall->FontSize, ImVec2(pos.x + D(12) + sw * 1.5f, pos.y + (h - fontSmall->FontSize) * 0.5f), pal.muted, hex); dl->PopClipRect();
    } else {
        const char* t = TR("auto", "авто"); ImVec2 ts = ImGui::CalcTextSize(t);
        dl->AddText(ImVec2(pos.x + D(10), pos.y + (h - ts.y) * 0.5f), pal.muted, t);
    }
    if (present && has) {
        ImGui::SameLine(0, D(2)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, ImGui::GetStyle().FramePadding.y));
        if (ImGui::Button(ICON_XMARK "##clr", ImVec2(h * 0.86f, h))) { *present = false; changed = true; }
        ImGui::PopStyleVar();
    }
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float pw = ImMin(D(300), ImMin(ds.x - D(40), ds.y - D(150))); if (pw < D(150)) pw = D(150);
    ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(ds.x - D(16), ds.y - D(16)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(14), D(14)));
    if (ImGui::BeginPopup("##pick")) {
        if (present && !*present) { *present = true; changed = true; }
        ImGui::SetNextItemWidth(pw);
        if (ImGui::ColorPicker4("##p", col, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoSmallPreview | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_PickerHueBar)) changed = true;
        if (ImGui::IsItemActive()) ImX::TouchScrollLock();
        static const ImU32 quick[] = { 0xffffffff, 0xff000000, 0xff6e60ff, 0xff4676f5, 0xff46b4f5, 0xff8ccc4a, 0xffeed322, 0xffff8868, 0xfff755a8, 0xffff5cd0, 0xff3c2d1e, 0xff808080 };
        float cell = (pw - D(4) * 11) / 12.0f;
        for (int i = 0; i < 12; i++) {
            ImGui::PushID(i); if (i) ImGui::SameLine(0, D(4));
            ImVec2 p = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##q", ImVec2(cell, cell))) { ImVec4 c = ImGui::ColorConvertU32ToFloat4(quick[i]); col[0] = c.x; col[1] = c.y; col[2] = c.z; changed = true; }
            Swatch(ImGui::GetWindowDrawList(), p, ImVec2(p.x + cell, p.y + cell), quick[i], D(5));
            ImGui::PopID();
        }
        static std::string hex; static ImGuiID hexOwner = 0; ImGuiID me = ImGui::GetID("##hex");
        if (hexOwner != me || !ImGui::IsItemActive()) { char buf[16]; snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", (int)(col[0] * 255 + 0.5f), (int)(col[1] * 255 + 0.5f), (int)(col[2] * 255 + 0.5f), (int)(col[3] * 255 + 0.5f)); if (ImGui::GetActiveID() != me) { hex = buf; hexOwner = me; } }
        ImGui::SetNextItemWidth(pw - D(96));
        if (InputStr("##hex", &hex, "#RRGGBBAA", ImGuiInputTextFlags_CharsNoBlank)) {
            const char* s = hex.c_str(); if (*s == '#') s++; size_t n = strlen(s); bool ok = n == 6 || n == 8;
            for (size_t i = 0; i < n && ok; i++) if (!isxdigit((unsigned char)s[i])) ok = false;
            if (ok) { unsigned long x = strtoul(s, 0, 16); if (n == 6) x = (x << 8) | 0xff; col[0] = (float)((x >> 24) & 255) / 255.0f; col[1] = (float)((x >> 16) & 255) / 255.0f; col[2] = (float)((x >> 8) & 255) / 255.0f; col[3] = (float)(x & 255) / 255.0f; changed = true; }
        }
        ImGui::SameLine();
        if (Button(TR("Done", "Готово"), ImVec2(D(88), 0), Btn_Primary)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return changed;
}
bool BeginSheet(const char* title, bool* open, ImVec2 size) {
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    if (size.x > ds.x - D(16)) size.x = ds.x - D(16);
    if (size.y > ds.y - D(16)) size.y = ds.y - D(16);
    if (*open && !ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
    ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f)); ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, D(16)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(D(14), D(10)));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, pal.panel);
    bool vis = ImGui::BeginPopupModal(title, 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor(); ImGui::PopStyleVar(2);
    if (!vis) return false;
    if (!*open) { ImGui::CloseCurrentPopup(); ImGui::EndPopup(); return false; }
    const char* shown = title; ImVec2 ts = ImGui::CalcTextSize(shown, 0, true);
    float bh = D(40); ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + D(2), p.y + (bh - ts.y) * 0.5f), pal.text, shown, ImGui::FindRenderedTextEnd(shown));
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - D(14) - bh);
    if (IconButton("##close", ICON_XMARK, bh)) *open = false;
    ImVec2 q = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(ImGui::GetWindowPos().x, q.y - D(2)), ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(), q.y - D(2)), pal.border);
    ImGui::BeginChild("##sheet", ImVec2(0, 0), false);
    return true;
}
void EndSheet() { ImGui::EndChild(); ImGui::EndPopup(); }
void Toast(const char* text, int kind) { ImX::Notify(text, kind, kind == 3 ? 4.5f : 2.6f); }

} // namespace UI
