// imx_lua.h - sandboxed Lua 5.4 scripting for Dear ImGui menus (part of the ImForge runtime).
// Header-only. Include in ONE .cpp file. Needs the Lua 5.4 headers and imx.h.
//   lua_State* L = ImXLua::Create();
//   ImXLua::BindFloat("fov", &fov);            // scripts see it as vars.fov
//   ImXLua::Run(L, "my_chunk", "imgui.text('fov = ' .. vars.fov)");
#pragma once
#include "imx.h"
extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}
#include <string>
#include <map>
#include <vector>

// Many bindings take no arguments and do not touch the Lua state.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4100)
#endif

namespace ImXLua {

enum VarType { Var_Bool = 0, Var_Int, Var_Float, Var_CString, Var_Color, Var_StdString };
struct VarRef { int type; void* ptr; int size; };
struct Registry {
    std::map<std::string, VarRef> vars;
    std::map<std::string, std::string> lastError;
    void (*logger)(const char*);
    int drawLayer;     // 0 window, 1 foreground, 2 background
    Registry() : logger(NULL), drawLayer(0) {}
};
inline Registry& Reg() { static Registry r; return r; }
inline void SetLogger(void (*fn)(const char*)) { Reg().logger = fn; }
inline void Log(const char* msg) { if (Reg().logger) Reg().logger(msg); else printf("%s\n", msg); }
inline void BindBool(const char* n, bool* p) { VarRef r = { Var_Bool, p, 0 }; Reg().vars[n] = r; }
inline void BindInt(const char* n, int* p) { VarRef r = { Var_Int, p, 0 }; Reg().vars[n] = r; }
inline void BindFloat(const char* n, float* p) { VarRef r = { Var_Float, p, 0 }; Reg().vars[n] = r; }
inline void BindString(const char* n, char* p, int size) { VarRef r = { Var_CString, p, size }; Reg().vars[n] = r; }
inline void BindStdString(const char* n, std::string* p) { VarRef r = { Var_StdString, p, 0 }; Reg().vars[n] = r; }
inline void BindColor(const char* n, float* rgba) { VarRef r = { Var_Color, rgba, 0 }; Reg().vars[n] = r; }
inline void UnbindAll() { Reg().vars.clear(); }

inline ImU32 ToCol(lua_State* L, int idx, ImU32 def = IM_COL32_WHITE) { return lua_isnoneornil(L, idx) ? def : (ImU32)(lua_Integer)luaL_checknumber(L, idx); }
inline float OptF(lua_State* L, int idx, float def) { return (float)luaL_optnumber(L, idx, def); }
inline float F(lua_State* L, int idx) { return (float)luaL_checknumber(L, idx); }
inline ImDrawList* DL() { int l = Reg().drawLayer; return l == 1 ? ImGui::GetForegroundDrawList() : (l == 2 ? ImGui::GetBackgroundDrawList() : ImGui::GetWindowDrawList()); }
inline int StyleColIndex(lua_State* L, int idx) {
    if (lua_type(L, idx) == LUA_TNUMBER) { int i = (int)lua_tointeger(L, idx); return i < 0 || i >= ImGuiCol_COUNT ? 0 : i; }
    const char* n = luaL_checkstring(L, idx);
    for (int i = 0; i < ImGuiCol_COUNT; i++) if (strcmp(ImGui::GetStyleColorName(i), n) == 0) return i;
    return luaL_error(L, "unknown style colour '%s'", n);
}

// ---- vars proxy
inline int l_vars_index(lua_State* L) {
    const char* k = luaL_checkstring(L, 2);
    std::map<std::string, VarRef>::iterator it = Reg().vars.find(k);
    if (it == Reg().vars.end()) { lua_pushnil(L); return 1; }
    VarRef& r = it->second;
    switch (r.type) {
    case Var_Bool: lua_pushboolean(L, *(bool*)r.ptr); break;
    case Var_Int: lua_pushinteger(L, *(int*)r.ptr); break;
    case Var_Float: lua_pushnumber(L, *(float*)r.ptr); break;
    case Var_CString: lua_pushstring(L, (const char*)r.ptr); break;
    case Var_StdString: lua_pushstring(L, ((std::string*)r.ptr)->c_str()); break;
    case Var_Color: { float* c = (float*)r.ptr; lua_pushinteger(L, (lua_Integer)ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3]))); break; }
    default: lua_pushnil(L);
    }
    return 1;
}
inline int l_vars_newindex(lua_State* L) {
    const char* k = luaL_checkstring(L, 2);
    std::map<std::string, VarRef>::iterator it = Reg().vars.find(k);
    if (it == Reg().vars.end()) return luaL_error(L, "unknown variable 'vars.%s' (add it in the Variables panel)", k);
    VarRef& r = it->second;
    switch (r.type) {
    case Var_Bool: *(bool*)r.ptr = lua_toboolean(L, 3) != 0; break;
    case Var_Int: *(int*)r.ptr = (int)luaL_checknumber(L, 3); break;
    case Var_Float: *(float*)r.ptr = (float)luaL_checknumber(L, 3); break;
    case Var_CString: { const char* s = luaL_checkstring(L, 3); if (r.size > 0) snprintf((char*)r.ptr, (size_t)r.size, "%s", s); break; }
    case Var_StdString: *(std::string*)r.ptr = luaL_checkstring(L, 3); break;
    case Var_Color: { ImVec4 c = ImGui::ColorConvertU32ToFloat4((ImU32)(lua_Integer)luaL_checknumber(L, 3)); float* f = (float*)r.ptr; f[0] = c.x; f[1] = c.y; f[2] = c.z; f[3] = c.w; break; }
    }
    return 0;
}

