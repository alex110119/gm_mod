#pragma once
#include <string>

namespace jsb {

// 由 JNI_OnLoad 注入 JavaVM（Android 上 JNI_GetCreatedJavaVMs 不能直接链接，走 dlsym 兜底）
void setJavaVM(void* vm);

// 初始化：获取 JavaVM 并解析 CocosJavascriptJavaBridge.evalString 符号
// 返回 false 表示环境不满足（无 JavaVM 或符号缺失）
bool init();

// 任意线程调用：将一段 JS 入队，稍后由渲染/JS 线程执行
void queueEval(const std::string& js);

// 渲染线程每帧调用：消费队列并执行 JS（必须在游戏 JS 线程执行，Cocos 3.x 中该线程即 GL 渲染线程）
void flushQueue();

bool isReady();

// 当前游戏运行信息（用于调试日志）
const char* version();

}  // namespace jsb
