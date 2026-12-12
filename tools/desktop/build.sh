#!/bin/sh
# Builds the editor for Linux desktops: the same C++ as the Android app, in a GLFW window.
# Needs g++, libglfw3-dev and OpenGL ES 2 (libgles2-mesa-dev). Run it with:  build/desktop/imforge_desktop
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$root/build/desktop; mkdir -p "$out/obj" "$out/bundle/fonts" "$out/bundle/bundle/imgui/backends" "$out/bundle/bundle/lua" "$out/bundle/bundle/runtime" "$out/bundle/bundle/templates"
ver=$(cat "$root/VERSION")
I="-I$root/editor -I$root/native -I$root/third_party/imgui -I$root/third_party/lua/src -I$root/third_party/miniz -I$root/third_party"
D="-DIMGUI_USER_CONFIG=\"imforge_imconfig.h\" -DIMFORGE_LUA -DIMFORGE_VERSION=\"$ver\""
W="-Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation -Wno-missing-field-initializers"
objs=""
for f in imgui imgui_draw imgui_tables imgui_widgets; do o=$out/obj/$f.o; [ -f "$o" ] || g++ -O1 -c $I $D "$root/third_party/imgui/$f.cpp" -o "$o"; objs="$objs $o"; done
for f in "$root"/third_party/lua/src/*.c; do b=$(basename "$f" .c); [ "$b" = lua ] || [ "$b" = luac ] && continue; o=$out/obj/lua_$b.o; [ -f "$o" ] || gcc -O1 -c -DLUA_USE_POSIX "$f" -o "$o"; objs="$objs $o"; done
[ -f "$out/obj/miniz.o" ] || gcc -O1 -w -c "$root/third_party/miniz/miniz.c" -o "$out/obj/miniz.o"; objs="$objs $out/obj/miniz.o"
for f in editor/editor editor/panels editor/ui editor/doc editor/codegen editor/zipio editor/gfx native/imforge_runtime tools/desktop/main; do
    o=$out/obj/$(basename $f).o; src=$root/$f.cpp
    if [ ! -f "$o" ] || [ -n "$(find "$root/editor" "$root/native" "$root/tools/desktop" -newer "$o" \( -name '*.h' -o -name "$(basename $f).cpp" \) | head -1)" ]; then g++ -std=c++14 -O1 -g -c $W $I $D "$src" -o "$o"; fi
    objs="$objs $o"
done
g++ $objs -o "$out/imforge_desktop" -lglfw -lGLESv2 -ldl -lm -lpthread
# resources, laid out like the app's files directory
cp "$root"/third_party/imgui/misc/fonts/Roboto-Medium.ttf "$root"/third_party/imgui/misc/fonts/DroidSans.ttf "$root"/third_party/imgui/misc/fonts/Karla-Regular.ttf "$root"/third_party/imgui/misc/fonts/Cousine-Regular.ttf "$root"/third_party/fonts/fa-solid-900.ttf "$out/bundle/fonts/"
cp "$root"/third_party/imgui/*.cpp "$root"/third_party/imgui/*.h "$root"/third_party/imgui/LICENSE.txt "$out/bundle/bundle/imgui/"; cp "$root"/third_party/imgui/backends/* "$out/bundle/bundle/imgui/backends/"
cp "$root"/third_party/lua/src/*.c "$root"/third_party/lua/src/*.h "$out/bundle/bundle/lua/"; rm -f "$out/bundle/bundle/lua/lua.c" "$out/bundle/bundle/lua/luac.c"
cp "$root"/native/imx.h "$root"/native/imx_lua.h "$root"/native/imforge_runtime.h "$root"/native/imforge_runtime.cpp "$root"/native/imforge_json.h "$out/bundle/bundle/runtime/"
cp "$root"/export_templates/* "$out/bundle/bundle/templates/"
echo "built $out/imforge_desktop"
