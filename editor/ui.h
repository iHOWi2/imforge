// ui.h - the editor's own widget kit: touch-sized controls built on Dear ImGui.
#pragma once
#include "imgui.h"
#include <string>

namespace UI {

struct Palette { ImU32 bg, panel, surface, surfaceHi, border, text, muted, accent, accentHi, danger, ok, warn; };
extern Palette pal;
extern float dp;                 // pixels per dp, including the user's UI scale
extern bool ru;                  // interface language
extern ImFont *fontUI, *fontSmall, *fontMono;
extern int kbdWant;              // set during the frame: 0 none, 1 text, 2 numeric
extern int scrollToActive;       // > 0: the active text field scrolls itself into view

inline const char* TR(const char* en, const char* rus) { return ru ? rus : en; }
inline float D(float v) { return v * dp; }
void BuildFonts(const std::string& fontDir, float density);     // fills the atlas of the current context
void ApplyStyle();

enum ButtonStyle { Btn_Normal = 0, Btn_Primary, Btn_Danger, Btn_Ghost };
bool Button(const char* label, ImVec2 size = ImVec2(0, 0), int style = Btn_Normal, bool enabled = true);
bool IconButton(const char* id, const char* icon, float size = 0.0f, bool active = false, bool enabled = true);
bool TabButton(const char* id, const char* icon, const char* label, bool selected, ImVec2 size);
bool Tile(const char* id, const char* icon, const char* label, ImVec2 size, bool enabled = true);
bool Section(const char* label, bool defaultOpen = true);
void RowLabel(const char* label, float controlWidth = 0.0f);    // label on the left; the next item takes the rest of the row
void Hint(const char* text);
void Heading(const char* text);
bool Toggle(const char* id, bool* v);
bool NumberF(const char* id, float* v, float mn, float mx, float step);
bool NumberI(const char* id, int* v, int mn, int mx);
bool Combo(const char* id, int* v, const char* optionsPipe);    // "A|B|C"
bool Segmented(const char* id, int* v, const char* optionsPipe);
bool InputStr(const char* id, std::string* s, const char* hint = 0, ImGuiInputTextFlags flags = 0);
bool InputLines(const char* id, std::string* s, ImVec2 size, bool mono);
bool ColorField(const char* id, float col[4], bool* present = 0);   // present: optional colour ("auto" when false)
void Swatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float rounding);
// A centred modal sheet with a title bar. Call EndSheet() when BeginSheet() returned true.
bool BeginSheet(const char* title, bool* open, ImVec2 size);
void EndSheet();
void Toast(const char* text, int kind = 0);       // 0 info, 1 success, 2 warning, 3 error
void TextEllipsis(const char* text, float maxWidth, ImU32 col);

} // namespace UI
