// imforge_runtime.h - loads an ImForge project (JSON) and renders it with Dear ImGui.
// This is the exact code the ImForge editor uses for its live preview, so a project rendered
// through it looks and behaves 1:1 like in the editor.
//
//   ImForge::Project* ui = ImForge::Load(json_text, &error);
//   ImForge::BuildFonts(ui, "assets/", 1.0f);      // before the font atlas is built (optional)
//   ImForge::ApplyTheme(ui);
//   ... every frame, between ImGui::NewFrame() and ImGui::Render():
//   ImForge::Render(ui);
//   bool* aimbot = ImForge::Bool(ui, "aimbot");     // variables are owned by the project
//
// Define IMFORGE_LUA to enable Lua scripting (needs Lua 5.4 + imx_lua.h). License: MIT.
#pragma once
#include "imgui.h"
#include <string>
#include <vector>

namespace ImForge {

struct Project;

struct Host {
    void (*log)(const char* msg);
    // Returns a texture for an image asset ("assets/logo.png"), or 0 when it is not available.
    ImTextureID (*loadImage)(const char* src, int* w, int* h);
    // Called for events without Lua code: kind is "click" or "change".
    void (*event)(const char* node_id, const char* kind);
    Host() : log(0), loadImage(0), event(0) {}
};

struct FontSpec { std::string id, name, file; float size; bool cyrillic, latinExt; ImFont* font; };
struct NodeRect { std::string id; ImVec2 min, max, clipMin, clipMax; ImGuiID rootWindow; bool isWindow; float area; };

Project* Load(const char* json, std::string* error, Project* previous = 0);
void Destroy(Project* p);
void SetHost(Project* p, const Host& host);
void ApplyTheme(Project* p);
void Render(Project* p);

// Fonts: either call BuildFonts(), or walk Fonts() yourself and report the result with SetFont().
std::vector<FontSpec>& Fonts(Project* p);
void BuildFonts(Project* p, const char* asset_dir, float density = 1.0f);
void SetFont(Project* p, const char* id, ImFont* font);
const char* DefaultFontId(Project* p);

// Variables (pointers stay valid until Destroy).
bool* Bool(Project* p, const char* name);
int* Int(Project* p, const char* name);
float* Float(Project* p, const char* name);
std::string* String(Project* p, const char* name);
float* Color(Project* p, const char* name);   // float[4]
void GetCanvas(Project* p, float* w, float* h, float bg[4], int* bg_kind);

// ---- style tables (shared with the editor and the code generator)
int StyleFieldCount();                                  // members of ImGuiStyle a theme may set
const char* StyleFieldName(int i);
int StyleFieldComponents(int i);                        // 1: float, 2: ImVec2
float* StyleFieldPtr(ImGuiStyle* style, int i);
int StyleFieldMinVersion(int i);                        // IMGUI_VERSION_NUM that introduced the member
int StyleVarCount();                                    // ImGuiStyleVar_ values usable as per-widget overrides
const char* StyleVarName(int i);
int StyleVarComponents(int i);

// ---- editor support
void SetEditMode(Project* p, bool edit);
void SetSelection(Project* p, const char* node_id);
const std::vector<NodeRect>& Rects(Project* p);
const NodeRect* FindRect(Project* p, const char* node_id);
const char* HitTest(Project* p, ImVec2 pos);                      // "" when nothing was hit
bool GetNodeGeom(Project* p, const char* node_id, float* x, float* y, float* w, float* h, bool* is_window, bool* is_abs);
void SetNodeGeom(Project* p, const char* node_id, float x, float y, float w, float h);

} // namespace ImForge
