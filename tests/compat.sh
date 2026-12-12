#!/bin/sh
# Compiles the archives exported by tests/run.sh against another Dear ImGui version and checks that they still
# draw exactly what the JSON runtime draws with that version.   tests/compat.sh <imgui-dir>
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); cd "$root"
imgui=${1:?usage: tests/compat.sh <imgui-dir>}; tag=$(basename "$imgui"); src=$root/build/tests/imgui/cg
[ -d "$src" ] || { echo "run tests/run.sh first"; exit 1; }
out=$root/build/tests/compat-$tag; mkdir -p "$out"
objs=""
for f in imgui imgui_draw imgui_tables imgui_widgets; do o=$out/$f.o; [ -f "$o" ] || g++ -O1 -c -I"$imgui" "$imgui/$f.cpp" -o "$o"; objs="$objs $o"; done
luao=$(ls "$root"/build/tests/lua_*.o)
g++ -std=c++11 -O1 -c -DIMFORGE_LUA -Wall -Wextra -Inative -I"$imgui" -Ithird_party/lua/src native/imforge_runtime.cpp -o "$out/runtime.o" 2>"$out/runtime.log" || { echo "runtime: BUILD FAILED"; grep error "$out/runtime.log" | head -8; exit 1; }
[ -s "$out/runtime.log" ] && { echo "runtime: warnings"; head -6 "$out/runtime.log"; }
fail=0
for zip in "$src"/*.zip; do
    n=$(basename "$zip" .zip); d=$src/$n; s=$(ls -d "$d"/*/src); proj=$(ls "$d"/*/project.imforge.json); defs=""
    case $n in *b) defs="-DNS=MyMenu -DFILE_FONTS" ;; esac
    if g++ -std=c++11 -O1 -Wall -Wextra $defs -I"$s" -I"$imgui" -Inative -Ithird_party/lua/src "$s/menu.cpp" tests/export_main.cpp "$out/runtime.o" $objs $luao -o "$out/$n" -ldl -lm 2>"$out/$n.log"; then
        [ -s "$out/$n.log" ] && { echo "$n: warnings"; head -4 "$out/$n.log"; fail=1; }
        if res=$("$out/$n" "$proj" "$(dirname "$proj")/assets/" 2>/dev/null); then echo "$n: $(echo "$res" | tail -1)"; else echo "$n: $(echo "$res" | tail -2 | tr '\n' ' ')"; fail=1; fi
    else echo "$n: BUILD FAILED"; grep error "$out/$n.log" | head -6; fail=1; fi
done
[ $fail = 0 ] && echo "compatible with Dear ImGui $tag" || { echo "NOT compatible with Dear ImGui $tag"; exit 1; }
