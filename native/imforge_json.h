// imforge_json.h - a small JSON value, parser and writer used by the ImForge runtime and editor.
// Header-only, C++11. License: MIT.
#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <utility>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

namespace ImForge {

struct JVal {
    enum Type { Null, Bool, Num, Str, Arr, Obj };
    Type t; bool b; double n; std::string s; std::vector<JVal> a; std::vector<std::pair<std::string, JVal> > o;
    JVal() : t(Null), b(false), n(0) {}
    const JVal* get(const char* k) const {
        if (t != Obj) return 0;
        int lo = 0, hi = (int)o.size() - 1;
        while (lo <= hi) { int mid = (lo + hi) / 2; int c = strcmp(o[mid].first.c_str(), k); if (c == 0) return &o[mid].second; if (c < 0) lo = mid + 1; else hi = mid - 1; }
        return 0;
    }
    void set(const char* k, const JVal& v) {
        if (t != Obj) { t = Obj; o.clear(); }
        size_t i = 0; while (i < o.size() && strcmp(o[i].first.c_str(), k) < 0) i++;
        if (i < o.size() && o[i].first == k) o[i].second = v; else o.insert(o.begin() + i, std::make_pair(std::string(k), v));
    }
    JVal* find(const char* k) { return const_cast<JVal*>(get(k)); }
    bool has(const char* k) const { return get(k) != 0; }
    void erase(const char* k) { if (t != Obj) return; for (size_t i = 0; i < o.size(); i++) if (o[i].first == k) { o.erase(o.begin() + (long)i); return; } }
    void setNum(const char* k, double v) { JVal j; j.t = Num; j.n = v; set(k, j); }
    void setBool(const char* k, bool v) { JVal j; j.t = Bool; j.b = v; set(k, j); }
    void setStr(const char* k, const std::string& v) { JVal j; j.t = Str; j.s = v; set(k, j); }
    // Returns the member, creating it with the given type when it is missing or has another type.
    JVal& member(const char* k, Type type) { JVal* v = find(k); if (!v || v->t != type) { JVal j; j.t = type; set(k, j); v = find(k); } return *v; }
    static JVal MakeNum(double v) { JVal j; j.t = Num; j.n = v; return j; }
    static JVal MakeStr(const std::string& v) { JVal j; j.t = Str; j.s = v; return j; }
    static JVal MakeBool(bool v) { JVal j; j.t = Bool; j.b = v; return j; }
    static JVal MakeObj() { JVal j; j.t = Obj; return j; }
    static JVal MakeArr() { JVal j; j.t = Arr; return j; }
    double num(const char* k, double def) const { const JVal* v = get(k); if (!v) return def; if (v->t == Num) return v->n; if (v->t == Bool) return v->b ? 1 : 0; return def; }
    bool boolean(const char* k, bool def) const { const JVal* v = get(k); if (!v) return def; if (v->t == Bool) return v->b; if (v->t == Num) return v->n != 0; return def; }
    const char* str(const char* k, const char* def) const { const JVal* v = get(k); return v && v->t == Str ? v->s.c_str() : def; }
};
struct JParser {
    const char* p; const char* end; std::string err; int depth;
    void ws() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) p++; }
    bool fail(const char* m) { if (err.empty()) err = m; return false; }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) s.push_back((char)c);
        else if (c < 0x800) { s.push_back((char)(0xC0 | (c >> 6))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else if (c < 0x10000) { s.push_back((char)(0xE0 | (c >> 12))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else { s.push_back((char)(0xF0 | (c >> 18))); s.push_back((char)(0x80 | ((c >> 12) & 0x3F))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
    }
    bool hex4(unsigned* out) {
        if (end - p < 4) return false;
        unsigned v = 0;
        for (int i = 0; i < 4; i++) { char c = *p++; v <<= 4; if (c >= '0' && c <= '9') v |= (unsigned)(c - '0'); else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10); else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10); else return false; }
        *out = v; return true;
    }
    bool string(std::string& s) {
        if (p >= end || *p != '"') return fail("expected string");
        p++;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                p++; if (p >= end) return fail("bad escape");
                char c = *p++;
                switch (c) {
                case 'n': s.push_back('\n'); break; case 't': s.push_back('\t'); break; case 'r': s.push_back('\r'); break;
                case 'b': s.push_back('\b'); break; case 'f': s.push_back('\f'); break;
                case 'u': { unsigned u; if (!hex4(&u)) return fail("bad \\u escape");
                    if (u >= 0xD800 && u < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') { p += 2; unsigned lo; if (!hex4(&lo)) return fail("bad \\u escape"); u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
                    utf8(s, u); break; }
                default: s.push_back(c);
                }
            } else s.push_back(*p++);
        }
        if (p >= end) return fail("unterminated string");
        p++; return true;
    }
    bool value(JVal& v) {
        if (++depth > 256) return fail("too deep");
        ws(); if (p >= end) return fail("unexpected end");
        bool ok = true;
        if (*p == '{') {
            p++; v.t = JVal::Obj; ws();
            if (p < end && *p == '}') p++;
            else for (;;) {
                ws(); std::string k; if (!string(k)) { ok = false; break; }
                ws(); if (p >= end || *p != ':') { ok = fail("expected ':'"); break; } p++;
                v.o.push_back(std::make_pair(k, JVal()));
                if (!value(v.o.back().second)) { ok = false; break; }
                ws(); if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; break; }
                ok = fail("expected ',' or '}'"); break;
            }
            if (ok) std::stable_sort(v.o.begin(), v.o.end(), [](const std::pair<std::string, JVal>& x, const std::pair<std::string, JVal>& y) { return x.first < y.first; });
        } else if (*p == '[') {
            p++; v.t = JVal::Arr; ws();
            if (p < end && *p == ']') p++;
            else for (;;) {
                v.a.push_back(JVal()); if (!value(v.a.back())) { ok = false; break; }
                ws(); if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; break; }
                ok = fail("expected ',' or ']'"); break;
            }
        } else if (*p == '"') { v.t = JVal::Str; ok = string(v.s); }
        else if (end - p >= 4 && !strncmp(p, "true", 4)) { v.t = JVal::Bool; v.b = true; p += 4; }
        else if (end - p >= 5 && !strncmp(p, "false", 5)) { v.t = JVal::Bool; v.b = false; p += 5; }
        else if (end - p >= 4 && !strncmp(p, "null", 4)) { p += 4; }
        else { char* e = 0; v.n = strtod(p, &e); if (e == p) ok = fail("unexpected character"); else { v.t = JVal::Num; p = e; } }
        depth--; return ok;
    }
};

