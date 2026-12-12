#!/bin/sh
# Builds the desktop harness (Linux: needs g++, libglfw3-dev, OpenGL).
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$root/build/desktop; mkdir -p "$out/obj"
I="-I$root/third_party/imgui -I$root/third_party/imgui/backends -I$root/third_party/lua/src -I$root/native"
objs=""
for f in imgui imgui_draw imgui_tables imgui_widgets backends/imgui_impl_glfw backends/imgui_impl_opengl3; do
  o=$out/obj/$(basename $f).o; [ -f "$o" ] || g++ -O1 -c $I "$root/third_party/imgui/$f.cpp" -o "$o"; objs="$objs $o"
done
for f in "$root"/third_party/lua/src/*.c; do
  b=$(basename "$f" .c); [ "$b" = lua ] || [ "$b" = luac ] && continue
  o=$out/obj/lua_$b.o; [ -f "$o" ] || gcc -O1 -c -DLUA_USE_POSIX "$f" -o "$o"; objs="$objs $o"
done
g++ -O1 -g -std=c++11 -Wall -Wextra -Wno-unused-parameter -DIMFORGE_LUA $I "$root/native/imforge_runtime.cpp" "$root/tools/desktop/main.cpp" $objs -o "$out/imforge_desktop" -lglfw -lGL -ldl -lm
echo "built $out/imforge_desktop"