// ---- globals
inline int l_print(lua_State* L) {
    std::string out; int n = lua_gettop(L);
    for (int i = 1; i <= n; i++) { size_t len; const char* s = luaL_tolstring(L, i, &len); if (i > 1) out += "\t"; out.append(s, len); lua_pop(L, 1); }
    Log(out.c_str()); return 0;
}
inline int l_rgba(lua_State* L) {
    int r = (int)F(L, 1), g = (int)F(L, 2), b = (int)F(L, 3), a = (int)OptF(L, 4, 255);
    lua_pushinteger(L, (lua_Integer)IM_COL32(r & 255, g & 255, b & 255, a & 255)); return 1;
}
inline int l_hsv(lua_State* L) {
    float r, g, b; ImGui::ColorConvertHSVtoRGB(F(L, 1) - floorf(F(L, 1)), F(L, 2), F(L, 3), r, g, b);
    lua_pushinteger(L, (lua_Integer)ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, OptF(L, 4, 1.0f)))); return 1;
}
inline int l_notify(lua_State* L) {
    const char* kind = luaL_optstring(L, 2, "info"); int k = 0;
    if (!strcmp(kind, "success")) k = 1; else if (!strcmp(kind, "warning")) k = 2; else if (!strcmp(kind, "error")) k = 3;
    ImX::Notify(luaL_checkstring(L, 1), k, OptF(L, 3, 3.0f)); return 0;
}

