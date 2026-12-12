# libimforge.so: the whole editor. Driven by the root build.sh (one build directory per ABI).
cmake_minimum_required(VERSION 3.18)
project(imforge C CXX)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(READ ${ROOT}/VERSION IMFORGE_VERSION)
string(STRIP "${IMFORGE_VERSION}" IMFORGE_VERSION)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

file(GLOB LUA_SRC ${ROOT}/third_party/lua/src/*.c)
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac)\\.c$")
add_library(imforge SHARED
    jni.cpp
    ${ROOT}/editor/editor.cpp ${ROOT}/editor/panels.cpp ${ROOT}/editor/ui.cpp ${ROOT}/editor/doc.cpp
    ${ROOT}/editor/codegen.cpp ${ROOT}/editor/zipio.cpp ${ROOT}/editor/gfx.cpp
    ${ROOT}/native/imforge_runtime.cpp
    ${ROOT}/third_party/imgui/imgui.cpp ${ROOT}/third_party/imgui/imgui_draw.cpp
    ${ROOT}/third_party/imgui/imgui_tables.cpp ${ROOT}/third_party/imgui/imgui_widgets.cpp
    ${ROOT}/third_party/miniz/miniz.c
    ${LUA_SRC})
target_include_directories(imforge PRIVATE ${ROOT}/editor ${ROOT}/native ${ROOT}/third_party/imgui
    ${ROOT}/third_party/lua/src ${ROOT}/third_party/miniz ${ROOT}/third_party)
target_compile_definitions(imforge PRIVATE IMFORGE_LUA IMGUI_USER_CONFIG="imforge_imconfig.h"
    IMFORGE_VERSION="${IMFORGE_VERSION}")
target_compile_options(imforge PRIVATE -Os -ffunction-sections -fdata-sections -fno-rtti -w)
target_link_options(imforge PRIVATE -Wl,--gc-sections -Wl,-z,max-page-size=16384 -Wl,--build-id=none)
target_link_libraries(imforge GLESv2 log m)
