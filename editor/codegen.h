// codegen.h - turns an ImForge project into plain Dear ImGui C++ (menu.h / menu.cpp) and builds the export archive.
#pragma once
#include "doc.h"
#include "zipio.h"
#include <string>
#include <vector>

namespace Codegen {

struct Options {
    std::string ns;            // C++ namespace of the generated code
    bool lua;                  // run the project's Lua scripts in the exported menu (needs Lua 5.4)
    bool embedFonts;           // fonts as C arrays (AddFontFromMemoryTTF) instead of files
    bool jsonRuntime;          // also ship the JSON runtime + the project as a header
    bool imguiSources;         // bundle Dear ImGui
    bool luaSources;           // bundle Lua 5.4
    bool example;              // desktop example (GLFW + OpenGL3) with CMake
    Options() : ns("Menu"), lua(false), embedFonts(true), jsonRuntime(false), imguiSources(false), luaSources(false), example(true) {}
};
struct Output {
    std::string header, source, readme;
    std::vector<std::string> warnings;
    std::vector<std::string> fontFiles, imageFiles;     // assets the project refers to
    bool usesLua;                                      // the project contains Lua code
    Output() : usesLua(false) {}
};
bool UsesLua(const Doc::Document& doc);
void Generate(const Doc::Document& doc, const Options& opt, Output& out);
// Collects every file of the export. assetDirs: where fonts and images are looked up, in order.
bool BuildArchive(const Doc::Document& doc, const Options& opt, const std::string& bundleDir, const std::vector<std::string>& assetDirs,
                  std::vector<ZipIO::Entry>& files, Output& out, std::string* error);

} // namespace Codegen
