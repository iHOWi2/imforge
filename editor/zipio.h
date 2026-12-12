// zipio.h - zip archives and small file helpers (miniz).
#pragma once
#include <string>
#include <vector>

namespace ZipIO {
struct Entry { std::string path; std::string data; };

bool ReadFile(const std::string& path, std::string& out, size_t limit = 64u * 1024u * 1024u);
bool WriteFile(const std::string& path, const std::string& data);       // atomic: temp file + rename
bool CopyFile(const std::string& from, const std::string& to);
void MakeDirs(const std::string& path);
bool Exists(const std::string& path);
bool Remove(const std::string& path);
struct DirItem { std::string name; bool dir; long long size; long long mtime; };
std::vector<DirItem> ListDir(const std::string& path);
// Keeps the base name and replaces everything except letters, digits, "-_.() " (names come from archives and pickers).
std::string SafeName(const std::string& name);
std::string Ext(const std::string& name);                               // lower case, without the dot

bool WriteZip(const std::string& path, const std::vector<Entry>& files, std::string* error);
// Extracts the entries accepted by `want` (called with the normalised path). Refuses archives with too much data.
bool ReadZip(const std::string& path, bool (*want)(const std::string& path, void* user), void* user, std::vector<Entry>& out, std::string* error);
bool IsZip(const std::string& path);
}
