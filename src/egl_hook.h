#pragma once

namespace egl_hook {

// 通过 xHook(PLT) 替换 libcocos.so 对 eglSwapBuffers 的调用
// 在每帧 swap 前渲染 ImGui 菜单并消费 JS 命令队列
bool install();

}  // namespace egl_hook
