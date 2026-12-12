// gfx.h - minimal GLES2 renderer for ImGui draw data (with scale / offset, so a second ImGui context can be shown zoomed).
#pragma once
#include "imgui.h"

namespace Gfx {
void Init();                                            // after the GL context is created
unsigned CreateTexture(const unsigned char* rgba, int w, int h);
void DeleteTexture(unsigned tex);
unsigned LoadImage(const char* path, int* w, int* h);   // PNG / JPEG / BMP, 0 on failure
void UploadFontAtlas(ImFontAtlas* atlas, unsigned* tex);
int MaxTextureSize();
void Clear(int fbW, int fbH, float r, float g, float b);
// Draws at pos * scale + offset (framebuffer pixels), clipped to the rectangle clip (x0, y0, x1, y1).
void Render(ImDrawData* dd, int fbW, int fbH, float scale, ImVec2 offset, ImVec4 clip);
bool ReadPixels(int fbW, int fbH, unsigned char* rgb);  // bottom-up RGB, for screenshots of the desktop host
}
