// doc.h - the editor's document: an ImForge project as a JSON tree, the widget schema that drives
// the inspector and the code generator, tree operations with undo, templates and theme presets.
#pragma once
#include "imforge_json.h"
#include <string>
#include <vector>

namespace Doc {
using ImForge::JVal;

// ------------------------------------------------------------------ schema
enum PropKind { PK_Bool, PK_Int, PK_Float, PK_Text, PK_MText, PK_Color, PK_ColorOpt, PK_Enum, PK_Var, PK_Items, PK_Ease, PK_Font, PK_Image, PK_Lua, PK_Cpp, PK_Cond, PK_Shapes };
struct Prop {
    const char* key; const char* en; const char* ru; int kind;
    double def, mn, mx, step;      // numbers: default and range (mn == mx: unbounded)
    const char* opts;              // enum: "A|B|C", var: type name, colour / text: default value
    const char* optsRu;            // enum labels in Russian (or NULL)
    const char* showIf;            // "key=value": only shown when another property has this value
};
struct Group { const char* en; const char* ru; const Prop* props; int count; bool open; };
enum TypeFlags { TF_W = 1, TF_H = 2, TF_Container = 4, TF_Click = 8, TF_Change = 16, TF_NoCommon = 32, TF_NoFx = 64, TF_ItemW = 128 };
enum Category { Cat_Container = 0, Cat_Basic, Cat_Input, Cat_Display, Cat_Advanced, Cat_Hidden, Cat_COUNT };
struct TypeDef {
    const char* type; const char* en; const char* ru; const char* icon; int cat; unsigned flags;
    const char* varType;           // type of the "var" property the editor creates automatically ("" = none)
    const char* defaults;          // JSON object with the properties of a new node
    const Prop* props; int propCount;
};
int TypeCount();
const TypeDef& Type(int i);
const TypeDef* FindType(const char* type);
const char* CategoryName(int cat, bool ru);
// All property groups of a node type, in inspector order.
void Groups(const TypeDef& t, std::vector<Group>& out);
// True when parent (NULL: the project root) may hold a child of this type.
bool CanContain(const char* parentType, const char* childType);
bool ShowIf(const JVal& p, const char* cond);

// ------------------------------------------------------------------ document
struct Document {
    JVal root; std::string name;
    bool dirty;                    // the preview must be rebuilt
    bool unsaved;                  // must be written to disk
    bool pending;                  // changes since the last undo checkpoint
    std::string checkpoint; std::vector<std::string> undo, redo;
    Document() : dirty(true), unsaved(false), pending(false) {}

    void Load(const JVal& r, const std::string& name);       // normalises anything it gets
    std::string Serialize(int indent = -1) const;
    void Touch() { dirty = true; unsaved = true; pending = true; }
    void Checkpoint();             // call when an edit gesture ended
    bool Undo(); bool Redo();

    JVal& Nodes(); JVal& Vars(); JVal& Fonts(); JVal& Theme(); JVal& Canvas(); JVal& Code(); JVal& Options();
    JVal* Find(const std::string& id);
    // Parent array and index of a node. parent is NULL for top-level nodes.
    bool Locate(const std::string& id, JVal** arr, int* index, JVal** parent);
    std::string NewId();

    // Each returns the id to select afterwards ("" + *err when the operation is not possible).
    std::string Add(const char* type, const std::string& sel, std::string* err);
    std::string InsertJson(const std::string& nodesJson, const std::string& sel, std::string* err);   // an array of nodes
    std::string Remove(const std::string& id);
    std::string Duplicate(const std::string& id, std::string* err);
    bool Move(const std::string& id, int dir);              // -1 up, +1 down
    bool Indent(const std::string& id);                     // into the previous sibling
    bool Outdent(const std::string& id);                    // after the parent
    std::string CopyJson(const std::string& id);

    std::string AddVar(const char* type, const std::string& base);
    bool RenameVar(const std::string& from, const std::string& to);
    void RemoveVar(const std::string& name);
    const JVal* FindVar(const std::string& name) const;
    std::vector<std::string> VarNames(const char* type) const;
    std::string AddFont(const std::string& file, float size);
};
const char* NodeType(const JVal& n);
const char* NodeId(const JVal& n);
JVal& NodeProps(JVal& n);
JVal& NodeChildren(JVal& n);
std::string DisplayName(const JVal& n, bool ru);
bool ValidIdentifier(const std::string& s);
std::string MakeIdentifier(const std::string& s);

// ------------------------------------------------------------------ templates, snippets, themes
struct Named { const char* en; const char* ru; const char* descEn; const char* descRu; const char* icon; };
int TemplateCount(); const Named& TemplateInfo(int i); JVal MakeTemplate(int i, bool ru);
int SnippetCount(); const Named& SnippetInfo(int i); std::string SnippetJson(int i, bool ru);
int ThemeCount(); const char* ThemeName(int i); unsigned ThemeSwatch(int i, int which);   // 0 bg, 1 surface, 2 accent, 3 text
void ApplyThemePreset(JVal& theme, int i);
// Builds a complete theme from a few colours (RGBA 0xRRGGBBAA).
void GenerateTheme(JVal& theme, unsigned bg, unsigned surface, unsigned accent, unsigned accent2, unsigned text, float rounding, bool border);
std::string HexColor(float r, float g, float b, float a);
bool ParseHexColor(const char* s, float out[4]);

} // namespace Doc
