// imx.h - ImForge runtime helpers for Dear ImGui: easing, tweens, vertex transforms,
// glow/shadow/gradients, window effects and a set of animated widgets.
// Header-only, C++11. Uses the public ImGui API plus two fields of imgui_internal.h.
// Tested with Dear ImGui 1.89 - 1.92. License: MIT.
#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

namespace ImX {

// ------------------------------------------------------------------ helpers
inline float Sat(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float Mix(float a, float b, float t) { return a + (b - a) * t; }
inline ImVec4 MixCol(const ImVec4& a, const ImVec4& b, float t) { return ImVec4(Mix(a.x, b.x, t), Mix(a.y, b.y, t), Mix(a.z, b.z, t), Mix(a.w, b.w, t)); }
inline ImU32 MixU32(ImU32 a, ImU32 b, float t) {
    return ImGui::ColorConvertFloat4ToU32(MixCol(ImGui::ColorConvertU32ToFloat4(a), ImGui::ColorConvertU32ToFloat4(b), t));
}
inline ImU32 MulAlpha(ImU32 c, float a) {
    ImU32 al = (ImU32)((float)((c >> IM_COL32_A_SHIFT) & 0xFF) * Sat(a) + 0.5f);
    return (c & ~IM_COL32_A_MASK) | (al << IM_COL32_A_SHIFT);
}
inline ImU32 U32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }
inline ImU32 StyleCol(ImGuiCol idx, float alpha_mul = 1.0f) { return ImGui::GetColorU32(idx, alpha_mul); }
inline ImGuiID Hash(const char* s, ImGuiID seed = 0) {
    ImU32 h = 2166136261u ^ seed;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h ? h : 1;
}
inline ImGuiID HashInt(ImGuiID a, ImGuiID b) { ImU32 h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2)); return h ? h : 1; }
inline const char* LabelEnd(const char* label) { const char* p = strstr(label, "##"); return p ? p : label + strlen(label); }
inline float Rounding(float r) { return r < 0.0f ? ImGui::GetStyle().FrameRounding : r; }

// ------------------------------------------------------------------ easing
enum EaseType {
    Ease_Linear = 0, Ease_InQuad, Ease_OutQuad, Ease_InOutQuad, Ease_InCubic, Ease_OutCubic, Ease_InOutCubic,
    Ease_InQuart, Ease_OutQuart, Ease_InOutQuart, Ease_InExpo, Ease_OutExpo, Ease_InOutExpo,
    Ease_InBack, Ease_OutBack, Ease_InOutBack, Ease_OutElastic, Ease_OutBounce,
    Ease_InSine, Ease_OutSine, Ease_InOutSine, Ease_InCirc, Ease_OutCirc, Ease_InOutCirc,
    Ease_Bezier, Ease_Spring, Ease_COUNT
};
struct Ease {
    int type; float p[4];   // Bezier: x1,y1,x2,y2. Spring: p[0] = oscillations, p[1] = damping.
    Ease(int t = Ease_OutCubic, float a = 0.25f, float b = 0.1f, float c = 0.25f, float d = 1.0f) : type(t) { p[0] = a; p[1] = b; p[2] = c; p[3] = d; }
};
inline const char* const* EaseNames() {
    static const char* const n[Ease_COUNT] = { "linear", "inQuad", "outQuad", "inOutQuad", "inCubic", "outCubic", "inOutCubic",
        "inQuart", "outQuart", "inOutQuart", "inExpo", "outExpo", "inOutExpo", "inBack", "outBack", "inOutBack", "outElastic", "outBounce",
        "inSine", "outSine", "inOutSine", "inCirc", "outCirc", "inOutCirc", "bezier", "spring" };
    return n;
}
inline int EaseTypeFromName(const char* name) {
    for (int i = 0; i < Ease_COUNT; i++) if (strcmp(EaseNames()[i], name) == 0) return i;
    return Ease_OutCubic;
}
inline float BezierY(float x1, float y1, float x2, float y2, float x) {
    // Solve bezier_x(t) = x with Newton, fall back to bisection.
    float t = x;
    for (int i = 0; i < 8; i++) {
        float mt = 1.0f - t;
        float bx = 3 * mt * mt * t * x1 + 3 * mt * t * t * x2 + t * t * t - x;
        float dx = 3 * mt * mt * x1 + 6 * mt * t * (x2 - x1) + 3 * t * t * (1 - x2);
        if (fabsf(bx) < 1e-5f) break;
        if (fabsf(dx) < 1e-6f) break;
        t -= bx / dx;
    }
    if (t < 0.0f || t > 1.0f) {
        float lo = 0, hi = 1; t = x;
        for (int i = 0; i < 24; i++) {
            float mt = 1.0f - t;
            float bx = 3 * mt * mt * t * x1 + 3 * mt * t * t * x2 + t * t * t;
            if (bx < x) lo = t; else hi = t;
            t = (lo + hi) * 0.5f;
        }
    }
    float mt = 1.0f - t;
    return 3 * mt * mt * t * y1 + 3 * mt * t * t * y2 + t * t * t;
}
inline float Eval(const Ease& e, float t) {
    const float PI = 3.14159265358979f;
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float u = 1.0f - t;
    switch (e.type) {
    case Ease_Linear: return t;
    case Ease_InQuad: return t * t;
    case Ease_OutQuad: return 1 - u * u;
    case Ease_InOutQuad: return t < 0.5f ? 2 * t * t : 1 - 2 * u * u;
    case Ease_InCubic: return t * t * t;
    case Ease_OutCubic: return 1 - u * u * u;
    case Ease_InOutCubic: return t < 0.5f ? 4 * t * t * t : 1 - 4 * u * u * u;
    case Ease_InQuart: return t * t * t * t;
    case Ease_OutQuart: return 1 - u * u * u * u;
    case Ease_InOutQuart: return t < 0.5f ? 8 * t * t * t * t : 1 - 8 * u * u * u * u;
    case Ease_InExpo: return powf(2.0f, 10 * t - 10);
    case Ease_OutExpo: return 1 - powf(2.0f, -10 * t);
    case Ease_InOutExpo: return t < 0.5f ? powf(2.0f, 20 * t - 10) * 0.5f : (2 - powf(2.0f, -20 * t + 10)) * 0.5f;
    case Ease_InBack: { const float c1 = 1.70158f, c3 = c1 + 1; return c3 * t * t * t - c1 * t * t; }
    case Ease_OutBack: { const float c1 = 1.70158f, c3 = c1 + 1; return 1 + c3 * (-u) * u * u + c1 * u * u; }
    case Ease_InOutBack: { const float c2 = 1.70158f * 1.525f;
        return t < 0.5f ? (4 * t * t * ((c2 + 1) * 2 * t - c2)) * 0.5f : ((2 * t - 2) * (2 * t - 2) * ((c2 + 1) * (t * 2 - 2) + c2) + 2) * 0.5f; }
    case Ease_OutElastic: return powf(2.0f, -10 * t) * sinf((t * 10 - 0.75f) * (2 * PI / 3)) + 1;
    case Ease_OutBounce: { const float n1 = 7.5625f, d1 = 2.75f; float x = t;
        if (x < 1 / d1) return n1 * x * x;
        if (x < 2 / d1) { x -= 1.5f / d1; return n1 * x * x + 0.75f; }
        if (x < 2.5f / d1) { x -= 2.25f / d1; return n1 * x * x + 0.9375f; }
        x -= 2.625f / d1; return n1 * x * x + 0.984375f; }
    case Ease_InSine: return 1 - cosf(t * PI * 0.5f);
    case Ease_OutSine: return sinf(t * PI * 0.5f);
    case Ease_InOutSine: return -(cosf(PI * t) - 1) * 0.5f;
    case Ease_InCirc: return 1 - sqrtf(1 - t * t);
    case Ease_OutCirc: return sqrtf(1 - u * u);
    case Ease_InOutCirc: return t < 0.5f ? (1 - sqrtf(1 - 4 * t * t)) * 0.5f : (sqrtf(1 - (2 * t - 2) * (2 * t - 2)) + 1) * 0.5f;
    case Ease_Bezier: return BezierY(e.p[0], e.p[1], e.p[2], e.p[3], t);
    case Ease_Spring: { float osc = e.p[0] <= 0 ? 1.5f : e.p[0]; float damp = e.p[1] <= 0 ? 6.0f : e.p[1];
        return 1 - expf(-damp * t) * cosf(osc * 2 * PI * t) * (1 - t * t * t); }
    }
    return t;
}

// ------------------------------------------------------------------ state
struct AnimState { float from, to, value; double start; int lastFrame; bool init; AnimState() : from(0), to(0), value(0), start(0), lastFrame(-10), init(false) {} };
struct XformRec { ImDrawList* dl; int vtx; };
struct ItemFx;
struct WindowFx;
struct Toast { char text[160]; int kind; double start; float dur; };
struct ParticleSet { ImGuiID id; ImVector<ImVec4> p; };
struct Context;
inline Context& Ctx();

inline AnimState* GetState(ImGuiID id);

