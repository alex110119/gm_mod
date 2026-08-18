#include "touch_hook.h"

#include <dlfcn.h>
#include <jni.h>
#include <android/log.h>

#include "inline_hook.h"
#include "menu.h"

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace touch_hook {

namespace {

// Cocos 3.x CocosTouchHandler: static native void handleActionDown(int id, float x, float y)
using touch_fn = void (*)(JNIEnv*, jobject, jint, jfloat, jfloat);

touch_fn g_orig_down = nullptr;
touch_fn g_orig_up = nullptr;
touch_fn g_orig_move = nullptr;
touch_fn g_orig_cancel = nullptr;

void onDown(JNIEnv* env, jobject thiz, jint id, jfloat x, jfloat y) {
    if (menu::onTouch(0, x, y) && g_orig_down) return;  // 菜单消费，不透传
    if (g_orig_down) g_orig_down(env, thiz, id, x, y);
}

void onUp(JNIEnv* env, jobject thiz, jint id, jfloat x, jfloat y) {
    if (menu::onTouch(1, x, y) && g_orig_up) return;
    if (g_orig_up) g_orig_up(env, thiz, id, x, y);
}

void onMove(JNIEnv* env, jobject thiz, jint id, jfloat x, jfloat y) {
    if (menu::onTouch(2, x, y) && g_orig_move) return;
    if (g_orig_move) g_orig_move(env, thiz, id, x, y);
}

void onCancel(JNIEnv* env, jobject thiz, jint id, jfloat x, jfloat y) {
    if (menu::onTouch(1, x, y) && g_orig_cancel) return;
    if (g_orig_cancel) g_orig_cancel(env, thiz, id, x, y);
}

bool hookOne(const char* symbol, void* replacement, touch_fn* orig_out) {
    void* addr = dlsym(RTLD_DEFAULT, symbol);
    if (!addr) {
        LOGE("dlsym %s failed", symbol);
        return false;
    }
    void* tramp = nullptr;
    if (!ihook::hook(addr, replacement, &tramp)) {
        LOGE("inline hook %s failed", symbol);
        return false;
    }
    *orig_out = reinterpret_cast<touch_fn>(tramp);
    LOGI("hooked %s at %p", symbol, addr);
    return true;
}

}  // namespace

bool install() {
    bool ok = true;
    ok &= hookOne("Java_com_cocos_lib_CocosTouchHandler_handleActionDown",
                  reinterpret_cast<void*>(onDown), &g_orig_down);
    ok &= hookOne("Java_com_cocos_lib_CocosTouchHandler_handleActionUp",
                  reinterpret_cast<void*>(onUp), &g_orig_up);
    ok &= hookOne("Java_com_cocos_lib_CocosTouchHandler_handleActionMove",
                  reinterpret_cast<void*>(onMove), &g_orig_move);
    ok &= hookOne("Java_com_cocos_lib_CocosTouchHandler_handleActionCancel",
                  reinterpret_cast<void*>(onCancel), &g_orig_cancel);
    return ok;
}

}  // namespace touch_hook
