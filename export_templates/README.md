# @NAME@

Exported from [ImForge](https://github.com/iHOWi2/imforge), a Dear ImGui menu editor.

| Path | What it is |
| --- | --- |
| `src/menu.h`, `src/menu.cpp` | The menu as plain Dear ImGui code |
| `src/imx.h` | Header-only helpers the menu uses: animation, effects, animated widgets |
| `src/menu_fonts.h` | The fonts as C arrays (when "Embed fonts" was on) |
| `assets/` | Fonts and images of the project |
| `project.imforge.json` | The project. Import it (or this whole zip) in ImForge to keep editing |
| `example/`, `CMakeLists.txt` | A desktop example (GLFW + OpenGL 3), when exported |
| `runtime/` | The JSON runtime, when exported: renders `project.imforge.json` without generated code |

## Use it in your project

Add `src/menu.cpp` to your build and put `src/` on the include path. Dear ImGui 1.89 or newer.

```cpp
#include "menu.h"

// once, after ImGui::CreateContext():
@NS@::ApplyTheme();
@LOAD_FONTS@          // before the first frame; pass your display density as the scale on Android

// every frame, between ImGui::NewFrame() and ImGui::Render():
@NS@::Draw();

// the values of the menu:
if (@NS@::state.some_flag) { /* ... */ }
```

Every variable of the project is a member of `@NS@::State`. Window positions are in the canvas
coordinates you used in the editor (1 unit = 1 pixel); windows marked "Center on screen" follow
the real display size.

`Draw()` calls `ImX::TouchScroll()` unless you turned it off in the project options: dragging
anywhere scrolls, as a touch screen user expects. It needs mouse (touch) position and button events,
which every ImGui platform backend delivers.

Source files are UTF-8. With MSVC, compile with `/utf-8`.

@NOTES@
## Custom code

- C++ you wrote in the editor (events, code blocks, includes, per-frame code) is pasted into `menu.cpp` as is.
- Lua scripts run in the exported menu when "Lua scripts" was on. They see the variables as `vars.name`
  and the API in `src/imx_lua.h` (`imgui.*`, `draw.*`, `notify`, `rgba`, `hsv`).

## The JSON runtime (optional)

Instead of generated code, `runtime/` can render the project file directly, exactly as the editor's preview does:

```cpp
#include "imforge_runtime.h"
#include "project_json.h"

ImForge::Project* ui = ImForge::Load(kImForgeProject, NULL);
ImForge::BuildFonts(ui, "assets/", 1.0f);   // before the font atlas is built
ImForge::ApplyTheme(ui);
// every frame:
ImForge::Render(ui);
bool* flag = ImForge::Bool(ui, "some_flag");
```

Compile `runtime/imforge_runtime.cpp` with it; define `IMFORGE_LUA` and add Lua 5.4 for scripts.

## Licences

Generated code: yours. `imx.h`, `imx_lua.h`, the runtime: MIT. Dear ImGui: MIT. Lua: MIT.
The bundled fonts keep their own licences (Roboto, Droid Sans, Cousine: Apache 2.0; Karla: OFL).
