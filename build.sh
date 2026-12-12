#!/bin/sh
# Builds the ImForge APK without Gradle: NDK + CMake, aapt2, javac, d8, zipalign, apksigner.
#   ./build.sh [out.apk] [--debug] [--abis "arm64-v8a x86_64"]
# Needs: ANDROID_HOME (build-tools + one platform), ANDROID_NDK_HOME, a JDK, cmake, ninja, zip.
set -eu
root=$(cd "$(dirname "$0")" && pwd)
out=$root/build/imforge.apk; debug=""; abis="arm64-v8a armeabi-v7a x86_64 x86"
while [ $# -gt 0 ]; do case $1 in --debug) debug=--debug-mode ;; --abis) abis=$2; shift ;; *) out=$1 ;; esac; shift; done
case $out in /*) ;; *) out=$PWD/$out ;; esac
version_name=$(cat "$root/VERSION"); version_code=$(echo "$version_name" | awk -F. '{print $1*10000+$2*100+$3}')
sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}; ndk=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
bt=$(ls -d "$sdk"/build-tools/* | sort -V | tail -1); jar=$(ls "$sdk"/platforms/android-*/android.jar | sort -V | tail -1)
strip=$(ls "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)
work=$root/build/apk; rm -rf "$work"; mkdir -p "$work/assets/bundle" "$work/classes" "$work/res"

for abi in $abis; do
    b=$root/build/ndk/$abi; mkdir -p "$b" "$work/lib/$abi"
    [ -f "$b/build.ninja" ] || cmake -S "$root/app/jni" -B "$b" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release >/dev/null
    ninja -C "$b" >/dev/null || { ninja -C "$b" 2>&1 | grep -E "error|FAILED" | head -20; exit 1; }
    "$strip" --strip-unneeded -o "$work/lib/$abi/libimforge.so" "$b/libimforge.so"
done

# Assets, laid out as the core expects its bundle directory: fonts/ and bundle/{imgui,lua,runtime,templates}
# (the sources that go into exported archives). The activity copies them to the app's files directory.
mkdir -p "$work/assets/fonts" "$work/assets/bundle/imgui/backends" "$work/assets/bundle/lua" "$work/assets/bundle/runtime" "$work/assets/bundle/templates"
for f in Roboto-Medium.ttf DroidSans.ttf Karla-Regular.ttf Cousine-Regular.ttf; do cp "$root/third_party/imgui/misc/fonts/$f" "$work/assets/fonts/"; done
cp "$root/third_party/fonts/fa-solid-900.ttf" "$work/assets/fonts/"
cp "$root"/third_party/imgui/*.cpp "$root"/third_party/imgui/*.h "$root"/third_party/imgui/LICENSE.txt "$work/assets/bundle/imgui/"
cp "$root"/third_party/imgui/backends/* "$work/assets/bundle/imgui/backends/"
cp "$root"/third_party/lua/src/*.c "$root"/third_party/lua/src/*.h "$work/assets/bundle/lua/"
rm -f "$work/assets/bundle/lua/lua.c" "$work/assets/bundle/lua/luac.c"
cp "$root"/native/imx.h "$root"/native/imx_lua.h "$root"/native/imforge_runtime.h "$root"/native/imforge_runtime.cpp "$root"/native/imforge_json.h "$work/assets/bundle/runtime/"
cp "$root"/export_templates/* "$work/assets/bundle/templates/"

"$bt/aapt2" compile --dir "$root/app/res" -o "$work/res.zip"
"$bt/aapt2" link -o "$work/base.apk" --manifest "$root/app/AndroidManifest.xml" -I "$jar" -A "$work/assets" "$work/res.zip" $debug \
    --min-sdk-version 21 --target-sdk-version 34 --version-code "$version_code" --version-name "$version_name"
javac -source 8 -target 8 -nowarn -Xlint:-options -encoding UTF-8 -cp "$jar" -d "$work/classes" $(find "$root/app/src" -name '*.java')
"$bt/d8" --release --min-api 21 --lib "$jar" --output "$work" $(find "$work/classes" -name '*.class')
(cd "$work" && zip -q -r base.apk classes.dex lib)
"$bt/zipalign" -f -p 4 "$work/base.apk" "$work/aligned.apk"

# A local signing key (kept out of git). Reuse it, otherwise updates will not install over older builds.
ks=$root/app/signing/imforge.jks
if [ ! -f "$ks" ]; then mkdir -p "$root/app/signing"
    keytool -genkeypair -keystore "$ks" -storepass imforge -keypass imforge -alias imforge -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=ImForge" >/dev/null 2>&1
fi
mkdir -p "$(dirname "$out")"
"$bt/apksigner" sign --ks "$ks" --ks-pass pass:imforge --key-pass pass:imforge --out "$out" "$work/aligned.apk"
"$bt/apksigner" verify --min-sdk-version 21 "$out"
echo "built $out ($version_name, $(du -h "$out" | cut -f1), abis: $abis)"
