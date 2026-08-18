#include "egl_hook.h"

#include <EGL/egl.h>
#include <android/log.h>

#include "xhook.h"
#include "imgui.h"
#include "imgui_impl_opengl3.h"

#include "jsb_bridge.h"
#include "menu.h"

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace egl_hook {

namespace {

using eglSwapBuffers_t = EGLBoolean (*)(EGLDisplay, EGLSurface);
eglSwapBuffers_t g_orig = nullptr;

bool g_jsb_ready = false;
bool g_imgui_ready = false;

EGLBoolean my_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    // 首次：初始化 JS 桥（需要 JavaVM，游戏运行中必然存在）
    if (!g_jsb_ready) {
        g_jsb_ready = jsb::init();
        if (g_jsb_ready) LOGI("jsb bridge ready");
    }

    // 首次：初始化 ImGui（必须在 GL 上下文有效的线程，eglSwapBuffers 即 GL 线程）
    if (g_jsb_ready && !g_imgui_ready) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;   // 不落盘配置
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.FontGlobalScale = 1.6f;  // 高清屏适当放大

        if (ImGui_ImplOpenGL3_Init("#version 300 es")) {
            g_imgui_ready = true;
            LOGI("imgui initialized");
        } else {
            LOGE("ImGui_ImplOpenGL3_Init failed");
        }
    }

    // 每帧：消费 JS 命令队列（本线程即 Cocos JS/渲染线程，eval 安全）
    if (g_jsb_ready) jsb::flushQueue();

    // 每帧：渲染菜单
    if (g_imgui_ready) {
        // 更新显示尺寸（跟随 surface 旋转/尺寸变化）
        EGLint w = 0, h = 0;
        if (eglQuerySurface(dpy, surface, EGL_WIDTH, &w) &&
            eglQuerySurface(dpy, surface, EGL_HEIGHT, &h)) {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
            io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();
        menu::render();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    return g_orig ? g_orig(dpy, surface) : EGL_FALSE;
}

}  // namespace

bool install() {
    int rc = xhook_register("libcocos\\.so", "eglSwapBuffers",
                            reinterpret_cast<void*>(my_eglSwapBuffers),
                            reinterpret_cast<void**>(&g_orig));
    if (rc != 0) {
        LOGE("xhook_register eglSwapBuffers failed: %d", rc);
        return false;
    }
    // 对已加载的 so 立即生效
    xhook_refresh(0);
    LOGI("eglSwapBuffers hooked, orig=%p", g_orig);
    return g_orig != nullptr;
}

}  // namespace egl_hook
