# ImForge

Редактор меню для [Dear ImGui](https://github.com/ocornut/imgui) на Android. Собираете интерфейс пальцем, видите его вживую (превью рисует сам Dear ImGui), экспортируете ZIP с обычным C++ кодом.

**[Скачать APK](https://github.com/iHOWi2/imforge/releases/latest)** · Android 5.0+ · arm64-v8a, armeabi-v7a, x86_64, x86 · *[English below](#english)*

Сам редактор написан на C++ и нарисован тем же Dear ImGui: в APK нет WebView, только `libimforge.so` и тонкая Java-обёртка.

## Что умеет

- **Живое превью.** Нажатие выбирает виджет, окно и «абсолютные» виджеты перетаскиваются, оранжевый уголок меняет размер, щипок масштабирует, перетаскивание пустого места двигает холст. Кнопка ▶ включает режим проверки: меню реагирует на нажатия как настоящее.
- **Портрет и ландшафт.** В портрете панель снизу, в ландшафте справа; границу панели можно тянуть.
- **43 типа виджетов:** окна, панели, строки, сайдбар со страницами, вкладки, таблицы, попапы, меню, кнопки, переключатели, слайдеры, поля ввода, списки, выбор цвета, прогресс, спиннер, бейдж, график, фигуры, блок кода. Плюс готовые блоки и шесть шаблонов проектов.
- **Оформление.** Пресеты тем и генератор темы из пяти цветов, все цвета `ImGuiCol` и все размеры `ImGuiStyle`, переопределение цветов и размеров для отдельного виджета, несколько шрифтов (свои `.ttf`/`.otf`), картинки.
- **Анимации и эффекты.** 26 кривых, включая cubic-bezier с ручками и пружину; плавное наведение, масштаб при нажатии, свечение, появление, циклические эффекты; у окна — анимация открытия, тень, градиент, бегущая рамка, частицы; у текста — градиент, радуга, печатная машинка, волна; анимация смены страниц.
- **Данные и логика.** Переменные (`bool`, `int`, `float`, `string`, `color`), привязка виджетов, условия видимости и блокировки (`aim_enabled && fov > 30`), подстановка в текст `{fov:%.1f}`, действия по нажатию без кода.
- **Свой код.** Lua 5.4 работает прямо в превью (глобальный скрипт, события виджетов, блок кода с `imgui.*` и `draw.*`). C++ пишется в тех же местах и попадает в экспорт как есть.
- **Экспорт в ZIP и импорт обратно.** Проект можно открыть из экспортированного архива или из `.imforge.json`.
- Отмена и повтор, автосохранение, русский и английский интерфейс.

## Что в архиве

| Путь | Что это |
| --- | --- |
| `src/menu.h`, `src/menu.cpp` | Меню как обычный код Dear ImGui: `Menu::ApplyTheme()`, `Menu::LoadFonts()`, `Menu::Draw()`, все переменные в `Menu::state` |
| `src/imx.h` | Один заголовок с анимациями, эффектами и анимированными виджетами |
| `src/menu_fonts.h`, `assets/` | Шрифты (встроенные в код и файлами), картинки |
| `project.imforge.json` | Проект для обратного импорта |
| `example/`, `CMakeLists.txt` | Пример для ПК (GLFW + OpenGL 3), по желанию |
| `runtime/` | JSON-рантайм: рисует файл проекта без генерации кода, по желанию |

```cpp
#include "menu.h"

Menu::ApplyTheme();        // один раз после ImGui::CreateContext()
Menu::LoadFonts(1.0f);     // до первого кадра; на Android передайте плотность экрана

Menu::Draw();              // каждый кадр между ImGui::NewFrame() и ImGui::Render()
if (Menu::state.aim_enabled) { /* ... */ }
```

Экспортированный код собирается без предупреждений с `-Wall -Wextra` и проверен с Dear ImGui 1.89.9, 1.90.9, 1.91.9 и 1.92.5: тесты сравнивают по вершинам то, что рисует сгенерированный C++, с тем, что рисует превью.

Чего нет: C++ из редактора в превью не выполняется (на телефоне нет компилятора) — он только вставляется в экспорт; живая логика в превью пишется на Lua.

## Сборка

APK собирает GitHub Actions при каждом пуше (вкладка Actions → артефакт `ImForge-apk`), а для тегов `v*` прикладывает его к релизу.

Локально, без Gradle — нужны Android SDK (build-tools и одна платформа), NDK, JDK 17, cmake, ninja, zip:

```sh
export ANDROID_HOME=~/android ANDROID_NDK_HOME=~/android/ndk/27.2.12479018
./build.sh                       # build/imforge.apk, четыре ABI
./build.sh out.apk --abis "arm64-v8a"
```

Тот же редактор для Linux (GLFW + OpenGL ES 2), удобно для разработки:

```sh
sudo apt install g++ libglfw3-dev libgles2-mesa-dev
tools/desktop/build.sh && build/desktop/imforge_desktop --size 412x892 --locale ru
```

Тесты:

```sh
tests/run.sh                     # модель документа, генератор кода, совпадение экспорта с превью
tests/compat.sh /path/to/imgui   # то же с другой версией Dear ImGui
python3 tools/uitest.py          # сценарий «как пользователь» на десктопной сборке (нужны ImageMagick и tesseract rus+eng)
```

## Устройство

| Каталог | Что там |
| --- | --- |
| `editor/` | Редактор: интерфейс (`editor.cpp`, `panels.cpp`, `ui.cpp`), модель документа (`doc.cpp`), генератор C++ (`codegen.cpp`), ZIP, рендер GLES2 |
| `native/` | То, что уходит в экспорт: `imx.h`, `imx_lua.h`, JSON-рантайм |
| `app/` | Android: манифест, Java-обёртка, JNI |
| `tools/desktop/` | Хост для ПК и драйвер тестов |
| `export_templates/` | README и пример, которые кладутся в архив |
| `third_party/` | Dear ImGui 1.91.9b, Lua 5.4.7, miniz, stb_image, Font Awesome |

## Лицензия

MIT. Экспортированный код — ваш. Лицензии сторонних библиотек лежат рядом с ними в `third_party/`.

---

## English

A menu editor for [Dear ImGui](https://github.com/ocornut/imgui) that runs on Android. Build the UI with your finger, watch it live (the preview is rendered by Dear ImGui itself), export a ZIP with plain C++.

**[Download the APK](https://github.com/iHOWi2/imforge/releases/latest)** · Android 5.0+ · arm64-v8a, armeabi-v7a, x86_64, x86

The editor is C++ drawn with Dear ImGui: no WebView, just `libimforge.so` and a thin Java host.

- Live preview: tap to select, drag windows, resize by the corner handle, pinch to zoom; a play mode where the menu reacts for real.
- Portrait and landscape layouts.
- 43 widget types, ready-made blocks, six project templates.
- Theme presets and a theme generator, every `ImGuiCol` and `ImGuiStyle` value, per-widget overrides, custom fonts and images.
- Animation: 26 easings (cubic-bezier with handles, spring), hover/press/appear/loop effects, window effects (open animation, shadow, gradient, animated border, particles), text effects, page transitions.
- Variables, bindings, visibility conditions, `{var:%.1f}` in texts, click actions.
- Your own code: Lua 5.4 runs live in the preview; C++ snippets are pasted into the export.
- Export to ZIP (`menu.h`, `menu.cpp`, `imx.h`, fonts, the project file, an optional desktop example and JSON runtime) and import back.
- The interface is in English and Russian.

The exported code compiles cleanly with `-Wall -Wextra` and is tested against Dear ImGui 1.89.9, 1.90.9, 1.91.9 and 1.92.5.

Build: `./build.sh` (Android SDK + NDK, JDK 17, cmake, ninja; no Gradle), or let GitHub Actions do it. Desktop build of the same editor: `tools/desktop/build.sh`. Tests: `tests/run.sh`.

MIT licence. The code you export is yours.
