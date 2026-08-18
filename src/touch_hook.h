#pragma once

namespace touch_hook {

// 对 libcocos.so 导出的 CocosTouchHandler JNI 函数做 inline hook，
// 把触摸事件喂给 ImGui 菜单（menu::onTouch），并透传回游戏。
bool install();

}  // namespace touch_hook
