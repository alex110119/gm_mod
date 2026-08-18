#pragma once

namespace ad_free {

// 免广告获取奖励：hook 激励视频播放路径，跳过播放直接发奖。
// 游戏是 release 包且广告 SDK 众多，这里通过 JSB eval 驱动游戏自己的奖励回调。
void init();

bool isEnabled();
void setEnabled(bool on);

}  // namespace ad_free
