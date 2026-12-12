// Desktop harness: renders an ImForge project with the same runtime as the Android app.
//   imforge_desktop project.json [--shot out.ppm --frames N] [--edit] [--select id] [--size WxH]
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "imforge_runtime.h"
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static void LogCb(const char* m) { fprintf(stderr, "[log] %s\n", m); }
static void EventCb(const char* id, const char* kind) { fprintf(stderr, "[event] %s %s\n", id, kind); }
static std::string ReadFile(const char* path) {
    FILE* f = fopen(path, "rb"); if (!f) return "";
    std::string s; char buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n); fclose(f); return s;
}
int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s project.json [--shot out.ppm] [--frames N] [--edit] [--select id] [--size WxH] [--set name=value]\n", argv[0]); return 2; }
    const char* shot = 0; int frames = 0; bool edit = false; const char* select = 0; int W = 1280, H = 720; std::vector<std::string> sets; const char* assets = "";
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--edit")) edit = true;
        else if (!strcmp(argv[i], "--select") && i + 1 < argc) select = argv[++i];
        else if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &W, &H);
        else if (!strcmp(argv[i], "--set") && i + 1 < argc) sets.push_back(argv[++i]);
        else if (!strcmp(argv[i], "--assets") && i + 1 < argc) assets = argv[++i];
    }
    std::string json = ReadFile(argv[1]); if (json.empty()) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* win = glfwCreateWindow(W, H, "ImForge desktop", NULL, NULL);
    if (!win) { fprintf(stderr, "window failed\n"); return 1; }
    glfwMakeContextCurrent(win); glfwSwapInterval(1);
    ImGui::CreateContext(); ImGui::GetIO().IniFilename = NULL;
    ImGui_ImplGlfw_InitForOpenGL(win, true); ImGui_ImplOpenGL3_Init("#version 130");
    std::string err; ImForge::Project* P = ImForge::Load(json.c_str(), &err);
    if (!P) { fprintf(stderr, "load error: %s\n", err.c_str()); return 1; }
    ImForge::Host host; host.log = LogCb; host.event = EventCb; ImForge::SetHost(P, host);
    ImForge::BuildFonts(P, assets, 1.0f); ImForge::ApplyTheme(P);
    ImForge::SetEditMode(P, edit); if (select) ImForge::SetSelection(P, select);
    for (size_t i = 0; i < sets.size(); i++) { size_t e = sets[i].find('='); if (e == std::string::npos) continue; std::string k = sets[i].substr(0, e), v = sets[i].substr(e + 1);
        *ImForge::Bool(P, k.c_str()) = v == "true" || v == "1"; *ImForge::Int(P, k.c_str()) = atoi(v.c_str()); *ImForge::Float(P, k.c_str()) = (float)atof(v.c_str()); }
    float bg[4]; ImForge::GetCanvas(P, 0, 0, bg, 0);
    int frame = 0;
    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
        if (shot) ImGui::GetIO().DeltaTime = 1.0f / 30.0f;
        ImForge::Render(P);
        if (select && edit) { const ImForge::NodeRect* r = ImForge::FindRect(P, select); if (r) ImGui::GetForegroundDrawList()->AddRect(r->min, r->max, IM_COL32(255, 160, 40, 255), 2.0f, 0, 2.0f); }
        ImGui::Render();
        int fw, fh; glfwGetFramebufferSize(win, &fw, &fh);
        glViewport(0, 0, fw, fh); glClearColor(bg[0], bg[1], bg[2], 1); glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        frame++;
        if (shot && frame >= (frames > 0 ? frames : 20)) {
            std::vector<unsigned char> px((size_t)fw * fh * 3); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, fw, fh, GL_RGB, GL_UNSIGNED_BYTE, px.data());
            FILE* f = fopen(shot, "wb"); fprintf(f, "P6\n%d %d\n255\n", fw, fh);
            for (int y = fh - 1; y >= 0; y--) fwrite(&px[(size_t)y * fw * 3], 1, (size_t)fw * 3, f); fclose(f);
            fprintf(stderr, "rects=%d\n", (int)ImForge::Rects(P).size());
            break;
        }
        glfwSwapBuffers(win);
    }
    ImForge::Destroy(P);
    ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplGlfw_Shutdown(); ImGui::DestroyContext(); glfwDestroyWindow(win); glfwTerminate();
    return 0;
}
