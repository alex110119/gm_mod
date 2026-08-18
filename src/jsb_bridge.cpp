#include "jsb_bridge.h"

#include <jni.h>
#include <dlfcn.h>
#include <android/log.h>
#include <mutex>
#include <vector>

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace jsb {

namespace {

JavaVM* g_vm = nullptr;
void (*g_eval_string)(JNIEnv*, jclass, jstring) = nullptr;

std::mutex g_queue_mutex;
std::vector<std::string> g_queue;

const char* kEvalSymbol = "Java_com_cocos_lib_CocosJavascriptJavaBridge_evalString";

}  // namespace

void setJavaVM(void* vm) {
    if (vm) g_vm = static_cast<JavaVM*>(vm);
}

bool init() {
    if (g_vm && g_eval_string) return true;

    // 获取 JavaVM：优先使用 JNI_OnLoad 注入的；兜底用 dlsym 动态解析
    // JNI_GetCreatedJavaVMs（Android 上由 libnativehelper 提供，不链接以免产生未定义符号）
    if (!g_vm) {
        using GetCreatedVMsFn = jint (*)(JavaVM**, jsize, jsize*);
        static GetCreatedVMsFn get_created_vms = nullptr;
        if (!get_created_vms) {
            get_created_vms = reinterpret_cast<GetCreatedVMsFn>(
                dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs"));
        }
        if (get_created_vms) {
            jsize count = 0;
            if (get_created_vms(&g_vm, 1, &count) == JNI_OK && count < 1) g_vm = nullptr;
        }
        if (!g_vm) {
            LOGE("JavaVM unavailable");
            return false;
        }
    }

    // 解析 Cocos JSB eval 桥（libcocos.so 导出符号）
    if (!g_eval_string) {
        void* sym = dlsym(RTLD_DEFAULT, kEvalSymbol);
        if (!sym) {
            LOGE("dlsym %s failed: %s", kEvalSymbol, dlerror());
            return false;
        }
        g_eval_string = reinterpret_cast<void (*)(JNIEnv*, jclass, jstring)>(sym);
        LOGI("evalString bridge resolved at %p", sym);
    }
    return true;
}

void queueEval(const std::string& js) {
    std::lock_guard<std::mutex> lock(g_queue_mutex);
    if (g_queue.size() < 256) g_queue.push_back(js);
}

void flushQueue() {
    if (g_queue.empty() || !g_vm || !g_eval_string) return;

    std::vector<std::string> batch;
    {
        std::lock_guard<std::mutex> lock(g_queue_mutex);
        batch.swap(g_queue);
    }
    if (batch.empty()) return;

    JNIEnv* env = nullptr;
    if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        // 本线程未附着到 Java 虚拟机：attach（渲染线程通常已是 Java 线程）
        if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
    }

    for (const auto& js : batch) {
        jstring jstr = env->NewStringUTF(js.c_str());
        if (jstr) {
            g_eval_string(env, nullptr, jstr);
            env->DeleteLocalRef(jstr);
        }
    }
}

bool isReady() { return g_vm != nullptr && g_eval_string != nullptr; }

const char* version() { return "0.1.0"; }

}  // namespace jsb
