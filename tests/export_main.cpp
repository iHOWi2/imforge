// Runs an exported menu headless (no GPU) and compares what it draws with the JSON runtime rendering the same project.
//   export_parity <project.json> <assets dir>
#include "imgui.h"
#include "imgui_internal.h"
#include "imx.h"
#include "menu.h"
#include "imforge_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#ifndef NS
#define NS Menu
#endif
struct Shot { int vtx, idx, cmds, windows; std::vector<float> pos; std::vector<ImU32> col; };
static void Collect(Shot& s) {
    ImDrawData* dd = ImGui::GetDrawData(); s.vtx = dd->TotalVtxCount; s.idx = dd->TotalIdxCount; s.cmds = 0; s.windows = dd->CmdListsCount;
    for (int i = 0; i < dd->CmdListsCount; i++) { const ImDrawList* dl = dd->CmdLists[i]; s.cmds += dl->CmdBuffer.Size;
        if (getenv("DUMP")) fprintf(stderr, "  list %d %s: %d vtx\n", i, dl->_OwnerName ? dl->_OwnerName : "?", dl->VtxBuffer.Size);
        for (int v = 0; v < dl->VtxBuffer.Size; v++) { s.pos.push_back(dl->VtxBuffer[v].pos.x); s.pos.push_back(dl->VtxBuffer[v].pos.y); s.col.push_back(dl->VtxBuffer[v].col); } }
}
static void Frame(int i) {
    ImGuiIO& io = ImGui::GetIO(); io.DisplaySize = ImVec2(1280, 720); io.DeltaTime = 1.0f / 30.0f;
    // a little interaction: move the pointer over the first window and click once
    io.AddMousePosEvent(300.0f + (float)i * 3.0f, 200.0f + (float)i * 2.0f); if (i == 12) io.AddMouseButtonEvent(0, true); if (i == 14) io.AddMouseButtonEvent(0, false);
    ImGui::NewFrame();
}
static void LogCb(const char* m) { fprintf(stderr, "  [log] %s\n", m); }
int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s project.json assets/\n", argv[0]); return 2; }
    const int frames = 40; Shot a, b; ImX::Context xa, xb;
    {   // generated code
        ImGui::CreateContext(); ImX::SetContext(&xa); ImGui::GetIO().IniFilename = 0;
        NS::ApplyTheme();
#ifdef FILE_FONTS
        NS::LoadFonts(argv[2], 1.0f);
#else
        NS::LoadFonts(1.0f);
#endif
        unsigned char* px; int w, h; ImGui::GetIO().Fonts->GetTexDataAsAlpha8(&px, &w, &h);
        for (int i = 0; i < frames; i++) { Frame(i); NS::Draw(); ImGui::Render(); }
        Collect(a); ImGui::DestroyContext();
    }
    {   // JSON runtime
        FILE* f = fopen(argv[1], "rb"); if (!f) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
        std::string json; char buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof(buf), f)) > 0) json.append(buf, n); fclose(f);
        ImGui::CreateContext(); ImX::SetContext(&xb); ImGui::GetIO().IniFilename = 0;
        std::string err; ImForge::Project* P = ImForge::Load(json.c_str(), &err); if (!P) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
        ImForge::Host host; host.log = LogCb; ImForge::SetHost(P, host);
        ImForge::BuildFonts(P, argv[2], 1.0f); ImForge::ApplyTheme(P);
        unsigned char* px; int w, h; ImGui::GetIO().Fonts->GetTexDataAsAlpha8(&px, &w, &h);
        for (int i = 0; i < frames; i++) { Frame(i); ImForge::Render(P); ImGui::Render(); }
        Collect(b); ImForge::Destroy(P); ImGui::DestroyContext();
    }
    printf("generated: %d vtx %d idx %d cmds %d lists | runtime: %d vtx %d idx %d cmds %d lists\n", a.vtx, a.idx, a.cmds, a.windows, b.vtx, b.idx, b.cmds, b.windows);
    if (a.vtx == 0) { printf("FAIL: nothing was drawn\n"); return 1; }
    if (a.vtx != b.vtx || a.idx != b.idx) { printf("FAIL: geometry differs\n"); return 1; }
    double maxd = 0; int colDiff = 0;
    for (size_t i = 0; i < a.pos.size(); i++) { double d = a.pos[i] - b.pos[i]; if (d < 0) d = -d; if (d > maxd) maxd = d; }
    for (size_t i = 0; i < a.col.size(); i++) if (a.col[i] != b.col[i]) colDiff++;
    printf("max position difference %.4f px, %d of %d vertex colours differ\n", maxd, colDiff, (int)a.col.size());
    if (maxd > 0.01 || colDiff > 0) { printf("FAIL: output differs\n"); return 1; }
    printf("PARITY OK\n"); return 0;
}
