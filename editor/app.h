// app.h - the interface between the ImForge editor (portable C++) and its host (Android activity, desktop window).
#pragma once
#include <string>

namespace App {

// dataDir: writable (projects/, assets/, export/, settings.json). bundleDir: read-only resources
// (fonts/ and bundle/{imgui,lua,runtime,templates} - the sources that go into exported archives).
void Init(const std::string& dataDir, const std::string& bundleDir);
void SurfaceCreated();                                   // GL context was (re)created
void Resize(int width, int height, float density);       // framebuffer size in pixels, pixels per dp
bool Frame();                                            // draws one frame on the GL thread

// Input. Safe to call from another thread than Frame().
enum { TouchDown = 0, TouchUp = 1, TouchMove = 2, TouchCancel = 3, Hover = 4 };
void Touch(int action, int pointer, float x, float y);
void Wheel(float x, float y, float amount);
void Text(const char* utf8);
enum { KeyBackspace = 0, KeyEnter, KeyLeft, KeyRight, KeyDelete, KeyTab, KeyUp, KeyDown, KeyHome, KeyEnd, KeyEscape, KeyCount };
void Key(int key, bool down);
void SetClipboard(const char* utf8);                     // the host reports the system clipboard text
void FilePicked(const char* kind, const char* path, const char* displayName);   // empty path: cancelled
void FileSaved(bool ok, const char* message);
void TextEdited(const char* utf8);                       // result of the host's own text editor ("edit" request)
void SetLocale(const char* tag);                         // e.g. "ru-RU"; call before Init()
void SetNativeTextEditor(bool available);
bool Back();                                             // false: nothing to close, the host may leave
void Pause();                                            // going to the background: saves on the next frame
void SaveNow();                                          // saves immediately; call on the thread that calls Frame()

// Requests for the host, one per call, in order:
//   "kbd 1" / "kbd 2" (numeric) / "kbd 0"      show or hide the soft keyboard
//   "pick <kind>"                               kind: project | font | image -> FilePicked()
//   "save <path>\t<name>"                       let the user store the file somewhere -> FileSaved()
//   "share <path>\t<name>"                      share sheet
//   "clip <text>"                               set the system clipboard
//   "url <address>"                             open in a browser
//   "edit <title>\t<text>"                      edit a long text in the host's editor -> TextEdited()
bool PollCommand(std::string& out);

// Test hooks of the desktop host.
std::string DebugState();
bool DebugCommand(const std::string& cmd);

} // namespace App