// Tween towards `target`. Restarts (from the current value) whenever the target changes.
inline float Tween(ImGuiID id, float target, float duration, const Ease& ease = Ease(), float start_value = FLT_MAX) {
    AnimState* s = GetState(id);
    double now = ImGui::GetTime();
    if (!s->init) { s->init = true; s->from = s->value = (start_value == FLT_MAX ? target : start_value); s->to = s->from; s->start = now; }
    if (s->to != target) { s->from = s->value; s->to = target; s->start = now; }
    float t = duration <= 0.0f ? 1.0f : Sat((float)((now - s->start) / duration));
    s->value = s->from + (s->to - s->from) * Eval(ease, t);
    return s->value;
}
inline float TweenPeek(ImGuiID id, float def = 0.0f) { AnimState* s = GetState(id); return s->init ? s->value : def; }
// Seconds since `id` (re)appeared: restarts when it was not called on the previous frame.
inline float Appear(ImGuiID id) {
    AnimState* s = GetState(id);
    int f = ImGui::GetFrameCount();
    if (s->lastFrame < f - 1) s->start = ImGui::GetTime();
    s->lastFrame = f;
    return (float)(ImGui::GetTime() - s->start);
}
inline void Restart(ImGuiID id) { AnimState* s = GetState(id); s->lastFrame = -10; s->init = false; }

// ------------------------------------------------------------------ vertex transforms
inline void TransformVerts(ImDrawList* dl, int v0, int v1, ImVec2 pivot, float scale, float rot, ImVec2 off, float alpha) {
    if (v1 <= v0) return;
    float cs = cosf(rot), sn = sinf(rot);
    bool geo = scale != 1.0f || rot != 0.0f || off.x != 0.0f || off.y != 0.0f;
    ImDrawVert* v = dl->VtxBuffer.Data + v0;
    for (int i = v0; i < v1; i++, v++) {
        if (geo) {
            float x = (v->pos.x - pivot.x) * scale, y = (v->pos.y - pivot.y) * scale;
            v->pos.x = pivot.x + x * cs - y * sn + off.x;
            v->pos.y = pivot.y + x * sn + y * cs + off.y;
        }
        if (alpha < 1.0f) v->col = MulAlpha(v->col, alpha);
    }
}
inline bool VertsBounds(ImDrawList* dl, int v0, int v1, ImVec2* mn, ImVec2* mx) {
    if (v1 <= v0) return false;
    ImVec2 a(FLT_MAX, FLT_MAX), b(-FLT_MAX, -FLT_MAX);
    for (int i = v0; i < v1; i++) { const ImVec2& p = dl->VtxBuffer.Data[i].pos; if (p.x < a.x) a.x = p.x; if (p.y < a.y) a.y = p.y; if (p.x > b.x) b.x = p.x; if (p.y > b.y) b.y = p.y; }
    *mn = a; *mx = b; return true;
}
inline void BeginXform();
// Scales / rotates / offsets / fades everything drawn in the current window since BeginXform().
inline void EndXform(float scale, float rot_rad, ImVec2 offset, float alpha, const ImVec2* pivot = NULL);

// Linear gradient over existing vertices (keeps anti-aliasing: multiplies by the vertex alpha).
inline void ShadeVerts(ImDrawList* dl, int v0, int v1, ImVec2 p0, ImVec2 p1, ImU32 c0, ImU32 c1) {
    ImVec2 d(p1.x - p0.x, p1.y - p0.y);
    float len2 = d.x * d.x + d.y * d.y; float inv = len2 > 0.0f ? 1.0f / len2 : 0.0f;
    ImVec4 a = ImGui::ColorConvertU32ToFloat4(c0), b = ImGui::ColorConvertU32ToFloat4(c1);
    for (int i = v0; i < v1; i++) {
        ImDrawVert& v = dl->VtxBuffer.Data[i];
        float t = Sat(((v.pos.x - p0.x) * d.x + (v.pos.y - p0.y) * d.y) * inv);
        ImVec4 c = MixCol(a, b, t);
        c.w *= (float)((v.col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
        v.col = ImGui::ColorConvertFloat4ToU32(c);
    }
}
inline void GradientAxis(ImVec2 a, ImVec2 b, float angle_deg, ImVec2* p0, ImVec2* p1) {
    float r = angle_deg * 3.14159265f / 180.0f; float dx = cosf(r), dy = sinf(r);
    ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    float half = fabsf(dx) * (b.x - a.x) * 0.5f + fabsf(dy) * (b.y - a.y) * 0.5f;
    *p0 = ImVec2(c.x - dx * half, c.y - dy * half); *p1 = ImVec2(c.x + dx * half, c.y + dy * half);
}
inline void GradientRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c0, ImU32 c1, float angle_deg = 0.0f, float rounding = 0.0f, ImDrawFlags flags = 0) {
    int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(a, b, IM_COL32_WHITE, rounding, flags);
    ImVec2 p0, p1; GradientAxis(a, b, angle_deg, &p0, &p1);
    ShadeVerts(dl, v0, dl->VtxBuffer.Size, p0, p1, c0, c1);
}
inline void GradientBorder(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c0, ImU32 c1, float angle_deg, float rounding, float thickness) {
    int v0 = dl->VtxBuffer.Size;
    dl->AddRect(a, b, IM_COL32_WHITE, rounding, 0, thickness);
    ImVec2 p0, p1; GradientAxis(a, b, angle_deg, &p0, &p1);
    ShadeVerts(dl, v0, dl->VtxBuffer.Size, p0, p1, c0, c1);
}
// Soft glow / shadow around a rounded rectangle (layered rings, no textures needed).
inline void Glow(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float size, float rounding = 0.0f, ImVec2 offset = ImVec2(0, 0), bool fill = false) {
    if (size <= 0.0f || (col & IM_COL32_A_MASK) == 0) return;
    a.x += offset.x; a.y += offset.y; b.x += offset.x; b.y += offset.y;
    int steps = (int)(size / 1.5f); if (steps < 4) steps = 4; if (steps > 20) steps = 20;
    float th = size / (float)steps;
    if (fill) dl->AddRectFilled(a, b, col, rounding);
    for (int i = 0; i < steps; i++) {
        float t = ((float)i + 0.5f) / (float)steps;
        float e = size * t;
        float k = (1.0f - t); k = k * k;
        dl->AddRect(ImVec2(a.x - e, a.y - e), ImVec2(b.x + e, b.y + e), MulAlpha(col, k), rounding + e, 0, th + 1.0f);
    }
}
inline ImU32 Rainbow(float phase, float sat = 0.8f, float val = 1.0f, float alpha = 1.0f) {
    float h = phase - floorf(phase); float r, g, b; ImGui::ColorConvertHSVtoRGB(h, sat, val, r, g, b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, alpha));
}

// ------------------------------------------------------------------ item effects
enum ItemKind { Kind_None = 0, Kind_Button, Kind_Frame, Kind_Header };
enum AppearType { Appear_None = 0, Appear_Fade, Appear_Scale, Appear_SlideUp, Appear_SlideDown, Appear_SlideLeft, Appear_SlideRight };
enum LoopType { Loop_None = 0, Loop_Pulse, Loop_Breathe, Loop_Float, Loop_Shake, Loop_Spin };
struct ItemFx {
    bool  smooth;        // smooth hover / active colour transitions
    float hoverDur; Ease hoverEase;
    float hoverScale, pressScale;
    bool  glow; bool glowHoverOnly; ImU32 glowCol; float glowSize;
    int   appear; float appearDur, appearDelay, appearDist; Ease appearEase;
    int   loop; float loopSpeed, loopAmount;
    ItemFx() : smooth(true), hoverDur(0.15f), hoverScale(1.0f), pressScale(1.0f), glow(false), glowHoverOnly(false), glowCol(IM_COL32(80, 140, 255, 160)), glowSize(14.0f),
        appear(0), appearDur(0.35f), appearDelay(0.0f), appearDist(18.0f), loop(0), loopSpeed(1.0f), loopAmount(0.5f) {}
};
struct ItemFxRec { ImGuiID id; ItemFx fx; int colors; };
inline void BeginItemFx(const char* str_id, int kind, const ItemFx& fx);
inline void EndItemFx();

// ------------------------------------------------------------------ window effects
struct WindowFx {
    int   openAnim; float openDur, openDist; Ease openEase;      // AppearType
    bool  shadow; ImU32 shadowCol; float shadowSize; ImVec2 shadowOffset;
    bool  grad; ImU32 gradA, gradB; float gradAngle, gradSpeed;
    bool  border; ImU32 borderA, borderB; float borderThickness, borderSpeed;
    bool  particles; int pCount; ImU32 pCol; float pSpeed, pSize; bool pLinks; float pLinkDist;
    bool  topLine; ImU32 topA, topB; float topHeight;
    WindowFx() : openAnim(0), openDur(0.25f), openDist(40.0f), shadow(false), shadowCol(IM_COL32(0, 0, 0, 140)), shadowSize(24.0f), shadowOffset(0, 6),
        grad(false), gradA(IM_COL32(30, 30, 60, 255)), gradB(IM_COL32(15, 15, 25, 255)), gradAngle(90.0f), gradSpeed(0.0f),
        border(false), borderA(IM_COL32(90, 130, 255, 255)), borderB(IM_COL32(200, 80, 255, 255)), borderThickness(1.5f), borderSpeed(60.0f),
        particles(false), pCount(40), pCol(IM_COL32(255, 255, 255, 90)), pSpeed(18.0f), pSize(1.8f), pLinks(true), pLinkDist(80.0f),
        topLine(false), topA(IM_COL32(90, 130, 255, 255)), topB(IM_COL32(200, 80, 255, 255)), topHeight(2.0f) {}
};
struct WindowRec { bool began; float p; WindowFx fx; ImGuiWindowFlags flags; };
struct NavStyle {
    int kind;            // 0 pill, 1 indicator bar, 2 filled accent
    ImU32 accent;        // 0 = style ButtonActive/CheckMark
    float rounding, dur, itemHeight; Ease ease;
    NavStyle() : kind(0), accent(0), rounding(-1.0f), dur(0.22f), itemHeight(0.0f) {}
};
struct NavRec { ImGuiID id; bool vertical; NavStyle st; int count; float size; };