inline bool JParse(const char* text, size_t len, JVal& out, std::string* error) {
    JParser ps; ps.p = text; ps.end = text + len; ps.depth = 0;
    if (!ps.value(out)) { if (error) *error = ps.err.empty() ? "invalid JSON" : ps.err; return false; }
    ps.ws(); if (ps.p != ps.end) { if (error) *error = "unexpected data after the JSON value"; return false; }
    return true;
}
inline void JWriteStr(const std::string& s, std::string& out) {
    out.push_back('"');
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back((char)c); }
        else if (c == '\n') out += "\\n"; else if (c == '\r') out += "\\r"; else if (c == '\t') out += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
        else out.push_back((char)c);
    }
    out.push_back('"');
}
inline void JWriteNum(double v, std::string& out) {
    char b[40];
    if (v != v || v > 1e300 || v < -1e300) { out += "0"; return; }
    if (v == floor(v) && fabs(v) < 1e15) snprintf(b, sizeof(b), "%.0f", v);
    else { snprintf(b, sizeof(b), "%.6g", v); if ((float)strtod(b, 0) != (float)v) snprintf(b, sizeof(b), "%.9g", v); }
    out += b;
}
// indent < 0: compact. Otherwise pretty-printed with small arrays of scalars kept on one line.
inline void JWrite(const JVal& v, std::string& out, int indent = -1, int level = 0) {
    switch (v.t) {
    case JVal::Null: out += "null"; break;
    case JVal::Bool: out += v.b ? "true" : "false"; break;
    case JVal::Num: JWriteNum(v.n, out); break;
    case JVal::Str: JWriteStr(v.s, out); break;
    case JVal::Arr: {
        bool flat = indent < 0 || v.a.empty();
        if (!flat) { flat = v.a.size() <= 8; for (size_t i = 0; i < v.a.size() && flat; i++) if (v.a[i].t == JVal::Arr || v.a[i].t == JVal::Obj) flat = false; }
        out.push_back('[');
        for (size_t i = 0; i < v.a.size(); i++) {
            if (i) out.push_back(',');
            if (!flat) { out.push_back('\n'); out.append((size_t)((level + 1) * indent), ' '); } else if (i && indent >= 0) out.push_back(' ');
            JWrite(v.a[i], out, indent, level + 1);
        }
        if (!flat) { out.push_back('\n'); out.append((size_t)(level * indent), ' '); }
        out.push_back(']'); break; }
    case JVal::Obj: {
        bool flat = indent < 0 || v.o.empty();
        out.push_back('{');
        for (size_t i = 0; i < v.o.size(); i++) {
            if (i) out.push_back(',');
            if (!flat) { out.push_back('\n'); out.append((size_t)((level + 1) * indent), ' '); }
            JWriteStr(v.o[i].first, out); out.push_back(':'); if (indent >= 0) out.push_back(' ');
            JWrite(v.o[i].second, out, indent, level + 1);
        }
        if (!flat) { out.push_back('\n'); out.append((size_t)(level * indent), ' '); }
        out.push_back('}'); break; }
    }
}
inline std::string JDump(const JVal& v, int indent = -1) { std::string s; JWrite(v, s, indent); return s; }

} // namespace ImForge
