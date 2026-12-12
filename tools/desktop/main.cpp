// Desktop host of the ImForge editor (GLFW + OpenGL ES 2). The mouse acts as one finger.
// Also the test driver:   imforge_desktop --size 412x892 --density 2.6 --script steps.txt
// Script lines: wait N | tap X Y | tapnode ID | drag X1 Y1 X2 Y2 [STEPS] | pinch CX CY FROM TO | text UTF8 | key NAME
//               cmd <debug command> | shot FILE.ppm | state FILE.json | resize W H | pick PATH | expect KEY VALUE | quit
#define GLFW_INCLUDE_ES2
#include <GLFW/glfw3.h>
#include "app.h"
#include "gfx.h"
#include "imforge_json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>

static bool gDown = false; static GLFWwindow* gWin = 0; static std::string gPick, gSaveDir = "."; static int gFails = 0;
static void CursorCb(GLFWwindow*, double x, double y) { App::Touch(gDown ? App::TouchMove : App::Hover, 0, (float)x, (float)y); }
static void ButtonCb(GLFWwindow* w, int button, int action, int) { if (button != 0) return; double x, y; glfwGetCursorPos(w, &x, &y); gDown = action == GLFW_PRESS; App::Touch(gDown ? App::TouchDown : App::TouchUp, 0, (float)x, (float)y); }
static void ScrollCb(GLFWwindow* w, double, double dy) { double x, y; glfwGetCursorPos(w, &x, &y); App::Wheel((float)x, (float)y, (float)dy); }
static void CharCb(GLFWwindow*, unsigned c) { char b[5] = { 0, 0, 0, 0, 0 }; if (c < 0x80) b[0] = (char)c; else if (c < 0x800) { b[0] = (char)(0xC0 | (c >> 6)); b[1] = (char)(0x80 | (c & 63)); } else { b[0] = (char)(0xE0 | (c >> 12)); b[1] = (char)(0x80 | ((c >> 6) & 63)); b[2] = (char)(0x80 | (c & 63)); } App::Text(b); }
static int MapKey(int key) { switch (key) { case GLFW_KEY_BACKSPACE: return App::KeyBackspace; case GLFW_KEY_ENTER: return App::KeyEnter; case GLFW_KEY_LEFT: return App::KeyLeft; case GLFW_KEY_RIGHT: return App::KeyRight; case GLFW_KEY_DELETE: return App::KeyDelete;
    case GLFW_KEY_TAB: return App::KeyTab; case GLFW_KEY_UP: return App::KeyUp; case GLFW_KEY_DOWN: return App::KeyDown; case GLFW_KEY_HOME: return App::KeyHome; case GLFW_KEY_END: return App::KeyEnd; default: return -1; } }
