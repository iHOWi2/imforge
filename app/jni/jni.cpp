// JNI glue between the Android activity (app/src) and the editor core (editor/app.h).
// Text crosses the border as UTF-8 byte arrays: JNI's own strings are "modified UTF-8", which breaks emoji.
#include <jni.h>
#include <android/log.h>
#include <string>
#include "app.h"

static std::string Str(JNIEnv* env, jbyteArray a) {
    if (!a) return std::string();
    jsize n = env->GetArrayLength(a); std::string s((size_t)n, '\0');
    if (n > 0) env->GetByteArrayRegion(a, 0, n, (jbyte*)&s[0]);
    return s;
}
#define FN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_io_imforge_editor_Native_##name

FN(void, setLocale)(JNIEnv* env, jclass, jbyteArray tag) { App::SetLocale(Str(env, tag).c_str()); }
FN(void, setNativeTextEditor)(JNIEnv*, jclass, jboolean on) { App::SetNativeTextEditor(on != JNI_FALSE); }
FN(void, init)(JNIEnv* env, jclass, jbyteArray dataDir, jbyteArray bundleDir) {
    App::Init(Str(env, dataDir), Str(env, bundleDir));
    __android_log_print(ANDROID_LOG_INFO, "ImForge", "editor core started");
}
FN(void, surfaceCreated)(JNIEnv*, jclass) { App::SurfaceCreated(); }
FN(void, resize)(JNIEnv*, jclass, jint w, jint h, jfloat density) { App::Resize(w, h, density); }
FN(jboolean, frame)(JNIEnv*, jclass) { return App::Frame() ? JNI_TRUE : JNI_FALSE; }
FN(jbyteArray, pollCommand)(JNIEnv* env, jclass) {
    std::string c; if (!App::PollCommand(c)) return 0;
    jbyteArray a = env->NewByteArray((jsize)c.size());
    if (a && !c.empty()) env->SetByteArrayRegion(a, 0, (jsize)c.size(), (const jbyte*)c.data());
    return a;
}
FN(void, touch)(JNIEnv*, jclass, jint action, jint pointer, jfloat x, jfloat y) { App::Touch(action, pointer, x, y); }
FN(void, wheel)(JNIEnv*, jclass, jfloat x, jfloat y, jfloat amount) { App::Wheel(x, y, amount); }
FN(void, text)(JNIEnv* env, jclass, jbyteArray utf8) { App::Text(Str(env, utf8).c_str()); }
FN(void, key)(JNIEnv*, jclass, jint key, jboolean down) { App::Key(key, down != JNI_FALSE); }
FN(void, setClipboard)(JNIEnv* env, jclass, jbyteArray utf8) { App::SetClipboard(Str(env, utf8).c_str()); }
FN(void, filePicked)(JNIEnv* env, jclass, jbyteArray kind, jbyteArray path, jbyteArray name) { App::FilePicked(Str(env, kind).c_str(), Str(env, path).c_str(), Str(env, name).c_str()); }
FN(void, fileSaved)(JNIEnv* env, jclass, jboolean ok, jbyteArray message) { App::FileSaved(ok != JNI_FALSE, Str(env, message).c_str()); }
FN(void, textEdited)(JNIEnv* env, jclass, jbyteArray utf8) { App::TextEdited(Str(env, utf8).c_str()); }
FN(jboolean, back)(JNIEnv*, jclass) { return App::Back() ? JNI_TRUE : JNI_FALSE; }
FN(void, pause)(JNIEnv*, jclass) { App::Pause(); }
FN(void, saveNow)(JNIEnv*, jclass) { App::SaveNow(); }
