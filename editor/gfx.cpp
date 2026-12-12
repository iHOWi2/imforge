#include "gfx.h"
#include <GLES2/gl2.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#include "stb_image.h"

namespace Gfx {

static GLuint gProg, gVbo, gIbo;
static GLint gScale, gOffset, gTex, gPos, gUV, gCol;

static GLuint Compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, 0); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(s, sizeof(log), 0, log); fprintf(stderr, "shader: %s\n", log); }
    return s;
}
void Init() {
    static const char* vs = "uniform vec2 uScale; uniform vec2 uOffset; attribute vec2 aPos; attribute vec2 aUV; attribute vec4 aCol; varying vec2 vUV; varying vec4 vCol;\n"
                            "void main() { vUV = aUV; vCol = aCol; gl_Position = vec4(aPos * uScale + uOffset, 0.0, 1.0); }\n";
    static const char* fs = "#ifdef GL_ES\nprecision mediump float;\n#endif\nuniform sampler2D uTex; varying vec2 vUV; varying vec4 vCol;\n"
                            "void main() { gl_FragColor = vCol * texture2D(uTex, vUV); }\n";
    GLuint v = Compile(GL_VERTEX_SHADER, vs), f = Compile(GL_FRAGMENT_SHADER, fs);
    gProg = glCreateProgram(); glAttachShader(gProg, v); glAttachShader(gProg, f); glLinkProgram(gProg);
    gScale = glGetUniformLocation(gProg, "uScale"); gOffset = glGetUniformLocation(gProg, "uOffset"); gTex = glGetUniformLocation(gProg, "uTex");
    gPos = glGetAttribLocation(gProg, "aPos"); gUV = glGetAttribLocation(gProg, "aUV"); gCol = glGetAttribLocation(gProg, "aCol");
    glGenBuffers(1, &gVbo); glGenBuffers(1, &gIbo);
}
unsigned CreateTexture(const unsigned char* rgba, int w, int h) {
    GLuint t = 0; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return t;
}
void DeleteTexture(unsigned tex) { if (tex) { GLuint t = tex; glDeleteTextures(1, &t); } }
int MaxTextureSize() { GLint m = 2048; glGetIntegerv(GL_MAX_TEXTURE_SIZE, &m); return m; }
unsigned LoadImage(const char* path, int* w, int* h) {
    int iw = 0, ih = 0, comp = 0; unsigned char* px = stbi_load(path, &iw, &ih, &comp, 4);
    if (!px) return 0;
    unsigned t = 0;
    if (iw > 0 && ih > 0 && iw <= MaxTextureSize() && ih <= MaxTextureSize()) { t = CreateTexture(px, iw, ih); if (w) *w = iw; if (h) *h = ih; }
    stbi_image_free(px);
    return t;
}
void UploadFontAtlas(ImFontAtlas* atlas, unsigned* tex) {
    unsigned char* px; int w, h; atlas->GetTexDataAsRGBA32(&px, &w, &h);
    if (*tex) DeleteTexture(*tex);
    *tex = CreateTexture(px, w, h);
    atlas->SetTexID((ImTextureID)(intptr_t)*tex);
    atlas->ClearTexData();
}
void Clear(int fbW, int fbH, float r, float g, float b) {
    glViewport(0, 0, fbW, fbH); glDisable(GL_SCISSOR_TEST); glClearColor(r, g, b, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
}
void Render(ImDrawData* dd, int fbW, int fbH, float scale, ImVec2 off, ImVec4 clip) {
    if (!dd || dd->CmdListsCount == 0 || fbW <= 0 || fbH <= 0) return;
    glViewport(0, 0, fbW, fbH);
    glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glEnable(GL_SCISSOR_TEST);
    glUseProgram(gProg); glActiveTexture(GL_TEXTURE0); glUniform1i(gTex, 0);
    glUniform2f(gScale, 2.0f * scale / (float)fbW, -2.0f * scale / (float)fbH);
    glUniform2f(gOffset, 2.0f * off.x / (float)fbW - 1.0f, 1.0f - 2.0f * off.y / (float)fbH);
    glBindBuffer(GL_ARRAY_BUFFER, gVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gIbo);
    glEnableVertexAttribArray((GLuint)gPos); glEnableVertexAttribArray((GLuint)gUV); glEnableVertexAttribArray((GLuint)gCol);
    glVertexAttribPointer((GLuint)gPos, 2, GL_FLOAT, GL_FALSE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, pos));
    glVertexAttribPointer((GLuint)gUV, 2, GL_FLOAT, GL_FALSE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, uv));
    glVertexAttribPointer((GLuint)gCol, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, col));
    for (int n = 0; n < dd->CmdListsCount; n++) {
        const ImDrawList* cl = dd->CmdLists[n];
        if (cl->VtxBuffer.Size > 65535) continue;    // 16-bit indices
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)cl->VtxBuffer.Size * (GLsizeiptr)sizeof(ImDrawVert), cl->VtxBuffer.Data, GL_STREAM_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)cl->IdxBuffer.Size * (GLsizeiptr)sizeof(ImDrawIdx), cl->IdxBuffer.Data, GL_STREAM_DRAW);
        for (int i = 0; i < cl->CmdBuffer.Size; i++) {
            const ImDrawCmd* c = &cl->CmdBuffer[i];
            if (c->UserCallback) continue;
            float x0 = c->ClipRect.x * scale + off.x, y0 = c->ClipRect.y * scale + off.y, x1 = c->ClipRect.z * scale + off.x, y1 = c->ClipRect.w * scale + off.y;
            if (x0 < clip.x) x0 = clip.x; if (y0 < clip.y) y0 = clip.y; if (x1 > clip.z) x1 = clip.z; if (y1 > clip.w) y1 = clip.w;
            if (x1 <= x0 || y1 <= y0) continue;
            glScissor((GLint)x0, (GLint)((float)fbH - y1), (GLsizei)(x1 - x0), (GLsizei)(y1 - y0));
            glBindTexture(GL_TEXTURE_2D, (GLuint)(intptr_t)c->GetTexID());
            glDrawElements(GL_TRIANGLES, (GLsizei)c->ElemCount, GL_UNSIGNED_SHORT, (void*)(intptr_t)(c->IdxOffset * sizeof(ImDrawIdx)));
        }
    }
    glDisable(GL_SCISSOR_TEST);
}
bool ReadPixels(int fbW, int fbH, unsigned char* rgb) {
    std::vector<unsigned char> tmp((size_t)fbW * (size_t)fbH * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, fbW, fbH, GL_RGBA, GL_UNSIGNED_BYTE, tmp.data());
    for (size_t i = 0, n = (size_t)fbW * (size_t)fbH; i < n; i++) { rgb[i * 3] = tmp[i * 4]; rgb[i * 3 + 1] = tmp[i * 4 + 1]; rgb[i * 3 + 2] = tmp[i * 4 + 2]; }
    return true;
}

} // namespace Gfx
