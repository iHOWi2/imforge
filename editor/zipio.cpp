#include "zipio.h"
#include "miniz.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <algorithm>

namespace ZipIO {

bool ReadFile(const std::string& path, std::string& out, size_t limit) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    out.clear(); char buf[65536]; size_t n; bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) { if (out.size() + n > limit) { ok = false; break; } out.append(buf, n); }
    fclose(f); return ok;
}
bool WriteFile(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false;
    bool ok = data.empty() || fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = (fclose(f) == 0) && ok;
    if (!ok) { remove(tmp.c_str()); return false; }
    return rename(tmp.c_str(), path.c_str()) == 0;
}
bool CopyFile(const std::string& from, const std::string& to) { std::string d; return ReadFile(from, d) && WriteFile(to, d); }
void MakeDirs(const std::string& path) {
    for (size_t i = 1; i <= path.size(); i++) if (i == path.size() || path[i] == '/') mkdir(path.substr(0, i).c_str(), 0755);
}
bool Exists(const std::string& path) { struct stat st; return stat(path.c_str(), &st) == 0; }
bool Remove(const std::string& path) { return remove(path.c_str()) == 0; }
std::vector<DirItem> ListDir(const std::string& path) {
    std::vector<DirItem> out; DIR* d = opendir(path.c_str()); if (!d) return out;
    while (dirent* e = readdir(d)) {
        if (e->d_name[0] == '.') continue;
        struct stat st; if (stat((path + "/" + e->d_name).c_str(), &st) != 0) continue;
        DirItem it; it.name = e->d_name; it.dir = S_ISDIR(st.st_mode); it.size = (long long)st.st_size; it.mtime = (long long)st.st_mtime; out.push_back(it);
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const DirItem& a, const DirItem& b) { return a.name < b.name; });
    return out;
}
std::string SafeName(const std::string& name) {
    size_t s = name.find_last_of("/\\"); std::string base = s == std::string::npos ? name : name.substr(s + 1), out;
    for (size_t i = 0; i < base.size() && out.size() < 96; i++) {
        unsigned char c = (unsigned char)base[i];
        bool ok = c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.' || c == ' ' || c == '(' || c == ')';
        out.push_back(ok ? (char)c : '_');
    }
    while (!out.empty() && (out[0] == '.' || out[0] == ' ')) out.erase(0, 1);
    while (!out.empty() && (out[out.size() - 1] == ' ' || out[out.size() - 1] == '.')) out.erase(out.size() - 1);
    return out;
}
std::string Ext(const std::string& name) {
    size_t d = name.find_last_of('.'); if (d == std::string::npos) return "";
    std::string e = name.substr(d + 1); for (size_t i = 0; i < e.size(); i++) if (e[i] >= 'A' && e[i] <= 'Z') e[i] = (char)(e[i] + 32);
    return e;
}
bool IsZip(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    unsigned char h[4] = { 0, 0, 0, 0 }; size_t n = fread(h, 1, 4, f); fclose(f);
    return n == 4 && h[0] == 'P' && h[1] == 'K' && h[2] == 3 && h[3] == 4;
}
bool WriteZip(const std::string& path, const std::vector<Entry>& files, std::string* error) {
    mz_zip_archive zip; memset(&zip, 0, sizeof(zip));
    std::string tmp = path + ".tmp";
    if (!mz_zip_writer_init_file(&zip, tmp.c_str(), 0)) { if (error) *error = "cannot create the archive"; return false; }
    bool ok = true;
    for (size_t i = 0; i < files.size() && ok; i++) {
        const Entry& e = files[i];
        if (e.path.empty() || e.path[0] == '/' || e.path.find("..") != std::string::npos) continue;
        ok = mz_zip_writer_add_mem(&zip, e.path.c_str(), e.data.data(), e.data.size(), MZ_DEFAULT_LEVEL) != 0;
    }
    ok = ok && mz_zip_writer_finalize_archive(&zip);
    mz_zip_writer_end(&zip);
    if (!ok) { remove(tmp.c_str()); if (error) *error = "cannot write the archive"; return false; }
    if (rename(tmp.c_str(), path.c_str()) != 0) { if (error) *error = "cannot move the archive"; return false; }
    return true;
}
bool ReadZip(const std::string& path, bool (*want)(const std::string&, void*), void* user, std::vector<Entry>& out, std::string* error) {
    mz_zip_archive zip; memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_file(&zip, path.c_str(), 0)) { if (error) *error = "not a zip archive"; return false; }
    const unsigned long long kMaxTotal = 256ull * 1024 * 1024; unsigned long long total = 0; bool ok = true;
    mz_uint n = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < n && ok; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory) continue;
        std::string p = st.m_filename; std::replace(p.begin(), p.end(), '\\', '/');
        if (!want(p, user)) continue;
        total += st.m_uncomp_size;
        if (st.m_uncomp_size > 64ull * 1024 * 1024 || total > kMaxTotal) { if (error) *error = "the archive is too large"; ok = false; break; }
        Entry e; e.path = p; e.data.resize((size_t)st.m_uncomp_size);
        if (st.m_uncomp_size && !mz_zip_reader_extract_to_mem(&zip, i, &e.data[0], e.data.size(), 0)) { if (error) *error = "damaged archive entry: " + p; ok = false; break; }
        out.push_back(e);
    }
    mz_zip_reader_end(&zip);
    return ok;
}

} // namespace ZipIO