struct TouchState {
    bool tracking, scrolling, swallow; int axis; ImVec2 start, last, vel; ImGuiWindow* target; ImGuiWindow* inertia; ImGuiID lockId; ImGuiStorage xwin;
    TouchState() : tracking(false), scrolling(false), swallow(false), axis(1), target(NULL), inertia(NULL), lockId(0) {}
};
struct Context {
    ImGuiStorage map; ImVector<AnimState> pool;
    ImVector<XformRec> xstack; ImVector<ItemFxRec> istack; ImVector<WindowRec> wstack; ImVector<NavRec> nstack;
    ImVector<Toast> toasts; ImVector<ParticleSet*> particles;
    ImGuiStorage rects;  // last frame item rects (4 floats per id)
    TouchState touch;
};
// One Context per ImGui context. With several ImGui contexts, call SetContext() whenever you switch between them.
inline Context*& ContextPtr() { static Context* p = NULL; return p; }
inline void SetContext(Context* c) { ContextPtr() = c; }
inline Context& Ctx() { static Context def; Context* p = ContextPtr(); return p ? *p : def; }
inline AnimState* GetState(ImGuiID id) {
    Context& c = Ctx();
    int idx = c.map.GetInt(id, -1);
    if (idx < 0) { idx = c.pool.Size; c.pool.push_back(AnimState()); c.map.SetInt(id, idx); }
    return &c.pool.Data[idx];
}
inline void BeginXform() { ImDrawList* dl = ImGui::GetWindowDrawList(); XformRec r; r.dl = dl; r.vtx = dl->VtxBuffer.Size; Ctx().xstack.push_back(r); }
inline void EndXform(float scale, float rot_rad, ImVec2 offset, float alpha, const ImVec2* pivot) {
    Context& c = Ctx(); if (c.xstack.Size == 0) return;
    XformRec r = c.xstack.back(); c.xstack.pop_back();
    if (scale == 1.0f && rot_rad == 0.0f && offset.x == 0.0f && offset.y == 0.0f && alpha >= 1.0f) return;
    ImDrawList* dl = r.dl; int v1 = dl->VtxBuffer.Size;
    ImVec2 pv;
    if (pivot) pv = *pivot; else { ImVec2 a, b; if (!VertsBounds(dl, r.vtx, v1, &a, &b)) return; pv = ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); }
    TransformVerts(dl, r.vtx, v1, pv, scale, rot_rad, offset, alpha);
}
inline void SetRect(ImGuiID id, ImVec2 a, ImVec2 b) { ImGuiStorage& s = Ctx().rects; s.SetFloat(id, a.x); s.SetFloat(id + 1, a.y); s.SetFloat(id + 2, b.x); s.SetFloat(id + 3, b.y); }
inline bool GetRect(ImGuiID id, ImVec2* a, ImVec2* b) { ImGuiStorage& s = Ctx().rects; float x = s.GetFloat(id, -FLT_MAX); if (x == -FLT_MAX) return false; *a = ImVec2(x, s.GetFloat(id + 1)); *b = ImVec2(s.GetFloat(id + 2), s.GetFloat(id + 3)); return true; }

inline void AppearValues(int type, float p, float dist, float* scale, ImVec2* off, float* alpha) {
    if (type == Appear_None) return;
    *alpha *= Sat(p);
    float inv = 1.0f - p;
    switch (type) {
    case Appear_Scale: *scale *= Mix(0.82f, 1.0f, p); break;
    case Appear_SlideUp: off->y += dist * inv; break;
    case Appear_SlideDown: off->y -= dist * inv; break;
    case Appear_SlideLeft: off->x += dist * inv; break;
    case Appear_SlideRight: off->x -= dist * inv; break;
    default: break;
    }
}

