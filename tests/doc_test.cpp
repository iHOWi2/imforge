// Checks the document model: templates and snippets parse, tree operations keep the tree valid, undo works.
#include "doc.h"
#include <stdio.h>
#include <stdlib.h>
using namespace Doc;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static int CountNodes(const JVal& arr) { int n = 0; for (size_t i = 0; i < arr.a.size(); i++) { n++; const JVal* ch = arr.a[i].get("ch"); if (ch) n += CountNodes(*ch); } return n; }
static bool Valid(const JVal& arr, const char* parent) {
    for (size_t i = 0; i < arr.a.size(); i++) { const JVal& n = arr.a[i]; if (!CanContain(parent, NodeType(n))) { printf("bad nesting %s in %s\n", NodeType(n), parent ? parent : "root"); return false; }
        const JVal* ch = n.get("ch"); if (ch && !Valid(*ch, NodeType(n))) return false; }
    return true;
}
int main() {
    for (int ru = 0; ru < 2; ru++) for (int i = 0; i < TemplateCount(); i++) {
        JVal t = MakeTemplate(i, ru != 0); Document d; d.Load(t, "t");
        CHECK(d.Nodes().a.size() >= 1); CHECK(Valid(d.Nodes(), 0));
        int before = CountNodes(d.Nodes());
        std::string j = d.Serialize(); JVal r; std::string err; CHECK(ImForge::JParse(j.c_str(), j.size(), r, &err));
        Document d2; d2.Load(r, "t2"); CHECK(d2.Serialize() == j); CHECK(CountNodes(d2.Nodes()) == before);
        for (int s = 0; s < SnippetCount(); s++) { std::string e; std::string id = d.InsertJson(SnippetJson(s, ru != 0), NodeId(d.Nodes().a[0]), &e); if (id.empty()) printf("snippet %d: %s\n", s, e.c_str()); CHECK(!id.empty()); }
        CHECK(Valid(d.Nodes(), 0));
        printf("template %d/%s: %d nodes, %d vars, %zu bytes\n", i, ru ? "ru" : "en", CountNodes(d.Nodes()), (int)d.Vars().a.size(), d.Serialize().size());
    }
    Document d; d.Load(MakeTemplate(0, false), "x");
    std::string win = NodeId(d.Nodes().a[0]), err, sel = win;
    for (int i = 0; i < TypeCount(); i++) {
        const TypeDef& t = Type(i); err.clear();
        std::string id = d.Add(t.type, sel, &err);
        if (id.empty()) { printf("add %s after %s: %s\n", t.type, sel.c_str(), err.c_str()); continue; }
        CHECK(d.Find(id)); CHECK(Valid(d.Nodes(), 0));
        if (!strcmp(t.type, "Window")) sel = win; else if (!(t.flags & TF_Container)) sel = id; else sel = win;
    }
    d.Checkpoint();
    int total = CountNodes(d.Nodes()); printf("after adding every type: %d nodes, %d vars\n", total, (int)d.Vars().a.size());
    // tab item rules
    std::string tb = d.Add("TabBar", win, &err); CHECK(!tb.empty());
    std::string ti = d.Add("TabItem", tb, &err); CHECK(!ti.empty());
    JVal* arr; int idx; JVal* parent; CHECK(d.Locate(ti, &arr, &idx, &parent) && parent && !strcmp(NodeType(*parent), "TabBar"));
    std::string btn = d.Add("Button", ti, &err); CHECK(d.Locate(btn, &arr, &idx, &parent) && parent && NodeId(*parent) == ti);
    std::string ti2 = d.Add("TabItem", btn, &err); CHECK(d.Locate(ti2, &arr, &idx, &parent) && parent && NodeId(*parent) == tb);
    CHECK(d.Add("Page", win, &err).empty()); CHECK(!err.empty());
    d.Checkpoint();
    // move / indent / outdent / duplicate / remove / undo
    std::string a = d.Add("Text", win, &err), g = d.Add("Group", win, &err), b = d.Add("Button", win, &err);
    CHECK(d.Locate(b, &arr, &idx, &parent) && NodeId(*parent) == win);
    CHECK(d.Indent(b)); CHECK(d.Locate(b, &arr, &idx, &parent) && NodeId(*parent) == g);
    CHECK(d.Outdent(b)); CHECK(d.Locate(b, &arr, &idx, &parent) && NodeId(*parent) == win);
    CHECK(d.Move(b, -1)); CHECK(!d.Outdent(win));
    std::string dup = d.Duplicate(g, &err); CHECK(!dup.empty() && dup != g);
    std::string copy = d.CopyJson(tb); CHECK(!d.InsertJson(copy, win, &err).empty()); CHECK(Valid(d.Nodes(), 0));
    d.Checkpoint(); std::string snap = d.Serialize();
    std::string next = d.Remove(a); CHECK(!d.Find(a)); d.Checkpoint();
    CHECK(d.Undo()); CHECK(d.Serialize() == snap); CHECK(d.Find(a)); CHECK(d.Redo()); CHECK(!d.Find(a)); CHECK(d.Undo());
    // variables
    std::string v = d.AddVar("float", "my speed"); CHECK(v == "my_speed"); CHECK(d.AddVar("float", "my speed") == "my_speed2");
    JVal* tn = d.Find(a); NodeProps(*tn).setStr("text", "v={my_speed:%.1f} {my_speed}"); NodeProps(*tn).setStr("cond", "my_speed > 1 && my_speed2 < 3");
    CHECK(d.RenameVar("my_speed", "velocity")); tn = d.Find(a);
    CHECK(std::string(NodeProps(*tn).str("text", "")) == "v={velocity:%.1f} {velocity}"); CHECK(std::string(NodeProps(*tn).str("cond", "")) == "velocity > 1 && my_speed2 < 3");
    CHECK(!d.RenameVar("velocity", "my_speed2")); CHECK(!d.RenameVar("velocity", "9x")); CHECK(!ValidIdentifier("class")); CHECK(ValidIdentifier("aim_fov"));
    // hostile input
    const char* bad[] = { "[]", "{\"nodes\":5}", "{\"nodes\":[1,{\"type\":\"Window\",\"id\":\"../x\",\"ch\":{}},{\"id\":\"a\"}],\"vars\":[{\"name\":\"class\"},3],\"fonts\":\"x\",\"theme\":[]}" };
    for (int i = 0; i < 3; i++) { JVal r; ImForge::JParse(bad[i], strlen(bad[i]), r, 0); Document x; x.Load(r, "bad"); CHECK(Valid(x.Nodes(), 0)); CHECK(x.Fonts().a.size() == 1); CHECK(x.Vars().a.empty()); }
    float c[4]; CHECK(ParseHexColor("#ff000080", c) && c[0] == 1.0f && c[3] > 0.49f && c[3] < 0.51f); CHECK(!ParseHexColor("#12", c)); CHECK(HexColor(1, 0, 0, 1) == "#ff0000ff");
    for (int i = 0; i < ThemeCount(); i++) { JVal th = JVal::MakeObj(); ApplyThemePreset(th, i); CHECK(th.get("colors") != 0); }
    printf(fails ? "%d FAILED\n" : "doc tests passed\n", fails);
    return fails ? 1 : 0;
}
