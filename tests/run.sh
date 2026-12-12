#!/bin/sh
# Builds and runs the tests: document model, code generation, and "exported C++ draws exactly what the editor preview draws".
#   tests/run.sh [imgui-dir]      (default: third_party/imgui)
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); cd "$root"
imgui=${1:-$root/third_party/imgui}
tag=$(basename "$imgui"); out=$root/build/tests/$tag; mkdir -p "$out/obj" "$out/cg" "$root/build/bundle/bundle/runtime" "$root/build/bundle/bundle/templates"
cp native/imx.h native/imx_lua.h native/imforge_runtime.h native/imforge_runtime.cpp native/imforge_json.h build/bundle/bundle/runtime/
cp export_templates/* build/bundle/bundle/templates/
W="-Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter -Wno-misleading-indentation"
objs=""
for f in imgui imgui_draw imgui_tables imgui_widgets; do o=$out/obj/$f.o; [ -f "$o" ] || g++ -O1 -c -I"$imgui" "$imgui/$f.cpp" -o "$o"; objs="$objs $o"; done
luao=""
for f in third_party/lua/src/*.c; do b=$(basename "$f" .c); [ "$b" = lua ] || [ "$b" = luac ] && continue; o=$root/build/tests/lua_$b.o; [ -f "$o" ] || gcc -O1 -c -DLUA_USE_POSIX "$f" -o "$o"; luao="$luao $o"; done
[ -f build/tests/miniz.o ] || gcc -O1 -w -c third_party/miniz/miniz.c -o build/tests/miniz.o
I="-Inative -Ieditor -I$imgui -Ithird_party/miniz -Ithird_party/lua/src"
g++ -std=c++11 -g $W $I tests/doc_test.cpp editor/doc.cpp -o "$out/doc_test" && "$out/doc_test" | tail -1
g++ -std=c++11 -g $W $I tests/codegen_test.cpp editor/codegen.cpp editor/doc.cpp editor/zipio.cpp native/imforge_runtime.cpp build/tests/miniz.o $objs -o "$out/codegen_test"
rm -rf "$out/cg"; mkdir -p "$out/cg"
"$out/codegen_test" build/bundle third_party/imgui/misc/fonts "$out/cg" >"$out/codegen.log" || { cat "$out/codegen.log"; exit 1; }
g++ -std=c++11 -O1 -c -DIMFORGE_LUA $W $I native/imforge_runtime.cpp -o "$out/obj/runtime.o"
fail=0
for zip in "$out"/cg/*.zip; do
    n=$(basename "$zip" .zip); d=$out/cg/$n; mkdir -p "$d"; (cd "$d" && unzip -qo "$zip")
    src=$(ls -d "$d"/*/src); proj=$(ls "$d"/*/project.imforge.json); defs=""
    case $n in *b) defs="-DNS=MyMenu -DFILE_FONTS" ;; esac
    if g++ -std=c++11 -O1 -Wall -Wextra $defs -I"$src" -I"$imgui" -Inative -Ithird_party/lua/src "$src/menu.cpp" tests/export_main.cpp "$out/obj/runtime.o" $objs $luao -o "$d/parity" -ldl -lm 2>"$d/build.log"; then
        if [ -s "$d/build.log" ]; then echo "$n: compiler warnings:"; head -5 "$d/build.log"; fail=1; fi
        if res=$("$d/parity" "$proj" "$(dirname "$proj")/assets/" 2>"$d/run.log"); then echo "$n: $(echo "$res" | tail -1) ($(echo "$res" | head -1 | cut -d'|' -f1))"; else echo "$n: $res"; head -5 "$d/run.log"; fail=1; fi
    else echo "$n: BUILD FAILED"; grep -E "error" "$d/build.log" | head -8; fail=1; fi
done
[ $fail = 0 ] && echo "all export tests passed ($tag)" || { echo "export tests FAILED ($tag)"; exit 1; }
