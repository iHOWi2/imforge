// Exports every template (plus one project with every widget type) and writes the archives to disk,
// so that tests/run.sh can compile and run the generated code.
#include "codegen.h"
#include <stdio.h>
using namespace Doc;
int main(int argc, char** argv) {
    if (argc < 4) { printf("usage: codegen_test <bundleDir> <fontsDir> <outDir>\n"); return 2; }
    std::string bundle = argv[1], fonts = argv[2], outDir = argv[3]; int fails = 0;
    std::vector<std::string> dirs; dirs.push_back(fonts);
    for (int i = 0; i <= TemplateCount(); i++) {
        Document d; char name[32]; snprintf(name, sizeof(name), "t%d", i);
        if (i < TemplateCount()) d.Load(MakeTemplate(i, i % 2 == 1), name);
        else {   // everything at once, with snippets, conditions and events
            d.Load(MakeTemplate(0, false), name); std::string win = NodeId(d.Nodes().a[0]), err, sel = win;
            for (int t = 0; t < TypeCount(); t++) { std::string id = d.Add(Type(t).type, sel, &err); if (id.empty()) continue; sel = (Type(t).flags & TF_Container) || !strcmp(Type(t).type, "Window") ? win : id;
                JVal* n = d.Find(id); JVal& p = NodeProps(*n);
                if (!(Type(t).flags & TF_NoCommon)) { p.setStr("tooltip", "tip {checkbox}"); p.setStr("cond", t % 3 == 0 ? "checkbox || slider > 0.25 && 3 % 2 == 1" : ""); p.setStr("disabledCond", t % 4 == 0 ? "!checkbox" : ""); p.setNum("align", t % 3); p.setNum("alpha", 0.9); p.setStr("font", "f2"); p.setBool("fxOn", t % 2 == 0); p.setBool("fxGlow", true); p.setNum("fxAppear", 2); p.setNum("fxLoop", 1);
                    JVal sc = JVal::MakeObj(); sc.setStr("Text", "#ffeeddff"); sc.setStr("TabSelected", "#112233ff"); p.set("sc", sc); JVal sv = JVal::MakeObj(); sv.setNum("FrameRounding", 3); p.set("sv", sv); }
                if (Type(t).flags & TF_Click) { p.setStr("actNotify", "clicked {slider:%.1f} 100%"); p.setStr("actToggle", "checkbox"); p.setStr("onClickLua", "print('hi')"); }
                if (Type(t).flags & TF_Change) p.setStr("onChangeCpp", "printf(\"changed\\n\");"); }
            for (int s = 0; s < SnippetCount(); s++) d.InsertJson(SnippetJson(s, true), win, &err);
            d.Code().setStr("lua", "function frame() end"); d.Code().setStr("cppIncludes", "#include <stdlib.h>"); d.Code().setStr("cppFrame", "static int frames = 0; frames++;");
            d.Theme().member("anim", JVal::Obj).setBool("on", true);
        }
        for (int mode = 0; mode < 2; mode++) {
            Codegen::Options o; o.lua = true; o.embedFonts = mode == 0; o.jsonRuntime = mode == 1; o.imguiSources = false; o.example = true; o.ns = mode ? "MyMenu" : "Menu";
            std::vector<ZipIO::Entry> files; Codegen::Output out; std::string err;
            if (!Codegen::BuildArchive(d, o, bundle, dirs, files, out, &err)) { printf("FAIL %s: %s\n", name, err.c_str()); fails++; continue; }
            std::string zip = outDir + "/" + name + (mode ? "b" : "a") + ".zip";
            if (!ZipIO::WriteZip(zip, files, &err)) { printf("FAIL zip %s: %s\n", zip.c_str(), err.c_str()); fails++; continue; }
            std::vector<ZipIO::Entry> back; if (!ZipIO::ReadZip(zip, [](const std::string&, void*) { return true; }, 0, back, &err) || back.size() != files.size()) { printf("FAIL reread %s\n", zip.c_str()); fails++; }
            printf("%s%c: %zu files, menu.cpp %zu bytes, %zu warnings\n", name, mode ? 'b' : 'a', files.size(), out.source.size(), out.warnings.size());
            for (size_t w = 0; w < out.warnings.size(); w++) printf("   warning: %s\n", out.warnings[w].c_str());
        }
    }
    return fails ? 1 : 0;
}