inline void BeginItemFx(const char* str_id, int kind, const ItemFx& fx) {
    Context& c = Ctx();
    ImGuiID id = ImGui::GetID(str_id);
    ItemFxRec rec; rec.id = id; rec.fx = fx; rec.colors = 0;
    float h = Tween(HashInt(id, 1), TweenPeek(HashInt(id, 11)), fx.hoverDur, fx.hoverEase);
    float a = Tween(HashInt(id, 2), TweenPeek(HashInt(id, 12)), fx.hoverDur * 0.6f, fx.hoverEase);
    if (fx.smooth && kind != Kind_None) {
        ImGuiCol b0 = ImGuiCol_Button, b1 = ImGuiCol_ButtonHovered, b2 = ImGuiCol_ButtonActive;
        if (kind == Kind_Frame) { b0 = ImGuiCol_FrameBg; b1 = ImGuiCol_FrameBgHovered; b2 = ImGuiCol_FrameBgActive; }
        if (kind == Kind_Header) { b0 = ImGuiCol_Header; b1 = ImGuiCol_HeaderHovered; b2 = ImGuiCol_HeaderActive; }
        const ImGuiStyle& st = ImGui::GetStyle();
        ImVec4 col = MixCol(MixCol(st.Colors[b0], st.Colors[b1], Sat(h)), st.Colors[b2], Sat(a));
        ImGui::PushStyleColor(b0, col); ImGui::PushStyleColor(b1, col); ImGui::PushStyleColor(b2, col);
        rec.colors = 3;
    }
    if (fx.glow) {
        ImVec2 ra, rb;
        float g = fx.glowHoverOnly ? Sat(h) : 1.0f;
        if (g > 0.01f && GetRect(HashInt(id, 20), &ra, &rb)) {
            ImVec2 wp = ImGui::GetWindowPos(); float sy = ImGui::GetScrollY(), sx = ImGui::GetScrollX();
            ra.x += wp.x - sx; rb.x += wp.x - sx; ra.y += wp.y - sy; rb.y += wp.y - sy;
            Glow(ImGui::GetWindowDrawList(), ra, rb, MulAlpha(fx.glowCol, g * ImGui::GetStyle().Alpha), fx.glowSize, ImGui::GetStyle().FrameRounding);
        }
    }
    c.istack.push_back(rec);
    BeginXform();
}
inline void EndItemFx() {
    Context& c = Ctx(); if (c.istack.Size == 0) return;
    ItemFxRec rec = c.istack.back(); c.istack.pop_back();
    const ItemFx& fx = rec.fx; ImGuiID id = rec.id;
    bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    GetState(HashInt(id, 11))->init = true; GetState(HashInt(id, 11))->value = hovered ? 1.0f : 0.0f;
    GetState(HashInt(id, 12))->init = true; GetState(HashInt(id, 12))->value = active ? 1.0f : 0.0f;
    ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
    ImVec2 wp = ImGui::GetWindowPos(); float sy = ImGui::GetScrollY(), sx = ImGui::GetScrollX();
    SetRect(HashInt(id, 20), ImVec2(mn.x - wp.x + sx, mn.y - wp.y + sy), ImVec2(mx.x - wp.x + sx, mx.y - wp.y + sy));
    float h = TweenPeek(HashInt(id, 1)), a = TweenPeek(HashInt(id, 2));
    float scale = 1.0f + (fx.hoverScale - 1.0f) * h + (fx.pressScale - 1.0f) * a;
    float alpha = 1.0f, rot = 0.0f; ImVec2 off(0, 0);
    if (fx.appear != Appear_None) {
        float t = Appear(HashInt(id, 3));
        float p = fx.appearDur <= 0.0f ? 1.0f : Eval(fx.appearEase, Sat((t - fx.appearDelay) / fx.appearDur));
        if (t < fx.appearDelay) p = 0.0f;
        AppearValues(fx.appear, p, fx.appearDist, &scale, &off, &alpha);
    }
    if (fx.loop != Loop_None) {
        float tm = (float)ImGui::GetTime() * fx.loopSpeed * 6.2831853f;
        float s = sinf(tm);
        switch (fx.loop) {
        case Loop_Pulse: alpha *= 1.0f - fx.loopAmount * (0.5f + 0.5f * s); break;
        case Loop_Breathe: scale *= 1.0f + fx.loopAmount * 0.1f * s; break;
        case Loop_Float: off.y += fx.loopAmount * 8.0f * s; break;
        case Loop_Shake: off.x += fx.loopAmount * 4.0f * sinf(tm * 3.0f); break;
        case Loop_Spin: rot = tm * 0.5f; break;
        }
    }
    ImVec2 pivot((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
    EndXform(scale, rot, off, alpha, &pivot);
    if (rec.colors) ImGui::PopStyleColor(rec.colors);
}

// ------------------------------------------------------------------ particles
inline ParticleSet* GetParticles(ImGuiID id, int count) {
    Context& c = Ctx(); ParticleSet* ps = NULL;
    for (int i = 0; i < c.particles.Size; i++) if (c.particles[i]->id == id) { ps = c.particles[i]; break; }
    if (!ps) { ps = IM_NEW(ParticleSet)(); ps->id = id; c.particles.push_back(ps); }
    if (count < 0) count = 0;
    if (count > 400) count = 400;
    if (ps->p.Size != count) {
        ImU32 seed = id | 1; ps->p.resize(count);
        for (int i = 0; i < count; i++) {
            float r[4];
            for (int k = 0; k < 4; k++) { seed = seed * 1664525u + 1013904223u; r[k] = (float)((seed >> 8) & 0xFFFF) / 65535.0f; }
            ps->p[i] = ImVec4(r[0], r[1], (r[2] - 0.5f) * 2.0f, (r[3] - 0.5f) * 2.0f);
        }
    }
    return ps;
}
inline void Particles(ImDrawList* dl, ImGuiID id, ImVec2 a, ImVec2 b, int count, ImU32 col, float speed, float size, bool links, float link_dist) {
    ParticleSet* ps = GetParticles(id, count);
    float w = b.x - a.x, h = b.y - a.y; if (w <= 1 || h <= 1) return;
    float dt = ImGui::GetIO().DeltaTime;
    for (int i = 0; i < ps->p.Size; i++) {
        ImVec4& p = ps->p[i];
        p.x += p.z * speed * dt / w; p.y += p.w * speed * dt / h;
        if (p.x < 0) p.x += 1;
        if (p.x > 1) p.x -= 1;
        if (p.y < 0) p.y += 1;
        if (p.y > 1) p.y -= 1;
    }
    int budget = 1200;   // keeps the draw list well below the 16-bit index limit
    for (int i = 0; i < ps->p.Size; i++) {
        ImVec2 pi(a.x + ps->p[i].x * w, a.y + ps->p[i].y * h);
        dl->AddCircleFilled(pi, size, col, 8);
        if (!links || budget <= 0) continue;
        for (int j = i + 1; j < ps->p.Size; j++) {
            ImVec2 pj(a.x + ps->p[j].x * w, a.y + ps->p[j].y * h);
            float dx = pi.x - pj.x, dy = pi.y - pj.y; float d2 = dx * dx + dy * dy;
            if (d2 < link_dist * link_dist && budget-- > 0) dl->AddLine(pi, pj, MulAlpha(col, (1.0f - sqrtf(d2) / link_dist) * 0.6f), 1.0f);
        }
    }
}

// ------------------------------------------------------------------ windows
inline void TransformWindowTree(ImGuiWindow* w, ImVec2 pivot, float scale, ImVec2 off, float alpha) {
    ImDrawList* dl = w->DrawList;
    TransformVerts(dl, 0, dl->VtxBuffer.Size, pivot, scale, 0.0f, off, alpha);
    for (int i = 0; i < dl->CmdBuffer.Size; i++) {
        ImVec4& cr = dl->CmdBuffer[i].ClipRect;
        cr.x = pivot.x + (cr.x - pivot.x) * scale + off.x; cr.z = pivot.x + (cr.z - pivot.x) * scale + off.x;
        cr.y = pivot.y + (cr.y - pivot.y) * scale + off.y; cr.w = pivot.y + (cr.w - pivot.y) * scale + off.y;
    }
    for (int i = 0; i < w->DC.ChildWindows.Size; i++) { ImGuiWindow* ch = w->DC.ChildWindows[i]; if (ch && ch->Active) TransformWindowTree(ch, pivot, scale, off, alpha); }
}
// Drop-in replacement of ImGui::Begin() with open/close animation and background effects.
// Always call EndWindow(), whatever BeginWindow() returns.
inline bool BeginWindow(const char* name, bool* p_open, ImGuiWindowFlags flags, const WindowFx& fx, bool close_button = true) {
    Context& c = Ctx();
    WindowRec rec; rec.began = false; rec.p = 1.0f; rec.fx = fx; rec.flags = flags;
    bool want = p_open ? *p_open : true;
    ImGuiID id = Hash(name, 0x57494e);
    if (fx.openAnim != Appear_None) rec.p = Tween(id, want ? 1.0f : 0.0f, fx.openDur, fx.openEase, 0.0f);
    if (!want && (fx.openAnim == Appear_None || rec.p <= 0.002f)) { c.wstack.push_back(rec); return false; }
    bool closing = !want;
    bool vis = ImGui::Begin(name, (closing || !close_button) ? NULL : p_open, flags);
    rec.began = true; c.wstack.push_back(rec);
    if (!vis || ImGui::IsWindowCollapsed()) return vis;
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    ImVec2 wb(wp.x + ws.x, wp.y + ws.y);
    float rounding = ImGui::GetStyle().WindowRounding;
    float title_h = (flags & ImGuiWindowFlags_NoTitleBar) ? 0.0f : ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;
    float pa = Sat(rec.p) * ImGui::GetStyle().Alpha;
    float tm = (float)ImGui::GetTime();
    if (fx.shadow) Glow(ImGui::GetBackgroundDrawList(), wp, wb, MulAlpha(fx.shadowCol, pa), fx.shadowSize, rounding, fx.shadowOffset, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(wp, wb, false);
    if (fx.grad) {
        ImDrawFlags fl = title_h > 0.0f ? ImDrawFlags_RoundCornersBottom : 0;
        GradientRect(dl, ImVec2(wp.x, wp.y + title_h), wb, fx.gradA, fx.gradB, fx.gradAngle + fx.gradSpeed * tm, rounding, fl);
    }
    if (fx.particles) Particles(dl, id, ImVec2(wp.x, wp.y + title_h), wb, fx.pCount, fx.pCol, fx.pSpeed, fx.pSize, fx.pLinks, fx.pLinkDist);
    if (fx.topLine) GradientRect(dl, ImVec2(wp.x + rounding * 0.5f, wp.y + title_h), ImVec2(wb.x - rounding * 0.5f, wp.y + title_h + fx.topHeight), fx.topA, fx.topB, 0.0f, fx.topHeight * 0.5f);
    dl->PopClipRect();
    return vis;
}
inline void EndWindow() {
    Context& c = Ctx(); if (c.wstack.Size == 0) return;
    WindowRec rec = c.wstack.back(); c.wstack.pop_back();
    if (!rec.began) return;
    const WindowFx& fx = rec.fx;
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    ImVec2 wb(wp.x + ws.x, wp.y + ws.y);
    if (fx.border && !ImGui::IsWindowCollapsed()) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PushClipRect(wp, wb, false);
        float half = fx.borderThickness * 0.5f;
        GradientBorder(dl, ImVec2(wp.x + half, wp.y + half), ImVec2(wb.x - half, wb.y - half), fx.borderA, fx.borderB, fx.borderSpeed * (float)ImGui::GetTime(), ImGui::GetStyle().WindowRounding, fx.borderThickness);
        dl->PopClipRect();
    }
    if (fx.openAnim != Appear_None && rec.p != 1.0f) {
        float scale = 1.0f, alpha = 1.0f; ImVec2 off(0, 0);
        AppearValues(fx.openAnim, rec.p, fx.openDist, &scale, &off, &alpha);
        TransformWindowTree(ImGui::GetCurrentWindow(), ImVec2(wp.x + ws.x * 0.5f, wp.y + ws.y * 0.5f), scale, off, alpha);
    }
    ImGui::End();
}
// Animates the content of the current (child) window when `key` changes, e.g. on tab switch. Call right before EndChild().
inline void PageTransition(const char* str_id, int key, int type, float dur, const Ease& ease = Ease(), float dist = 24.0f) {
    if (type == Appear_None) return;
    ImGuiID id = ImGui::GetID(str_id);
    AnimState* s = GetState(HashInt(id, 30));
    if (!s->init || (int)s->to != key) { s->init = true; s->to = (float)key; s->start = ImGui::GetTime(); }
    float t = dur <= 0.0f ? 1.0f : Sat((float)((ImGui::GetTime() - s->start) / dur));
    if (t >= 1.0f) return;
    float p = Eval(ease, t), scale = 1.0f, alpha = 1.0f; ImVec2 off(0, 0);
    AppearValues(type, p, dist, &scale, &off, &alpha);
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    ImDrawList* dl = w->DrawList;
    TransformVerts(dl, 0, dl->VtxBuffer.Size, ImVec2(wp.x + ws.x * 0.5f, wp.y + ws.y * 0.5f), scale, 0.0f, off, alpha);
    for (int i = 0; i < w->DC.ChildWindows.Size; i++) { ImGuiWindow* ch = w->DC.ChildWindows[i]; if (ch && ch->Active) TransformWindowTree(ch, ImVec2(wp.x + ws.x * 0.5f, wp.y + ws.y * 0.5f), scale, off, alpha); }
}

// ------------------------------------------------------------------ widgets
struct ToggleStyle {
    float width, height, dur; ImU32 colOn, colOff, colKnob; bool labelLeft; Ease ease;
    ToggleStyle() : width(0), height(0), dur(0.18f), colOn(0), colOff(0), colKnob(0), labelLeft(false) {}
};
// iOS-like switch.
inline bool Toggle(const char* label, bool* v, const ToggleStyle& st = ToggleStyle()) {
    const ImGuiStyle& style = ImGui::GetStyle();
    float h = st.height > 0 ? st.height : ImGui::GetFrameHeight();
    float w = st.width > 0 ? st.width : h * 1.8f;
    const char* lend = LabelEnd(label);
    ImVec2 ls = ImGui::CalcTextSize(label, lend);
    float total = w + (ls.x > 0 ? style.ItemInnerSpacing.x + ls.x : 0.0f);
    if (st.labelLeft) { float av = ImGui::GetContentRegionAvail().x; if (av > total) total = av; }
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(label, ImVec2(total, h));
    if (pressed) *v = !*v;
    bool hovered = ImGui::IsItemHovered();
    ImGuiID id = ImGui::GetItemID();
    float t = Tween(HashInt(id, 40), *v ? 1.0f : 0.0f, st.dur, st.ease);
    float hv = Tween(HashInt(id, 41), hovered ? 1.0f : 0.0f, 0.12f);
    ImU32 on = st.colOn ? st.colOn : StyleCol(ImGuiCol_CheckMark), off = st.colOff ? st.colOff : StyleCol(ImGuiCol_FrameBg);
    ImU32 knob = st.colKnob ? st.colKnob : IM_COL32(255, 255, 255, 255);
    float al = style.Alpha;
    if (st.colOn) on = MulAlpha(on, al);
    if (st.colOff) off = MulAlpha(off, al);
    knob = MulAlpha(knob, al);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 sp = st.labelLeft ? ImVec2(pos.x + total - w, pos.y) : pos;
    ImU32 bg = MixU32(off, on, Sat(t));
    if (hv > 0.0f) bg = MixU32(bg, IM_COL32(255, 255, 255, 255), 0.08f * hv);
    dl->AddRectFilled(sp, ImVec2(sp.x + w, sp.y + h), bg, h * 0.5f);
    float r = h * 0.5f - 2.5f;
    float cx = Mix(sp.x + h * 0.5f, sp.x + w - h * 0.5f, t);
    dl->AddCircleFilled(ImVec2(cx, sp.y + h * 0.5f + 1.0f), r, MulAlpha(IM_COL32(0, 0, 0, 60), al), 24);
    dl->AddCircleFilled(ImVec2(cx, sp.y + h * 0.5f), r, knob, 24);
    if (ls.x > 0) {
        float ty = pos.y + (h - ls.y) * 0.5f;
        dl->AddText(ImVec2(st.labelLeft ? pos.x : pos.x + w + style.ItemInnerSpacing.x, ty), StyleCol(ImGuiCol_Text), label, lend);
    }
    return pressed;
}
// Checkbox with animated fill and check mark.
inline bool Checkbox(const char* label, bool* v, ImU32 accent = 0, float dur = 0.18f, const Ease& ease = Ease()) {
    const ImGuiStyle& style = ImGui::GetStyle();
    float sz = ImGui::GetFrameHeight();
    const char* lend = LabelEnd(label);
    ImVec2 ls = ImGui::CalcTextSize(label, lend);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(label, ImVec2(sz + (ls.x > 0 ? style.ItemInnerSpacing.x + ls.x : 0.0f), sz));
    if (pressed) *v = !*v;
    ImGuiID id = ImGui::GetItemID();
    float t = Tween(HashInt(id, 40), *v ? 1.0f : 0.0f, dur, ease);
    float hv = Tween(HashInt(id, 41), ImGui::IsItemHovered() ? 1.0f : 0.0f, 0.12f);
    ImU32 acc = accent ? MulAlpha(accent, style.Alpha) : StyleCol(ImGuiCol_CheckMark);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float rd = style.FrameRounding; ImVec2 b(pos.x + sz, pos.y + sz);
    dl->AddRectFilled(pos, b, MixU32(MixU32(StyleCol(ImGuiCol_FrameBg), StyleCol(ImGuiCol_FrameBgHovered), hv), acc, Sat(t)), rd);
    if (t < 0.98f) dl->AddRect(pos, b, MulAlpha(StyleCol(ImGuiCol_Border), 1.0f - Sat(t)), rd);
    if (t > 0.02f) {
        ImVec2 p0(pos.x + sz * 0.26f, pos.y + sz * 0.52f), p1(pos.x + sz * 0.44f, pos.y + sz * 0.70f), p2(pos.x + sz * 0.76f, pos.y + sz * 0.32f);
        float th = sz * 0.11f < 1.5f ? 1.5f : sz * 0.11f; ImU32 ck = MulAlpha(IM_COL32(255, 255, 255, 255), style.Alpha);
        float k = Sat(t) * 2.0f;
        if (k <= 1.0f) dl->AddLine(p0, ImVec2(Mix(p0.x, p1.x, k), Mix(p0.y, p1.y, k)), ck, th);
        else { ImVec2 pts[3] = { p0, p1, ImVec2(Mix(p1.x, p2.x, k - 1.0f), Mix(p1.y, p2.y, k - 1.0f)) }; dl->AddPolyline(pts, 3, ck, 0, th); }
    }
    if (ls.x > 0) dl->AddText(ImVec2(pos.x + sz + style.ItemInnerSpacing.x, pos.y + (sz - ls.y) * 0.5f), StyleCol(ImGuiCol_Text), label, lend);
    return pressed;
}
enum ButtonVariant { Button_Default = 0, Button_Small, Button_Gradient, Button_Outline, Button_Ghost };
// Button with gradient / outline / ghost variants and smooth hover.
inline bool Button(const char* label, ImVec2 size = ImVec2(0, 0), int variant = Button_Default, ImU32 colA = 0, ImU32 colB = 0, float angle = 0.0f, float rounding = -1.0f) {
    if (variant == Button_Default) return ImGui::Button(label, size);
    if (variant == Button_Small) return ImGui::SmallButton(label);
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* lend = LabelEnd(label);
    ImVec2 ls = ImGui::CalcTextSize(label, lend);
    ImVec2 sz(size.x != 0 ? size.x : ls.x + style.FramePadding.x * 2, size.y != 0 ? size.y : ls.y + style.FramePadding.y * 2);
    if (sz.x < 0) sz.x = ImGui::GetContentRegionAvail().x + sz.x + 1.0f;
    if (sz.x < 4) sz.x = 4;
    if (sz.y < 4) sz.y = 4;
    ImVec2 pos = ImGui::GetCursorScreenPos(); ImVec2 b(pos.x + sz.x, pos.y + sz.y);
    bool pressed = ImGui::InvisibleButton(label, sz);
    ImGuiID id = ImGui::GetItemID();
    float hv = Tween(HashInt(id, 41), ImGui::IsItemHovered() ? 1.0f : 0.0f, 0.15f);
    float ac = Tween(HashInt(id, 42), ImGui::IsItemActive() ? 1.0f : 0.0f, 0.08f);
    float rd = Rounding(rounding); float al = style.Alpha;
    ImU32 a = colA ? MulAlpha(colA, al) : StyleCol(ImGuiCol_Button), c = colB ? MulAlpha(colB, al) : StyleCol(ImGuiCol_ButtonActive);
    ImU32 text = StyleCol(ImGuiCol_Text);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (variant == Button_Gradient) {
        GradientRect(dl, pos, b, a, c, angle, rd);
        if (hv > 0.0f) dl->AddRectFilled(pos, b, IM_COL32(255, 255, 255, (int)(28 * hv * al)), rd);
        if (ac > 0.0f) dl->AddRectFilled(pos, b, IM_COL32(0, 0, 0, (int)(50 * ac * al)), rd);
    } else if (variant == Button_Outline) {
        dl->AddRectFilled(pos, b, MulAlpha(a, 0.12f + 0.25f * hv + 0.2f * ac), rd);
        dl->AddRect(ImVec2(pos.x + 0.5f, pos.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), a, rd, 0, 1.5f);
    } else {
        dl->AddRectFilled(pos, b, MulAlpha(a, 0.3f * hv + 0.25f * ac), rd);
        text = MixU32(StyleCol(ImGuiCol_Text, 0.75f), StyleCol(ImGuiCol_Text), hv);
    }
    const ImVec2 al2 = style.ButtonTextAlign;
    dl->PushClipRect(pos, b, true);
    dl->AddText(ImVec2(pos.x + (sz.x - ls.x) * al2.x, pos.y + (sz.y - ls.y) * al2.y), text, label, lend);
    dl->PopClipRect();
    return pressed;
}
struct SliderStyle {
    ImU32 colA, colB;     // fill gradient, 0 = style SliderGrab / SliderGrabActive
    float trackHeight, knobRadius; bool showValue;
    SliderStyle() : colA(0), colB(0), trackHeight(5.0f), knobRadius(8.0f), showValue(true) {}
};
inline bool SliderBase(const char* label, float* v, float v_min, float v_max, bool is_int, const char* fmt, const SliderStyle& st) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* lend = LabelEnd(label);
    ImVec2 ls = ImGui::CalcTextSize(label, lend);
    float w = ImGui::CalcItemWidth();
    bool header = ls.x > 0 || st.showValue;
    float head_h = header ? ImGui::GetFontSize() + style.ItemInnerSpacing.y : 0.0f;
    float kr = st.knobRadius;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 sz(w, head_h + kr * 2.0f + 4.0f);
    ImGui::InvisibleButton(label, sz);
    ImGuiID id = ImGui::GetItemID();
    bool active = ImGui::IsItemActive(), hovered = ImGui::IsItemHovered();
    float x0 = pos.x + kr, x1 = pos.x + w - kr; float cy = pos.y + head_h + kr + 2.0f;
    bool changed = false;
    if (active && x1 > x0 && v_max != v_min) {
        float t = Sat((ImGui::GetIO().MousePos.x - x0) / (x1 - x0));
        float nv = v_min + (v_max - v_min) * t;
        if (is_int) nv = floorf(nv + 0.5f);
        if (nv != *v) { *v = nv; changed = true; }
    }
    float frac = v_max != v_min ? Sat((*v - v_min) / (v_max - v_min)) : 0.0f;
    float shown = Tween(HashInt(id, 40), frac, active ? 0.04f : 0.18f);
    float hv = Tween(HashInt(id, 41), (hovered || active) ? 1.0f : 0.0f, 0.15f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float al = style.Alpha;
    ImU32 a = st.colA ? MulAlpha(st.colA, al) : StyleCol(ImGuiCol_SliderGrab), b = st.colB ? MulAlpha(st.colB, al) : StyleCol(ImGuiCol_SliderGrabActive);
    float th = st.trackHeight * 0.5f; float kx = Mix(x0, x1, shown);
    dl->AddRectFilled(ImVec2(x0 - kr * 0.5f, cy - th), ImVec2(x1 + kr * 0.5f, cy + th), StyleCol(ImGuiCol_FrameBg), th);
    if (kx > x0 - kr * 0.5f + 1.0f) GradientRect(dl, ImVec2(x0 - kr * 0.5f, cy - th), ImVec2(kx, cy + th), a, b, 0.0f, th);
    dl->AddCircleFilled(ImVec2(kx, cy), kr + 4.0f * hv, MulAlpha(b, 0.25f * hv), 24);
    dl->AddCircleFilled(ImVec2(kx, cy), kr * (0.82f + 0.18f * hv), MulAlpha(IM_COL32(255, 255, 255, 255), al), 24);
    dl->AddCircleFilled(ImVec2(kx, cy), kr * 0.42f, b, 16);
    if (ls.x > 0) dl->AddText(pos, StyleCol(ImGuiCol_Text), label, lend);
    if (st.showValue) {
        char buf[64];
        if (is_int) snprintf(buf, sizeof(buf), fmt && *fmt ? fmt : "%d", (int)*v); else snprintf(buf, sizeof(buf), fmt && *fmt ? fmt : "%.2f", *v);
        ImVec2 vs = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(pos.x + w - vs.x, pos.y), MixU32(StyleCol(ImGuiCol_TextDisabled), StyleCol(ImGuiCol_Text), hv), buf);
    }
    return changed;
}
inline bool SliderFloat(const char* label, float* v, float v_min, float v_max, const char* fmt = "%.2f", const SliderStyle& st = SliderStyle()) { return SliderBase(label, v, v_min, v_max, false, fmt, st); }
inline bool SliderInt(const char* label, int* v, int v_min, int v_max, const char* fmt = "%d", const SliderStyle& st = SliderStyle()) {
    float f = (float)*v; bool ch = SliderBase(label, &f, (float)v_min, (float)v_max, true, fmt, st); if (ch) *v = (int)f; return ch;
}
// Segmented control with a sliding selection pill.
inline bool Segmented(const char* str_id, int* v, const char* const* items, int count, ImVec2 size = ImVec2(0, 0), ImU32 accent = 0) {
    if (count <= 0) return false;
    const ImGuiStyle& style = ImGui::GetStyle();
    float w = size.x > 0 ? size.x : (size.x < 0 ? ImGui::GetContentRegionAvail().x + size.x + 1.0f : ImGui::CalcItemWidth());
    float h = size.y > 0 ? size.y : ImGui::GetFrameHeight();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(str_id);
    ImGuiID id = ImGui::GetID("##seg");
    float iw = w / (float)count; bool changed = false;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float rd = style.FrameRounding;
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), StyleCol(ImGuiCol_FrameBg), rd);
    int sel = *v < 0 ? 0 : (*v >= count ? count - 1 : *v);
    float px = Tween(HashInt(id, 40), (float)sel, 0.22f, Ease(Ease_OutCubic));
    ImU32 acc = accent ? MulAlpha(accent, style.Alpha) : StyleCol(ImGuiCol_ButtonActive);
    dl->AddRectFilled(ImVec2(pos.x + px * iw + 2, pos.y + 2), ImVec2(pos.x + px * iw + iw - 2, pos.y + h - 2), acc, rd > 2 ? rd - 2 : 0);
    for (int i = 0; i < count; i++) {
        ImGui::SetCursorScreenPos(ImVec2(pos.x + iw * (float)i, pos.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##s", ImVec2(iw, h))) { if (*v != i) { *v = i; changed = true; } }
        ImGui::PopID();
        ImVec2 ts = ImGui::CalcTextSize(items[i]);
        float d = fabsf(px - (float)i); float k = d < 1.0f ? 1.0f - d : 0.0f;
        dl->AddText(ImVec2(pos.x + iw * (float)i + (iw - ts.x) * 0.5f, pos.y + (h - ts.y) * 0.5f), MixU32(StyleCol(ImGuiCol_TextDisabled), StyleCol(ImGuiCol_Text), k), items[i]);
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(w, h));
    return changed;
}
inline void Spinner(const char* str_id, float radius = 10.0f, float thickness = 3.0f, ImU32 col = 0, float speed = 1.0f) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(str_id); ImGui::Dummy(ImVec2(radius * 2 + thickness, radius * 2 + thickness)); ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 c(pos.x + radius + thickness * 0.5f, pos.y + radius + thickness * 0.5f);
    float t = (float)ImGui::GetTime() * speed * 5.0f;
    float a0 = t, a1 = t + 3.14159f * (1.0f + 0.5f * sinf(t * 0.7f));
    ImU32 cc = col ? MulAlpha(col, ImGui::GetStyle().Alpha) : StyleCol(ImGuiCol_ButtonActive);
    dl->AddCircle(c, radius, MulAlpha(cc, 0.18f), 32, thickness);
    dl->PathArcTo(c, radius, a0, a1, 24); dl->PathStroke(cc, 0, thickness);
}
inline void Badge(const char* text, ImU32 bg = 0, ImU32 fg = 0, float rounding = -1.0f) {
    const ImGuiStyle& style = ImGui::GetStyle();
    ImVec2 ts = ImGui::CalcTextSize(text); ImVec2 pad(style.FramePadding.x * 0.9f, style.FramePadding.y * 0.5f);
    ImVec2 pos = ImGui::GetCursorScreenPos(); ImVec2 sz(ts.x + pad.x * 2, ts.y + pad.y * 2);
    ImGui::Dummy(sz);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + sz.x, pos.y + sz.y), bg ? MulAlpha(bg, style.Alpha) : StyleCol(ImGuiCol_ButtonActive), rounding < 0 ? sz.y * 0.5f : rounding);
    dl->AddText(ImVec2(pos.x + pad.x, pos.y + pad.y), fg ? MulAlpha(fg, style.Alpha) : StyleCol(ImGuiCol_Text), text);
}
// Progress bar with smoothed value and gradient fill.
inline void ProgressBar(const char* str_id, float fraction, ImVec2 size = ImVec2(-1, 0), const char* overlay = NULL, ImU32 colA = 0, ImU32 colB = 0, float rounding = -1.0f, bool stripes = false) {
    const ImGuiStyle& style = ImGui::GetStyle();
    float w = size.x > 0 ? size.x : (size.x < 0 ? ImGui::GetContentRegionAvail().x + size.x + 1.0f : ImGui::CalcItemWidth());
    float h = size.y > 0 ? size.y : ImGui::GetFrameHeight() * 0.6f;
    ImVec2 pos = ImGui::GetCursorScreenPos(); ImVec2 b(pos.x + w, pos.y + h);
    ImGuiID id = ImGui::GetID(str_id);
    ImGui::Dummy(ImVec2(w, h));
    float f = Tween(HashInt(id, 40), Sat(fraction), 0.3f, Ease(Ease_OutCubic));
    float rd = rounding < 0 ? h * 0.5f : rounding;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 a = colA ? MulAlpha(colA, style.Alpha) : StyleCol(ImGuiCol_PlotHistogram), c = colB ? MulAlpha(colB, style.Alpha) : a;
    dl->AddRectFilled(pos, b, StyleCol(ImGuiCol_FrameBg), rd);
    if (f * w > 1.0f) {
        ImVec2 fb(pos.x + (f * w < rd * 2 ? rd * 2 : f * w), b.y);
        GradientRect(dl, pos, fb, a, c, 0.0f, rd);
        if (stripes) {
            dl->PushClipRect(pos, fb, true);
            float off = fmodf((float)ImGui::GetTime() * 30.0f, h * 2.0f);
            for (float x = pos.x - h * 2 + off; x < fb.x; x += h * 2.0f) {
                ImVec2 q[4] = { ImVec2(x, b.y), ImVec2(x + h, pos.y), ImVec2(x + h * 2, pos.y), ImVec2(x + h, b.y) };
                dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 255, 255, (int)(28 * style.Alpha)));
            }
            dl->PopClipRect();
        }
    }
    if (overlay && *overlay) { ImVec2 ts = ImGui::CalcTextSize(overlay); dl->AddText(ImVec2(pos.x + (w - ts.x) * 0.5f, pos.y + (h - ts.y) * 0.5f), StyleCol(ImGuiCol_Text), overlay); }
}
inline void SeparatorText(const char* text) {
#if IMGUI_VERSION_NUM >= 18920
    ImGui::SeparatorText(text);
#else
    ImGui::TextDisabled("%s", text); ImGui::Separator();
#endif
}
inline void HelpMarker(const char* desc) {
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) { ImGui::BeginTooltip(); ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f); ImGui::TextUnformatted(desc); ImGui::PopTextWrapPos(); ImGui::EndTooltip(); }
}

