#include <jni.h>
#include <android/log.h>
#include <pthread.h>

#include "jsb_bridge.h"
#include "egl_hook.h"
#include "touch_hook.h"
#include "menu.h"
#include "ad_free.h"

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {

pthread_once_t g_init_once = PTHREAD_ONCE_INIT;

void init_once() {
    // 安装渲染 hook（eglSwapBuffers -> ImGui + JS 队列消费）
    egl_hook::install();
    // 安装触摸 hook（CocosTouchHandler -> ImGui 输入）
    touch_hook::install();
    // 免广告功能初始化（解析符号）
    ad_free::init();
    LOGI("gm_mod init done, version=%s", jsb::version());
}

}  // namespace

// 注入器 dlopen 我们的 so 时，__attribute__((constructor)) 会先于 JNI_OnLoad 执行
__attribute__((constructor)) static void gm_mod_ctor() {
    pthread_once(&g_init_once, init_once);
}

// 兜底入口：部分注入器在 dlopen 后主动调用 JNI_OnLoad
extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    jsb::setJavaVM(vm);  // 优先注入 JavaVM，避免依赖 JNI_GetCreatedJavaVMs 链接
    pthread_once(&g_init_once, init_once);
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNI_OnUnload(JavaVM* vm, void* reserved) {
    // 不做清理，避免与游戏生命周期冲突
}