static void KeyCb(GLFWwindow*, int key, int, int action, int) { if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) { App::Back(); return; } int k = MapKey(key); if (k >= 0 && action != GLFW_REPEAT) App::Key(k, action == GLFW_PRESS); else if (k >= 0) { App::Key(k, false); App::Key(k, true); } }
static void SizeCb(GLFWwindow*, int w, int h);
static float gDensity = 1.0f;
static void SizeCb(GLFWwindow*, int w, int h) { App::Resize(w, h, gDensity); }
static std::string Base(const std::string& p) { size_t s = p.find_last_of('/'); return s == std::string::npos ? p : p.substr(s + 1); }
static void HandleCommands() {
    std::string c;
    while (App::PollCommand(c)) {
        if (c.compare(0, 5, "clip ") == 0) { glfwSetClipboardString(gWin, c.c_str() + 5); continue; }
        fprintf(stderr, "[host] %.160s\n", c.c_str());
        if (c.compare(0, 5, "pick ") == 0) { std::string kind = c.substr(5); App::FilePicked(kind.c_str(), gPick.c_str(), Base(gPick).c_str()); }
        else if (c.compare(0, 5, "save ") == 0 || c.compare(0, 6, "share ") == 0) {
            std::string rest = c.substr(c.find(' ') + 1); size_t tab = rest.find('\t'); std::string path = rest.substr(0, tab), name = tab == std::string::npos ? Base(path) : rest.substr(tab + 1);
            std::ifstream in(path.c_str(), std::ios::binary); std::ofstream out((gSaveDir + "/" + name).c_str(), std::ios::binary); out << in.rdbuf();
            App::FileSaved(in.good() || in.eof(), name.c_str());
        }
    }
}
static void Frame() { glfwPollEvents(); HandleCommands(); const char* cb = glfwGetClipboardString(gWin); static std::string last; if (cb && last != cb) { last = cb; App::SetClipboard(cb); } App::Frame(); glfwSwapBuffers(gWin); }
static void Frames(int n) { for (int i = 0; i < n && !glfwWindowShouldClose(gWin); i++) Frame(); }
static void Shot(const std::string& file) {
    int w, h; glfwGetFramebufferSize(gWin, &w, &h); App::Frame();
    std::vector<unsigned char> px((size_t)w * h * 3); Gfx::ReadPixels(w, h, px.data());
    FILE* f = fopen(file.c_str(), "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", w, h); for (int y = h - 1; y >= 0; y--) fwrite(&px[(size_t)y * w * 3], 1, (size_t)w * 3, f); fclose(f);
    glfwSwapBuffers(gWin);
}
static void Tap(float x, float y) { App::Touch(App::TouchDown, 0, x, y); Frames(3); App::Touch(App::TouchUp, 0, x, y); Frames(4); }
static void RunScript(std::istream& in, bool interactive) {
    std::string line; int ln = 0;
    while (!glfwWindowShouldClose(gWin)) {
        if (interactive) { printf("ready\n"); fflush(stdout); }
        if (!std::getline(in, line)) break;
        ln++; if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line); std::string op; ss >> op;
        if (op == "wait") { int n = 1; ss >> n; Frames(n); }
        else if (op == "tap") { float x, y; ss >> x >> y; Tap(x, y); }
        else if (op == "tapnode") {
            std::string id; ss >> id; Frames(2); std::string st = App::DebugState(); ImForge::JVal r; ImForge::JParse(st.c_str(), st.size(), r, 0);
            const ImForge::JVal* rc = r.get("rects") ? r.get("rects")->get(id.c_str()) : 0;
            if (!rc || rc->a.size() < 4) { fprintf(stderr, "line %d: FAIL no rect for node %s\n", ln, id.c_str()); gFails++; continue; }
            float fx = 0.5f, fy = 0.5f; ss >> fx >> fy;
            Tap((float)(rc->a[0].n + (rc->a[2].n - rc->a[0].n) * fx), (float)(rc->a[1].n + (rc->a[3].n - rc->a[1].n) * fy));
        }
        else if (op == "drag") { float x1, y1, x2, y2; int steps = 12; ss >> x1 >> y1 >> x2 >> y2 >> steps; App::Touch(App::TouchDown, 0, x1, y1); Frames(2);
            for (int i = 1; i <= steps; i++) { float t = (float)i / steps; App::Touch(App::TouchMove, 0, x1 + (x2 - x1) * t, y1 + (y2 - y1) * t); Frames(1); }
            Frames(2); App::Touch(App::TouchUp, 0, x2, y2); Frames(4); }
        else if (op == "pinch") { float cx, cy, from, to; ss >> cx >> cy >> from >> to; App::Touch(App::TouchDown, 0, cx - from, cy); Frames(1); App::Touch(App::TouchDown, 1, cx + from, cy); Frames(1);
            for (int i = 1; i <= 10; i++) { float d = from + (to - from) * i / 10.0f; App::Touch(App::TouchMove, 0, cx - d, cy); App::Touch(App::TouchMove, 1, cx + d, cy); Frames(1); }
            App::Touch(App::TouchUp, 1, cx + to, cy); App::Touch(App::TouchUp, 0, cx - to, cy); Frames(3); }
        else if (op == "text") { std::string t; std::getline(ss, t); if (!t.empty() && t[0] == ' ') t.erase(0, 1); App::Text(t.c_str()); Frames(3); }
        else if (op == "key") { std::string k; ss >> k; int key = k == "enter" ? App::KeyEnter : k == "backspace" ? App::KeyBackspace : k == "back" ? -2 : -1; if (key == -2) App::Back(); else if (key >= 0) { App::Key(key, true); Frames(2); App::Key(key, false); } Frames(3); }
        else if (op == "cmd") { std::string c; std::getline(ss, c); if (!c.empty() && c[0] == ' ') c.erase(0, 1); if (!App::DebugCommand(c)) { fprintf(stderr, "line %d: FAIL command '%s'\n", ln, c.c_str()); gFails++; } Frames(3); }
        else if (op == "shot") { std::string f; ss >> f; Frames(2); Shot(f); }
        else if (op == "state") { std::string f; ss >> f; Frames(1); std::ofstream o(f.c_str()); o << App::DebugState(); }
        else if (op == "resize") { int w, h; ss >> w >> h; glfwSetWindowSize(gWin, w, h); Frames(6); }
        else if (op == "pick") { ss >> gPick; }
        else if (op == "expect") {
            std::string key, want; ss >> key; std::getline(ss, want); if (!want.empty() && want[0] == ' ') want.erase(0, 1); Frames(2);
            std::string st = App::DebugState(); ImForge::JVal r; ImForge::JParse(st.c_str(), st.size(), r, 0); const ImForge::JVal* v = r.get(key.c_str()); std::string have = v ? ImForge::JDump(*v) : "(missing)";
            if (have.size() >= 2 && have[0] == '"') have = have.substr(1, have.size() - 2);
            if (have != want) { fprintf(stderr, "line %d: FAIL expected %s = %s, got %s\n", ln, key.c_str(), want.c_str(), have.c_str()); gFails++; } else fprintf(stderr, "line %d: ok %s = %s\n", ln, key.c_str(), have.c_str());
        }
        else if (op == "quit") break;
        else { fprintf(stderr, "line %d: unknown op %s\n", ln, op.c_str()); gFails++; }
    }
}
int main(int argc, char** argv) {
    int W = 1280, H = 800; const char* script = 0; std::string data = "build/desktop/data", bundle = "build/desktop/bundle", locale;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &W, &H);
        else if (!strcmp(argv[i], "--density") && i + 1 < argc) gDensity = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!strcmp(argv[i], "--bundle") && i + 1 < argc) bundle = argv[++i];
        else if (!strcmp(argv[i], "--save-dir") && i + 1 < argc) gSaveDir = argv[++i];
        else if (!strcmp(argv[i], "--locale") && i + 1 < argc) locale = argv[++i];
        else { fprintf(stderr, "usage: %s [--size WxH] [--density D] [--data DIR] [--bundle DIR] [--save-dir DIR] [--locale ru] [--script FILE]\n", argv[0]); return 2; }
    }
    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API); glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0); glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
    gWin = glfwCreateWindow(W, H, "ImForge", NULL, NULL);
    if (!gWin) { fprintf(stderr, "cannot create a GLES2 window\n"); return 1; }
    glfwMakeContextCurrent(gWin); glfwSwapInterval(script ? 0 : 1);
    if (!locale.empty()) App::SetLocale(locale.c_str());
    App::Init(data, bundle); App::SurfaceCreated();
    int fw, fh; glfwGetFramebufferSize(gWin, &fw, &fh); App::Resize(fw, fh, gDensity);
    glfwSetCursorPosCallback(gWin, CursorCb); glfwSetMouseButtonCallback(gWin, ButtonCb); glfwSetScrollCallback(gWin, ScrollCb); glfwSetCharCallback(gWin, CharCb); glfwSetKeyCallback(gWin, KeyCb); glfwSetFramebufferSizeCallback(gWin, SizeCb);
    if (script) { Frames(5); if (!strcmp(script, "-")) RunScript(std::cin, true); else { std::ifstream in(script); RunScript(in, false); } App::Pause(); Frames(2); }
    else { while (!glfwWindowShouldClose(gWin)) Frame(); App::Pause(); Frame(); }
    glfwDestroyWindow(gWin); glfwTerminate();
    if (gFails) fprintf(stderr, "%d script check(s) FAILED\n", gFails);
    return gFails ? 1 : 0;
}