// ------------------------------------------------------------------ text effects
enum TextFxType { Text_None = 0, Text_Gradient, Text_Rainbow, Text_Glow, Text_Shadow, Text_Typewriter, Text_Wave, Text_Pulse };
inline void TextFx(const char* text, int fx, ImU32 colA = 0, ImU32 colB = 0, float speed = 1.0f) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* end = text + strlen(text);
    ImVec2 ts = ImGui::CalcTextSize(text, end);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ts);
    ImGuiID id = ImGui::GetID(text);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float al = style.Alpha; float tm = (float)ImGui::GetTime() * speed;
    ImU32 a = colA ? MulAlpha(colA, al) : StyleCol(ImGuiCol_Text), b = colB ? MulAlpha(colB, al) : StyleCol(ImGuiCol_ButtonActive);
    if (fx == Text_Typewriter) {
        float t = Appear(HashInt(id, 50)) * speed * 18.0f; int n = (int)t; const char* p = text;
        while (n > 0 && p < end) { p++; while (p < end && ((unsigned char)*p & 0xC0) == 0x80) p++; n--; }
        dl->AddText(pos, a, text, p);
        return;
    }
    if (fx == Text_Glow) {
        ImU32 g = MulAlpha(b, 0.22f);
        for (int i = 0; i < 8; i++) { float ang = (float)i * 0.785398f; dl->AddText(ImVec2(pos.x + cosf(ang) * 2.0f, pos.y + sinf(ang) * 2.0f), g, text, end); }
        for (int i = 0; i < 8; i++) { float ang = (float)i * 0.785398f + 0.39f; dl->AddText(ImVec2(pos.x + cosf(ang) * 4.0f, pos.y + sinf(ang) * 4.0f), MulAlpha(g, 0.5f), text, end); }
        dl->AddText(pos, a, text, end); return;
    }
    if (fx == Text_Shadow) { dl->AddText(ImVec2(pos.x + 1.5f, pos.y + 1.5f), colB ? b : MulAlpha(IM_COL32(0, 0, 0, 200), al), text, end); dl->AddText(pos, a, text, end); return; }
    int v0 = dl->VtxBuffer.Size;
    dl->AddText(pos, fx == Text_Wave || fx == Text_Pulse ? a : IM_COL32_WHITE, text, end);
    int v1 = dl->VtxBuffer.Size;
    if (fx == Text_Gradient) ShadeVerts(dl, v0, v1, pos, ImVec2(pos.x + ts.x, pos.y), a, b);
    else if (fx == Text_Rainbow) {
        for (int i = v0; i < v1; i++) { ImDrawVert& v = dl->VtxBuffer.Data[i]; float ph = (v.pos.x - pos.x) / 240.0f - tm * 0.35f; v.col = MulAlpha(Rainbow(ph, 0.75f, 1.0f, al), (float)((v.col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f); }
    } else if (fx == Text_Wave) {
        for (int i = v0; i + 3 < v1; i += 4) { float dy = sinf(tm * 5.0f + (float)((i - v0) / 4) * 0.55f) * ts.y * 0.14f; for (int k = 0; k < 4; k++) dl->VtxBuffer.Data[i + k].pos.y += dy; }
    } else if (fx == Text_Pulse) {
        float k = 0.55f + 0.45f * sinf(tm * 4.0f);
        for (int i = v0; i < v1; i++) dl->VtxBuffer.Data[i].col = MulAlpha(dl->VtxBuffer.Data[i].col, k);
    }
}

// ------------------------------------------------------------------ navigation (sidebar / top tabs)
inline bool BeginChildCompat(const char* id, ImVec2 size, bool border, ImGuiWindowFlags flags = 0) { return ImGui::BeginChild(id, size, border, flags); }
inline void BeginNav(const char* str_id, bool vertical, float size, const NavStyle& st = NavStyle()) {
    Context& c = Ctx();
    NavRec r; r.vertical = vertical; r.st = st; r.count = 0; r.size = size;
    float ih = st.itemHeight > 0 ? st.itemHeight : ImGui::GetFrameHeight() * 1.25f;
    ImVec2 sz = vertical ? ImVec2(size, 0) : ImVec2(0, size > 0 ? size : ih + ImGui::GetStyle().WindowPadding.y * 2);
    BeginChildCompat(str_id, sz, false, ImGuiWindowFlags_NoScrollbar);
    r.id = ImGui::GetID("##nav");
    // selection pill, drawn first (below the items) from last frame's rectangle
    ImVec2 wp = ImGui::GetWindowPos();
    if (GetState(HashInt(r.id, 60))->init) {
        float x0 = TweenPeek(HashInt(r.id, 60)), y0 = TweenPeek(HashInt(r.id, 61)), x1 = TweenPeek(HashInt(r.id, 62)), y1 = TweenPeek(HashInt(r.id, 63));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 acc = st.accent ? MulAlpha(st.accent, ImGui::GetStyle().Alpha) : StyleCol(ImGuiCol_ButtonActive);
        float rd = Rounding(st.rounding);
        ImVec2 a(wp.x + x0, wp.y + y0), b(wp.x + x1, wp.y + y1);
        if (st.kind == 0) dl->AddRectFilled(a, b, MulAlpha(acc, 0.22f), rd);
        else if (st.kind == 2) dl->AddRectFilled(a, b, acc, rd);
        if (st.kind == 0 || st.kind == 1) {
            if (vertical) dl->AddRectFilled(ImVec2(a.x, a.y + (b.y - a.y) * 0.22f), ImVec2(a.x + 3.0f, b.y - (b.y - a.y) * 0.22f), acc, 1.5f);
            else dl->AddRectFilled(ImVec2(a.x + (b.x - a.x) * 0.2f, b.y - 3.0f), ImVec2(b.x - (b.x - a.x) * 0.2f, b.y), acc, 1.5f);
        }
    }
    c.nstack.push_back(r);
}
inline bool NavItem(const char* label, bool selected, float width = 0.0f) {
    Context& c = Ctx(); if (c.nstack.Size == 0) return false;
    NavRec& r = c.nstack.back();
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* lend = LabelEnd(label);
    ImVec2 ls = ImGui::CalcTextSize(label, lend);
    float ih = r.st.itemHeight > 0 ? r.st.itemHeight : ImGui::GetFrameHeight() * 1.25f;
    float w = r.vertical ? ImGui::GetContentRegionAvail().x : (width > 0 ? width : ls.x + style.FramePadding.x * 4.0f);
    if (!r.vertical && r.count > 0) ImGui::SameLine(0.0f, style.ItemSpacing.x * 0.5f);
    r.count++;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(label, ImVec2(w < 4 ? 4 : w, ih));
    ImGuiID id = ImGui::GetItemID();
    float hv = Tween(HashInt(id, 41), ImGui::IsItemHovered() ? 1.0f : 0.0f, 0.15f);
    float sl = Tween(HashInt(id, 40), selected ? 1.0f : 0.0f, r.st.dur, r.st.ease);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hv > 0.01f && !selected) dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + ih), StyleCol(ImGuiCol_HeaderHovered, 0.35f * hv), Rounding(r.st.rounding));
    if (selected) {
        ImVec2 wp = ImGui::GetWindowPos(); ImGuiID nid = r.id; float d = r.st.dur; Ease e = r.st.ease;
        float tx[4] = { pos.x - wp.x, pos.y - wp.y, pos.x + w - wp.x, pos.y + ih - wp.y };
        for (int i = 0; i < 4; i++) Tween(HashInt(nid, 60 + i), tx[i], d, e);
    }
    ImU32 tc = MixU32(StyleCol(ImGuiCol_TextDisabled), StyleCol(ImGuiCol_Text), Sat(sl + hv * 0.6f));
    float tx = r.vertical ? pos.x + style.FramePadding.x * 1.6f + 2.0f * sl : pos.x + (w - ls.x) * 0.5f;
    dl->AddText(ImVec2(tx, pos.y + (ih - ls.y) * 0.5f), tc, label, lend);
    return pressed;
}
inline void EndNav() {
    Context& c = Ctx(); if (c.nstack.Size == 0) return;
    c.nstack.pop_back();
    ImGui::EndChild();
}

