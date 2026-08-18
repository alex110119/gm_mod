#include "menu.h"

#include <android/log.h>
#include <atomic>
#include <mutex>
#include <vector>

#include "imgui.h"
#include "jsb_bridge.h"
#include "ad_free.h"

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace menu {

namespace {

// ---------- 触摸事件（触摸线程 -> 渲染线程） ----------
struct TouchEvent {
    int action;  // 0 down, 1 up, 2 move
    float x, y;
};

std::mutex g_event_mutex;
std::vector<TouchEvent> g_events;

// 浮标/菜单区域（渲染线程更新，触摸线程读取）
std::atomic<float> g_fab_x{0}, g_fab_y{0}, g_fab_w{0}, g_fab_h{0};
std::atomic<float> g_menu_x{0}, g_menu_y{0}, g_menu_w{0}, g_menu_h{0};
std::atomic<bool> g_consuming{false};
std::atomic<bool> g_visible{false};

// 菜单状态
bool g_gm_enabled = false;
bool g_dice_enabled = false;
bool g_ad_free_enabled = false;
bool g_confirm_init = false;
bool g_show_dice = false;

// ---------- JS 命令 ----------
const char* kJsEnableGM =
    "try{var m=System.get('chunks:///_virtual/TestCheatModule.ts');"
    "m.ENABLED=true;console.log('[gm_mod] GM enabled')}catch(e){console.log('[gm_mod] enable GM failed',e)}";
const char* kJsDisableGM =
    "try{var m=System.get('chunks:///_virtual/TestCheatModule.ts');"
    "m.ENABLED=false;console.log('[gm_mod] GM disabled')}catch(e){}";
const char* kJsMaxUnlock =
    "try{System.get('chunks:///_virtual/TestCheatModule.ts').maxLevelAndUnlockAll()}catch(e){}";
const char* kJsInitGame =
    "try{System.get('chunks:///_virtual/TestCheatModule.ts').initializeGameData()}catch(e){}";
const char* kJsDiceOn =
    "(function(){try{var s=cc.director.getScene();"
    "if(!s.getChildByName('DiceTestPanelHost')){"
    "var n=new cc.Node('DiceTestPanelHost');n.addComponent('MapDiceTestComp');s.addChild(n)}}catch(e){}})()";
const char* kJsDiceOff =
    "(function(){try{var s=cc.director.getScene();"
    "var n=s.getChildByName('DiceTestPanelHost');if(n)n.destroy()}catch(e){}})()";

bool pointInRect(float x, float y, float rx, float ry, float rw, float rh) {
    return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}

void applyPendingEvents() {
    std::lock_guard<std::mutex> lock(g_event_mutex);
    if (g_events.empty()) return;
    ImGuiIO& io = ImGui::GetIO();
    for (const auto& ev : g_events) {
        switch (ev.action) {
            case 0:
                io.AddMousePosEvent(ev.x, ev.y);
                io.AddMouseButtonEvent(0, true);
                break;
            case 1:
                io.AddMouseButtonEvent(0, false);
                break;
            default:
                io.AddMousePosEvent(ev.x, ev.y);
                break;
        }
    }
    g_events.clear();
}

}  // namespace

bool onTouch(int action, float x, float y) {
    {
        std::lock_guard<std::mutex> lock(g_event_mutex);
        if (g_events.size() < 64) g_events.push_back({action, x, y});
    }

    if (action == 0) {
        // 按下：若落在浮标或菜单区域内，则消费本次触摸序列（不透传给游戏）
        bool in_fab = pointInRect(x, y, g_fab_x.load(), g_fab_y.load(),
                                  g_fab_w.load(), g_fab_h.load());
        bool in_menu = g_visible.load() &&
                       pointInRect(x, y, g_menu_x.load(), g_menu_y.load(),
                                   g_menu_w.load(), g_menu_h.load());
        g_consuming.store(in_fab || in_menu);
    } else if (action == 1) {
        g_consuming.store(false);
    }
    return g_consuming.load();
}

void render() {
    applyPendingEvents();

    ImGuiIO& io = ImGui::GetIO();

    // ---------- 浮标（始终可见） ----------
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowBgAlpha(0.7f);
    ImGuiWindowFlags fab_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize;
    if (ImGui::Begin("##fab", nullptr, fab_flags)) {
        if (ImGui::Button(g_visible.load() ? "GM v0.1 ▼" : "GM v0.1 ▶")) {
            g_visible.store(!g_visible.load());
        }
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 size = ImGui::GetWindowSize();
        g_fab_x.store(pos.x);
        g_fab_y.store(pos.y);
        g_fab_w.store(size.x);
        g_fab_h.store(size.y);
    }
    ImGui::End();

    // ---------- 主菜单 ----------
    if (g_visible.load()) {
        ImGui::SetNextWindowPos(ImVec2(0, g_fab_h.load() + 4));
        ImGui::Begin("GM Mod v0.1", nullptr,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
        {
            ImVec2 pos = ImGui::GetWindowPos();
            ImVec2 size = ImGui::GetWindowSize();
            g_menu_x.store(pos.x);
            g_menu_y.store(pos.y);
            g_menu_w.store(size.x);
            g_menu_h.store(size.y);
        }

        if (ImGui::Checkbox("测试金手指 (GM 面板)", &g_gm_enabled)) {
            jsb::queueEval(g_gm_enabled ? kJsEnableGM : kJsDisableGM);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("开启后进游戏设置页会出现\n一键满级+全解锁 / 一键初始化");
        }

        if (ImGui::Button("一键满级 + 全解锁")) {
            jsb::queueEval(kJsMaxUnlock);
            LOGI("queued maxLevelAndUnlockAll");
        }

        if (ImGui::Button("一键初始化")) {
            g_confirm_init = true;
        }
        if (g_confirm_init) {
            ImGui::SameLine();
            ImGui::Text("将清空进度，确认？");
            if (ImGui::Button("确认执行")) {
                jsb::queueEval(kJsInitGame);
                g_confirm_init = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("取消")) g_confirm_init = false;
        }

        ImGui::Separator();

        if (ImGui::Checkbox("骰子控制面板", &g_show_dice)) {
            jsb::queueEval(g_show_dice ? kJsDiceOn : kJsDiceOff);
        }
        if (g_show_dice) {
            ImGui::TextDisabled("地图上出现骰子面板，可指定下一轮点数");
        }

        ImGui::Separator();

        if (ImGui::Checkbox("免广告获取奖励", &g_ad_free_enabled)) {
            ad_free::setEnabled(g_ad_free_enabled);
        }

        ImGui::End();
    }
}

bool isVisible() { return g_visible.load(); }

}  // namespace menu
