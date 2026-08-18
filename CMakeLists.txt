cmake_minimum_required(VERSION 3.22)
project(gm_mod LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT ANDROID)
    message(FATAL_ERROR "This project must be built with the Android NDK toolchain")
endif()

# ---------- ImGui ----------
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

# ---------- xHook (PLT hook for eglSwapBuffers) ----------
set(XHOOK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/xhook)
set(XHOOK_SOURCES
    ${XHOOK_DIR}/xhook.c
    ${XHOOK_DIR}/xh_core.c
    ${XHOOK_DIR}/xh_elf.c
    ${XHOOK_DIR}/xh_version.c
    ${XHOOK_DIR}/xh_log.c
    ${XHOOK_DIR}/xh_util.c
)

# ---------- 主模块 ----------
add_library(gm_mod SHARED
    src/gm_mod.cpp
    src/jsb_bridge.cpp
    src/egl_hook.cpp
    src/inline_hook.cpp
    src/touch_hook.cpp
    src/menu.cpp
    src/ad_free.cpp
    ${IMGUI_SOURCES}
    ${XHOOK_SOURCES}
)

target_include_directories(gm_mod PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${XHOOK_DIR}
)

target_compile_definitions(gm_mod PRIVATE
    IMGUI_IMPL_OPENGL_ES3
    GL_GLEXT_PROTOTYPES
)

target_compile_options(gm_mod PRIVATE -fvisibility=hidden -ffunction-sections -fdata-sections)
target_link_options(gm_mod PRIVATE -Wl,--gc-sections)

target_link_libraries(gm_mod
    log
    android
    dl
    EGL
    GLESv3
)

# 导出 JNI_OnLoad（注入器可能触发它）
set_target_properties(gm_mod PROPERTIES
    PREFIX ""
    OUTPUT_NAME "gm_mod"
)