// ------------------------------------------------------------------ touch scrolling
// Widgets that need vertical drags (colour pickers, vertical sliders...) call this while they are active.
inline void TouchScrollLock() { ImGuiID id = ImGui::GetActiveID(); if (id) Ctx().touch.lockId = id; }
// Allows horizontal drag-scrolling of the current window (only use it for windows without sliders).
inline void TouchScrollEnableX() { Ctx().touch.xwin.SetBool(ImGui::GetCurrentWindow()->ID, true); }
inline bool IsTouchScrolling() { return Ctx().touch.scrolling; }
// Drag anywhere to scroll, with inertia - what a touch screen user expects. Call once per frame right after ImGui::NewFrame().
inline void TouchScroll(float slop = 8.0f, float friction = 4.5f) {
    ImGuiContext& g = *ImGui::GetCurrentContext(); ImGuiIO& io = g.IO; TouchState& t = Ctx().touch;
    const ImGuiID sid = 0x7453c011;
    float dt = io.DeltaTime > 0.0f ? io.DeltaTime : 1.0f / 60.0f;
    if (ImGui::IsMouseClicked(0)) {
        // A touch while the list is still gliding only stops it: it must not press what happens to be under the finger.
        t.swallow = false;
        if (t.inertia) for (ImGuiWindow* w = g.HoveredWindow; w && !t.swallow; w = (w->Flags & ImGuiWindowFlags_ChildWindow) ? w->ParentWindow : NULL) if (w == t.inertia) t.swallow = true;
        if (t.swallow) ImGui::SetActiveID(sid, t.inertia);
        t.tracking = true; t.scrolling = false; t.start = t.last = io.MousePos; t.target = g.HoveredWindow; t.vel = ImVec2(0, 0); t.inertia = NULL;
    }
    if (t.tracking && io.MouseDown[0]) {
        ImVec2 pos = io.MousePos;
        if (!t.scrolling && t.target) {
            float ax = fabsf(pos.x - t.start.x), ay = fabsf(pos.y - t.start.y);
            int axis = (ay > slop && ay > ax) ? 1 : ((ax > slop && ax > ay) ? 0 : -1);
            if (axis >= 0) {
                bool blocked = g.MovingWindow != NULL || g.DragDropActive || (g.ActiveId != 0 && g.ActiveId == t.lockId);
                if (!blocked && g.ActiveId != 0) for (ImGuiWindow* w = t.target; w && !blocked; w = (w->Flags & ImGuiWindowFlags_ChildWindow) ? w->ParentWindow : NULL) {
                    if (g.ActiveId == ImGui::GetWindowScrollbarID(w, ImGuiAxis_X) || g.ActiveId == ImGui::GetWindowScrollbarID(w, ImGuiAxis_Y)) blocked = true;
                    for (int n = 0; n < 4 && !blocked; n++) if (g.ActiveId == ImGui::GetWindowResizeCornerID(w, n) || g.ActiveId == ImGui::GetWindowResizeBorderID(w, (ImGuiDir)n)) blocked = true;
                }
                ImGuiWindow* w = blocked ? NULL : t.target;
                while (w) {
                    bool can = axis == 1 ? (w->ScrollMax.y > 0.0f && !(w->Flags & ImGuiWindowFlags_NoScrollWithMouse)) : (w->ScrollMax.x > 0.0f && t.xwin.GetBool(w->ID, false));
                    if (can) break;
                    w = (w->Flags & ImGuiWindowFlags_ChildWindow) ? w->ParentWindow : NULL;
                }
                if (w) { t.scrolling = true; t.axis = axis; t.target = w; t.last = pos; ImGui::ClearActiveID(); }
                else if (blocked || axis == 1) t.target = NULL;   // decided: this gesture is not a scroll
            }
        }
        if (t.scrolling) {
            ImVec2 d(pos.x - t.last.x, pos.y - t.last.y);
            if (t.axis == 1) ImGui::SetScrollY(t.target, t.target->Scroll.y - d.y); else ImGui::SetScrollX(t.target, t.target->Scroll.x - d.x);
            t.vel = ImVec2(Mix(t.vel.x, d.x / dt, 0.45f), Mix(t.vel.y, d.y / dt, 0.45f));
            if (g.ActiveId != sid) ImGui::SetActiveID(sid, t.target);
            ImGui::KeepAliveID(sid);
        }
        else if (t.swallow && g.ActiveId == sid) ImGui::KeepAliveID(sid);
        t.last = pos;
    } else if (t.tracking) {
        t.tracking = false;
        if (t.swallow) { t.swallow = false; if (!t.scrolling && g.ActiveId == sid) ImGui::ClearActiveID(); }
        if (t.scrolling) {
            t.scrolling = false; if (g.ActiveId == sid) ImGui::ClearActiveID();
            float v = t.axis == 1 ? t.vel.y : t.vel.x;
            t.inertia = fabsf(v) > 60.0f ? t.target : NULL;
        }
    }
    if (!t.scrolling && t.inertia) {
        ImGuiWindow* w = t.inertia;
        if (t.axis == 1) { float y = w->Scroll.y - t.vel.y * dt; ImGui::SetScrollY(w, y); if (y <= 0.0f || y >= w->ScrollMax.y) t.vel.y = 0.0f; t.vel.y *= expf(-friction * dt); if (fabsf(t.vel.y) < 12.0f) t.inertia = NULL; }
        else { float x = w->Scroll.x - t.vel.x * dt; ImGui::SetScrollX(w, x); if (x <= 0.0f || x >= w->ScrollMax.x) t.vel.x = 0.0f; t.vel.x *= expf(-friction * dt); if (fabsf(t.vel.x) < 12.0f) t.inertia = NULL; }
    }
}

