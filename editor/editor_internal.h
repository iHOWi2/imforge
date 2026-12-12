// editor_internal.h - state shared by the editor's translation units.
#pragma once
#include "app.h"
#include "doc.h"
#include "ui.h"
#include "gfx.h"
#include "zipio.h"
#include "codegen.h"
#include "icons.h"
#include "imforge_runtime.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imx.h"
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace Ed {
using Doc::JVal;
using UI::D;
using UI::TR;

enum Tab { Tab_Tree = 0, Tab_Add, Tab_Props, Tab_Theme, Tab_Vars, Tab_Code, Tab_Project, Tab_COUNT };
enum Confirm { Confirm_None = 0, Confirm_DeleteProject, Confirm_DeleteAsset, Confirm_DeleteVar };
struct Layout { ImRect top, view, panel; bool landscape; };
struct Tex { unsigned id; int w, h; };

struct State {
    std::string dataDir, bundleDir, locale;
    int fbW, fbH; float density, uiScale; bool glReady, inited;
    ImGuiContext *ed, *pv; ImX::Context xed, xpv; unsigned edTex, pvTex; bool edFontsDirty, pvFontsDirty;
    Doc::Document doc; ImForge::Project* P; std::string sel; bool play;
    float zoom, panX, panY; bool autoFit; float pvDensity; std::string pvFontKey; double zoomStable; float lastZoom;
    std::map<std::string, ImFont*> pvFonts; std::map<std::string, Tex> images;
    Layout L; int tab; float panelFrac; bool panelCollapsed; int stableW, stableH;
    std::set<std::string> collapsed; bool revealSel;
    std::vector<std::string> console;
    std::string clipboard, nodeClip;
    // sheets
    bool shMenu, shNew, shProjects, shExport, shCode, shCodeView, shAbout;
    std::string codeNode, codeKey, codeBuf, codeTitle; int codeLang; bool codeLoaded;
    Codegen::Options exportOpt; std::string codeView, exportZip; bool exportBusy;
    int confirm; std::string confirmArg, renameFrom, renameBuf;
    int themeTab, codeTab, projectTab; std::string colorFilter;
    double now, lastChange; int kbdKind; bool nativeEdit;
    std::deque<std::string> commands; std::mutex cmdMu;
    State() : fbW(1), fbH(1), density(1), uiScale(1), glReady(false), inited(false), ed(0), pv(0), edTex(0), pvTex(0), edFontsDirty(true), pvFontsDirty(true), P(0), play(false),
        zoom(1), panX(0), panY(0), autoFit(true), pvDensity(0), zoomStable(0), lastZoom(0), tab(Tab_Add), panelFrac(0.46f), panelCollapsed(false), stableW(0), stableH(0), revealSel(false),
        shMenu(false), shNew(false), shProjects(false), shExport(false), shCode(false), shCodeView(false), shAbout(false), codeLang(0), codeLoaded(false), exportBusy(false),
        confirm(0), themeTab(0), codeTab(0), projectTab(0), now(0), lastChange(0), kbdKind(0), nativeEdit(false) {}
};
extern State S;

void Cmd(const std::string& c);
void Log(const char* msg);
void Select(const std::string& id, bool reveal = true);
void SetPlay(bool play);
void FitView();
void ReloadAssets();

// project files
std::string ProjectPath(const std::string& name);
std::vector<ZipIO::DirItem> ProjectList();
void NewProject(int tpl);
bool OpenProject(const std::string& name);
void SaveNow();
void SaveSettings();
bool ImportFile(const std::string& path, const std::string& display, std::string* err);
void DoExport(bool share);
std::vector<std::string> AssetFiles(bool fonts);       // fonts: built-in + imported; images: imported
std::vector<std::string> AssetDirs();

// actions on the selection
bool CanAdd(const char* type);
void ActAdd(const char* type);
void ActSnippet(int i);
void ActDelete();
void ActDuplicate();
void ActMove(int dir);
void ActIndent(bool in);
void ActCopy(bool cut);
void ActPaste();
void OpenCode(const std::string& nodeId, const char* key, int lang, const std::string& title);

// panels (panels.cpp)
void PanelTree();
void PanelAdd();
void PanelProps();
void PanelTheme();
void PanelVars();
void PanelCode();
void PanelProject();
void DrawSheets();

} // namespace Ed
