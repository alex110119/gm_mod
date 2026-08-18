#pragma once

namespace menu {

// 触摸输入（来自 touch_hook，任意线程）：action 0=down 1=up 2=move
// 坐标使用 GL 视口像素坐标（左上原点）
// 返回 true 表示本次触摸被菜单消费，调用方不应再透传给游戏
bool onTouch(int action, float x, float y);

// 渲染线程每帧调用：绘制浮标与菜单（必须在 ImGui::NewFrame 之后）
void render();

bool isVisible();

}  // namespace menu
