#include "ad_free.h"

#include <android/log.h>
#include <atomic>

#include "jsb_bridge.h"

#define LOG_TAG "gm_mod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace ad_free {

namespace {

std::atomic<bool> g_enabled{false};

// 注入一次的补丁：覆盖 sdk.showVideo，开关开启时跳过 Java 广告播放，
// 直接走 sdk.onVideoCb("2")（"2" 表示播放成功），触发游戏自身的发奖回调 videoCb(2)。
const char* kJsPatch = R"JS((function(){
    try {
        if (window.__gmAdFreePatched) return;
        window.__gmAdFreePatched = true;
        var sdk = (window.SdkUtil && window.SdkUtil.getSdk) ? window.SdkUtil.getSdk() : window.SdkUtil;
        if (!sdk || typeof sdk.showVideo !== 'function') { console.log('[gm_mod] sdk.showVideo not found'); return; }
        var origShowVideo = sdk.showVideo;
        sdk.showVideo = function(cb, vid) {
            if (window.__gmAdFree) {
                try {
                    this.videoCb = cb;
                    if (typeof this.onVideoCb === 'function') this.onVideoCb('2');
                    console.log('[gm_mod] ad skipped, reward granted');
                } catch (e) { console.log('[gm_mod] adfree err', e); }
                return;
            }
            return origShowVideo.call(this, cb, vid);
        };
        console.log('[gm_mod] adfree patch ok');
    } catch (e) { console.log('[gm_mod] adfree patch failed', e); }
})();)JS";

}  // namespace

void init() {
    // 注入补丁（幂等）。若注入时 SDK 尚未初始化，后续 setEnabled 会再次注入。
    jsb::queueEval(kJsPatch);
}

bool isEnabled() { return g_enabled.load(); }

void setEnabled(bool on) {
    g_enabled.store(on);
    if (on) {
        jsb::queueEval("window.__gmAdFree=true;");
    } else {
        jsb::queueEval("window.__gmAdFree=false;");
    }
    jsb::queueEval(kJsPatch);  // 确保补丁已注入
    LOGI("ad free %s", on ? "ON" : "OFF");
}

}  // namespace ad_free