// ------------------------------------------------------------------ notifications
enum ToastKind { Toast_Info = 0, Toast_Success, Toast_Warning, Toast_Error };
inline void Notify(const char* text, int kind = Toast_Info, float duration = 3.0f) {
    Toast t; snprintf(t.text, sizeof(t.text), "%s", text); t.kind = kind; t.start = ImGui::GetTime(); t.dur = duration;
    Ctx().toasts.push_back(t);
}
// Call once per frame after all windows. scale: UI scale of the host (1 = sizes in pixels).
inline void RenderNotifications(float scale = 1.0f) {
    Context& c = Ctx(); if (c.toasts.Size == 0) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize; double now = ImGui::GetTime();
    const float pad = 12.0f * scale, margin = 18.0f * scale, wrap = ImMin(320.0f * scale, ds.x - margin * 2.0f - pad * 2.0f - 6.0f * scale), rd = 8.0f * scale, bar = 4.0f * scale;
    float y = ds.y - margin;
    static const ImU32 kcol[4] = { IM_COL32(80, 150, 255, 255), IM_COL32(70, 200, 120, 255), IM_COL32(240, 180, 60, 255), IM_COL32(240, 80, 80, 255) };
    for (int i = c.toasts.Size - 1; i >= 0; i--) {
        Toast& t = c.toasts[i]; float el = (float)(now - t.start);
        if (el > t.dur) { c.toasts.erase(c.toasts.Data + i); continue; }
        float in = Eval(Ease(Ease_OutCubic), Sat(el / 0.25f)), out = 1.0f - Eval(Ease(Ease_InCubic), Sat((el - (t.dur - 0.3f)) / 0.3f));
        float a = in * out;
        ImVec2 ts = ImGui::CalcTextSize(t.text, NULL, false, wrap);
        float w = ts.x + pad * 2 + 6.0f * scale, h = ts.y + pad * 2;
        ImVec2 p0(ds.x - w - margin + (1.0f - in) * 60.0f * scale, y - h), p1(p0.x + w, y);
        Glow(dl, p0, p1, IM_COL32(0, 0, 0, (int)(110 * a)), 14.0f * scale, rd, ImVec2(0, 4 * scale));
        dl->AddRectFilled(p0, p1, IM_COL32(28, 30, 38, (int)(245 * a)), rd);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), MulAlpha(kcol[t.kind & 3], a), rd, ImDrawFlags_RoundCornersLeft);
        dl->AddText(NULL, 0.0f, ImVec2(p0.x + pad + 6.0f * scale, p0.y + pad), IM_COL32(235, 238, 245, (int)(255 * a)), t.text, NULL, wrap);
        dl->AddRectFilled(ImVec2(p0.x + bar, p1.y - 2.0f * scale), ImVec2(p0.x + bar + (w - bar) * (1.0f - Sat(el / t.dur)), p1.y), MulAlpha(kcol[t.kind & 3], 0.6f * a));
        y -= (h + 8.0f * scale) * Sat(a * 1.5f);
    }
}

} // namespace ImX
