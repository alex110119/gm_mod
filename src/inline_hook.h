#pragma once

namespace ihook {

// arm64 inline hook：
//   把 target 函数开头的 16 字节改写为跳转到 replacement，
//   原指令搬移到 trampoline（经 trampoline 可继续执行原逻辑）。
// 前置条件：target 开头 16 字节内不得有 PC 相对寻址指令（adrp/adr/ldr literal），
//   由 hook() 内部自动检查，不满足则返回 false。
// 成功返回 true，*trampoline_out 为原逻辑入口（可强转为原函数类型调用）。
bool hook(void* target, void* replacement, void** trampoline_out);

}  // namespace ihook
