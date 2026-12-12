// ImGui configuration of the ImForge editor: a failed assertion (for example in a user's Lua script) must never kill the editor.
#pragma once
extern void ImForgeAssertFail(const char* expr, const char* file, int line);
#define IM_ASSERT(_EXPR) do { if (!(_EXPR)) ImForgeAssertFail(#_EXPR, __FILE__, __LINE__); } while (0)
#define IMGUI_DISABLE_DEMO_WINDOWS
#define IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