// ---- imgui.*
#define IMXL(name) inline int g_##name(lua_State* L)
IMXL(text) { ImGui::TextUnformatted(luaL_checkstring(L, 1)); return 0; }
IMXL(textColored) { ImGui::PushStyleColor(ImGuiCol_Text, ToCol(L, 1)); ImGui::TextUnformatted(luaL_checkstring(L, 2)); ImGui::PopStyleColor(); return 0; }
IMXL(textDisabled) { ImGui::TextDisabled("%s", luaL_checkstring(L, 1)); return 0; }
IMXL(textWrapped) { ImGui::TextWrapped("%s", luaL_checkstring(L, 1)); return 0; }
IMXL(bulletText) { ImGui::BulletText("%s", luaL_checkstring(L, 1)); return 0; }
IMXL(button) { lua_pushboolean(L, ImGui::Button(luaL_checkstring(L, 1), ImVec2(OptF(L, 2, 0), OptF(L, 3, 0)))); return 1; }
IMXL(smallButton) { lua_pushboolean(L, ImGui::SmallButton(luaL_checkstring(L, 1))); return 1; }
IMXL(invisibleButton) { float w = F(L, 2), h = F(L, 3); lua_pushboolean(L, ImGui::InvisibleButton(luaL_checkstring(L, 1), ImVec2(w < 1 ? 1 : w, h < 1 ? 1 : h))); return 1; }
IMXL(checkbox) { bool v = lua_toboolean(L, 2) != 0; bool ch = ImGui::Checkbox(luaL_checkstring(L, 1), &v); lua_pushboolean(L, v); lua_pushboolean(L, ch); return 2; }
IMXL(toggle) { bool v = lua_toboolean(L, 2) != 0; bool ch = ImX::Toggle(luaL_checkstring(L, 1), &v); lua_pushboolean(L, v); lua_pushboolean(L, ch); return 2; }
IMXL(radioButton) { lua_pushboolean(L, ImGui::RadioButton(luaL_checkstring(L, 1), lua_toboolean(L, 2) != 0)); return 1; }
IMXL(sliderFloat) { float v = F(L, 2); bool ch = ImGui::SliderFloat(luaL_checkstring(L, 1), &v, F(L, 3), F(L, 4), "%.3f"); lua_pushnumber(L, v); lua_pushboolean(L, ch); return 2; }
IMXL(sliderInt) { int v = (int)F(L, 2); bool ch = ImGui::SliderInt(luaL_checkstring(L, 1), &v, (int)F(L, 3), (int)F(L, 4)); lua_pushinteger(L, v); lua_pushboolean(L, ch); return 2; }
IMXL(dragFloat) { float v = F(L, 2); bool ch = ImGui::DragFloat(luaL_checkstring(L, 1), &v, OptF(L, 3, 1.0f), OptF(L, 4, 0), OptF(L, 5, 0)); lua_pushnumber(L, v); lua_pushboolean(L, ch); return 2; }
IMXL(inputText) { char buf[512]; snprintf(buf, sizeof(buf), "%s", luaL_optstring(L, 2, "")); bool ch = ImGui::InputText(luaL_checkstring(L, 1), buf, sizeof(buf)); lua_pushstring(L, buf); lua_pushboolean(L, ch); return 2; }
IMXL(combo) {
    int v = (int)F(L, 2) - 1; luaL_checktype(L, 3, LUA_TTABLE);
    std::string items; int n = (int)lua_rawlen(L, 3);
    for (int i = 1; i <= n; i++) { lua_rawgeti(L, 3, i); const char* s = lua_tostring(L, -1); items += s ? s : ""; items.push_back('\0'); lua_pop(L, 1); }
    items.push_back('\0');
    bool ch = ImGui::Combo(luaL_checkstring(L, 1), &v, items.c_str()); lua_pushinteger(L, v + 1); lua_pushboolean(L, ch); return 2;
}
IMXL(colorEdit) { ImVec4 c = ImGui::ColorConvertU32ToFloat4(ToCol(L, 2)); bool ch = ImGui::ColorEdit4(luaL_checkstring(L, 1), &c.x, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar); lua_pushinteger(L, (lua_Integer)ImGui::ColorConvertFloat4ToU32(c)); lua_pushboolean(L, ch); return 2; }
IMXL(progressBar) { ImGui::ProgressBar(F(L, 1), ImVec2(OptF(L, 2, -FLT_MIN), OptF(L, 3, 0)), lua_isnoneornil(L, 4) ? NULL : lua_tostring(L, 4)); return 0; }
IMXL(selectable) { lua_pushboolean(L, ImGui::Selectable(luaL_checkstring(L, 1), lua_toboolean(L, 2) != 0)); return 1; }
IMXL(collapsingHeader) { lua_pushboolean(L, ImGui::CollapsingHeader(luaL_checkstring(L, 1))); return 1; }
IMXL(treeNode) { lua_pushboolean(L, ImGui::TreeNode(luaL_checkstring(L, 1))); return 1; }
IMXL(treePop) { ImGui::TreePop(); return 0; }
IMXL(sameLine) { ImGui::SameLine(OptF(L, 1, 0), OptF(L, 2, -1)); return 0; }
IMXL(separator) { ImGui::Separator(); return 0; }
IMXL(separatorText) { ImX::SeparatorText(luaL_checkstring(L, 1)); return 0; }
IMXL(spacing) { ImGui::Spacing(); return 0; }
IMXL(newLine) { ImGui::NewLine(); return 0; }
IMXL(dummy) { ImGui::Dummy(ImVec2(F(L, 1), F(L, 2))); return 0; }
IMXL(indent) { ImGui::Indent(OptF(L, 1, 0)); return 0; }
IMXL(unindent) { ImGui::Unindent(OptF(L, 1, 0)); return 0; }
IMXL(beginGroup) { ImGui::BeginGroup(); return 0; }
IMXL(endGroup) { ImGui::EndGroup(); return 0; }
IMXL(beginChild) { lua_pushboolean(L, ImGui::BeginChild(luaL_checkstring(L, 1), ImVec2(OptF(L, 2, 0), OptF(L, 3, 0)), lua_toboolean(L, 4) != 0)); return 1; }
IMXL(endChild) { ImGui::EndChild(); return 0; }
IMXL(beginWindow) { lua_pushboolean(L, ImGui::Begin(luaL_checkstring(L, 1), NULL, (ImGuiWindowFlags)luaL_optinteger(L, 2, 0))); return 1; }
IMXL(endWindow) { ImGui::End(); return 0; }
IMXL(setNextWindowPos) { ImGui::SetNextWindowPos(ImVec2(F(L, 1), F(L, 2)), (ImGuiCond)luaL_optinteger(L, 3, 0)); return 0; }
IMXL(setNextWindowSize) { ImGui::SetNextWindowSize(ImVec2(F(L, 1), F(L, 2)), (ImGuiCond)luaL_optinteger(L, 3, 0)); return 0; }
IMXL(setNextItemWidth) { ImGui::SetNextItemWidth(F(L, 1)); return 0; }
IMXL(pushStyleColor) { ImGui::PushStyleColor(StyleColIndex(L, 1), ToCol(L, 2)); return 0; }
IMXL(popStyleColor) { ImGui::PopStyleColor((int)luaL_optinteger(L, 1, 1)); return 0; }
IMXL(pushID) { if (lua_type(L, 1) == LUA_TNUMBER) ImGui::PushID((int)lua_tointeger(L, 1)); else ImGui::PushID(luaL_checkstring(L, 1)); return 0; }
IMXL(popID) { ImGui::PopID(); return 0; }
IMXL(getWindowPos) { ImVec2 p = ImGui::GetWindowPos(); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(getWindowSize) { ImVec2 p = ImGui::GetWindowSize(); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(getCursorScreenPos) { ImVec2 p = ImGui::GetCursorScreenPos(); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(setCursorScreenPos) { ImGui::SetCursorScreenPos(ImVec2(F(L, 1), F(L, 2))); return 0; }
IMXL(getCursorPos) { ImVec2 p = ImGui::GetCursorPos(); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(setCursorPos) { ImGui::SetCursorPos(ImVec2(F(L, 1), F(L, 2))); return 0; }
IMXL(getContentRegionAvail) { ImVec2 p = ImGui::GetContentRegionAvail(); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(getItemRect) { ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(); lua_pushnumber(L, a.x); lua_pushnumber(L, a.y); lua_pushnumber(L, b.x); lua_pushnumber(L, b.y); return 4; }
IMXL(getMousePos) { ImVec2 p = ImGui::GetIO().MousePos; lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(isMouseDown) { lua_pushboolean(L, ImGui::IsMouseDown((int)luaL_optinteger(L, 1, 0))); return 1; }
IMXL(getDisplaySize) { ImVec2 p = ImGui::GetIO().DisplaySize; lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(calcTextSize) { ImVec2 p = ImGui::CalcTextSize(luaL_checkstring(L, 1)); lua_pushnumber(L, p.x); lua_pushnumber(L, p.y); return 2; }
IMXL(getTime) { lua_pushnumber(L, ImGui::GetTime()); return 1; }
IMXL(getDeltaTime) { lua_pushnumber(L, ImGui::GetIO().DeltaTime); return 1; }
IMXL(getFrameHeight) { lua_pushnumber(L, ImGui::GetFrameHeight()); return 1; }
IMXL(getFontSize) { lua_pushnumber(L, ImGui::GetFontSize()); return 1; }
IMXL(getStyleColor) { lua_pushinteger(L, (lua_Integer)ImGui::GetColorU32(StyleColIndex(L, 1), OptF(L, 2, 1.0f))); return 1; }
IMXL(isItemHovered) { lua_pushboolean(L, ImGui::IsItemHovered()); return 1; }
IMXL(isItemActive) { lua_pushboolean(L, ImGui::IsItemActive()); return 1; }
IMXL(isItemClicked) { lua_pushboolean(L, ImGui::IsItemClicked((int)luaL_optinteger(L, 1, 0))); return 1; }
IMXL(setTooltip) { ImGui::SetTooltip("%s", luaL_checkstring(L, 1)); return 0; }
IMXL(openPopup) { ImGui::OpenPopup(luaL_checkstring(L, 1)); return 0; }
IMXL(closeCurrentPopup) { ImGui::CloseCurrentPopup(); return 0; }
IMXL(beginPopup) { lua_pushboolean(L, ImGui::BeginPopup(luaL_checkstring(L, 1))); return 1; }
IMXL(endPopup) { ImGui::EndPopup(); return 0; }
IMXL(spinner) { ImX::Spinner(luaL_checkstring(L, 1), OptF(L, 2, 10), OptF(L, 3, 3), lua_isnoneornil(L, 4) ? 0 : ToCol(L, 4)); return 0; }
IMXL(badge) { ImX::Badge(luaL_checkstring(L, 1), lua_isnoneornil(L, 2) ? 0 : ToCol(L, 2), lua_isnoneornil(L, 3) ? 0 : ToCol(L, 3)); return 0; }
IMXL(textFx) {
    const char* fx = luaL_optstring(L, 2, "gradient"); static const char* const names[] = { "none", "gradient", "rainbow", "glow", "shadow", "typewriter", "wave", "pulse" };
    int k = 1; for (int i = 0; i < 8; i++) if (!strcmp(names[i], fx)) k = i;
    ImX::TextFx(luaL_checkstring(L, 1), k, lua_isnoneornil(L, 3) ? 0 : ToCol(L, 3), lua_isnoneornil(L, 4) ? 0 : ToCol(L, 4), OptF(L, 5, 1.0f)); return 0;
}
IMXL(tween) { lua_pushnumber(L, ImX::Tween(ImX::Hash(luaL_checkstring(L, 1), 0x4c5541), F(L, 2), OptF(L, 3, 0.3f), ImX::Ease(ImX::EaseTypeFromName(luaL_optstring(L, 4, "outCubic"))))); return 1; }
IMXL(ease) { lua_pushnumber(L, ImX::Eval(ImX::Ease(ImX::EaseTypeFromName(luaL_checkstring(L, 1))), F(L, 2))); return 1; }

// ---- draw.*
#define DRWL(name) inline int d_##name(lua_State* L)
DRWL(layer) { const char* s = luaL_optstring(L, 1, "window"); Reg().drawLayer = !strcmp(s, "foreground") ? 1 : (!strcmp(s, "background") ? 2 : 0); return 0; }
DRWL(line) { DL()->AddLine(ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ToCol(L, 5), OptF(L, 6, 1.0f)); return 0; }
DRWL(rect) { DL()->AddRect(ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ToCol(L, 5), OptF(L, 6, 0), 0, OptF(L, 7, 1.0f)); return 0; }
DRWL(rectFilled) { DL()->AddRectFilled(ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ToCol(L, 5), OptF(L, 6, 0)); return 0; }
DRWL(gradient) { ImX::GradientRect(DL(), ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ToCol(L, 5), ToCol(L, 6), OptF(L, 7, 0), OptF(L, 8, 0)); return 0; }
DRWL(glow) { ImX::Glow(DL(), ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ToCol(L, 5), OptF(L, 6, 12), OptF(L, 7, 0)); return 0; }
DRWL(circle) { DL()->AddCircle(ImVec2(F(L, 1), F(L, 2)), F(L, 3), ToCol(L, 4), 0, OptF(L, 5, 1.0f)); return 0; }
DRWL(circleFilled) { DL()->AddCircleFilled(ImVec2(F(L, 1), F(L, 2)), F(L, 3), ToCol(L, 4)); return 0; }
DRWL(triangleFilled) { DL()->AddTriangleFilled(ImVec2(F(L, 1), F(L, 2)), ImVec2(F(L, 3), F(L, 4)), ImVec2(F(L, 5), F(L, 6)), ToCol(L, 7)); return 0; }
DRWL(text) { DL()->AddText(ImVec2(F(L, 1), F(L, 2)), ToCol(L, 3), luaL_checkstring(L, 4)); return 0; }

inline void CountHook(lua_State* L, lua_Debug*) { luaL_error(L, "script stopped: too many instructions (infinite loop?)"); }

// Creates a sandboxed state: no io / os / package / debug, no bytecode loading.
inline lua_State* Create() {
    lua_State* L = luaL_newstate(); if (!L) return NULL;
    static const luaL_Reg libs[] = { { LUA_GNAME, luaopen_base }, { LUA_TABLIBNAME, luaopen_table }, { LUA_STRLIBNAME, luaopen_string }, { LUA_MATHLIBNAME, luaopen_math }, { LUA_UTF8LIBNAME, luaopen_utf8 }, { LUA_COLIBNAME, luaopen_coroutine }, { NULL, NULL } };
    for (const luaL_Reg* l = libs; l->func; l++) { luaL_requiref(L, l->name, l->func, 1); lua_pop(L, 1); }
    static const char* const banned[] = { "dofile", "loadfile", "load", "loadstring", "require", "collectgarbage", NULL };
    for (int i = 0; banned[i]; i++) { lua_pushnil(L); lua_setglobal(L, banned[i]); }
    lua_register(L, "print", l_print); lua_register(L, "log", l_print);
    lua_register(L, "rgba", l_rgba); lua_register(L, "hsv", l_hsv); lua_register(L, "notify", l_notify);
#define R(n) { #n, g_##n }
    static const luaL_Reg im[] = { R(text), R(textColored), R(textDisabled), R(textWrapped), R(bulletText), R(button), R(smallButton), R(invisibleButton), R(checkbox), R(toggle), R(radioButton),
        R(sliderFloat), R(sliderInt), R(dragFloat), R(inputText), R(combo), R(colorEdit), R(progressBar), R(selectable), R(collapsingHeader), R(treeNode), R(treePop), R(sameLine), R(separator),
        R(separatorText), R(spacing), R(newLine), R(dummy), R(indent), R(unindent), R(beginGroup), R(endGroup), R(beginChild), R(endChild), R(beginWindow), R(endWindow), R(setNextWindowPos),
        R(setNextWindowSize), R(setNextItemWidth), R(pushStyleColor), R(popStyleColor), R(pushID), R(popID), R(getWindowPos), R(getWindowSize), R(getCursorScreenPos), R(setCursorScreenPos),
        R(getCursorPos), R(setCursorPos), R(getContentRegionAvail), R(getItemRect), R(getMousePos), R(isMouseDown), R(getDisplaySize), R(calcTextSize), R(getTime), R(getDeltaTime), R(getFrameHeight),
        R(getFontSize), R(getStyleColor), R(isItemHovered), R(isItemActive), R(isItemClicked), R(setTooltip), R(openPopup), R(closeCurrentPopup), R(beginPopup), R(endPopup), R(spinner), R(badge),
        R(textFx), R(tween), R(ease), { NULL, NULL } };
#undef R
    luaL_newlib(L, im); lua_setglobal(L, "imgui");
#define R(n) { #n, d_##n }
    static const luaL_Reg dr[] = { R(layer), R(line), R(rect), R(rectFilled), R(gradient), R(glow), R(circle), R(circleFilled), R(triangleFilled), R(text), { NULL, NULL } };
#undef R
    luaL_newlib(L, dr); lua_setglobal(L, "draw");
    lua_newtable(L); lua_newtable(L);
    lua_pushcfunction(L, l_vars_index); lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, l_vars_newindex); lua_setfield(L, -2, "__newindex");
    lua_setmetatable(L, -2); lua_setglobal(L, "vars");
    lua_newtable(L); lua_setfield(L, LUA_REGISTRYINDEX, "imx_chunks");
    return L;
}
inline void ClearCache(lua_State* L) { lua_newtable(L); lua_setfield(L, LUA_REGISTRYINDEX, "imx_chunks"); Reg().lastError.clear(); }
inline void ReportError(const char* name, const char* msg) {
    std::string& last = Reg().lastError[name];
    if (last == msg) return;
    last = msg; std::string line = std::string("[lua] ") + name + ": " + msg; Log(line.c_str());
}
inline bool Protected(lua_State* L, const char* name, int nargs) {
#if IMGUI_VERSION_NUM >= 19130
    ImGuiErrorRecoveryState rs; bool in_frame = ImGui::GetCurrentContext() && ImGui::GetCurrentContext()->WithinFrameScope;
    if (in_frame) ImGui::ErrorRecoveryStoreState(&rs);
#endif
    Reg().drawLayer = 0;
    lua_sethook(L, CountHook, LUA_MASKCOUNT, 20000000);
    int rc = lua_pcall(L, nargs, 0, 0);
    lua_sethook(L, NULL, 0, 0);
    if (rc == LUA_OK) { std::map<std::string, std::string>::iterator it = Reg().lastError.find(name); if (it != Reg().lastError.end()) Reg().lastError.erase(it); return true; }
    const char* msg = lua_tostring(L, -1); ReportError(name, msg ? msg : "error"); lua_pop(L, 1);
#if IMGUI_VERSION_NUM >= 19130
    if (in_frame) ImGui::ErrorRecoveryTryToRecoverState(&rs);
#endif
    return false;
}
// Compiles (once, cached by name) and runs a chunk. Errors are logged, never thrown.
inline bool Run(lua_State* L, const char* name, const char* code) {
    if (!L || !code || !*code) return true;
    lua_getfield(L, LUA_REGISTRYINDEX, "imx_chunks");
    lua_getfield(L, -1, name);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        if (luaL_loadbufferx(L, code, strlen(code), name, "t") != LUA_OK) {
            const char* msg = lua_tostring(L, -1); ReportError(name, msg ? msg : "syntax error"); lua_pop(L, 2);
            return false;
        }
        lua_pushvalue(L, -1); lua_setfield(L, -3, name);
    }
    lua_remove(L, -2);
    return Protected(L, name, 0);
}
// Calls a global function if it exists (e.g. "frame").
inline bool CallGlobal(lua_State* L, const char* fn) {
    if (!L) return false;
    lua_getglobal(L, fn);
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return false; }
    return Protected(L, fn, 0);
}

} // namespace ImXLua

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif
