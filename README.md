<!-- Player installation and behavior for the Large Loot Pickup mod. -->
# DRG 大件自动拾取

走近已经出土或落地的可存矿大件即可拾取。房主安装即可运行，客机沿用原版 HUD、存矿点和交互按键。

- 大件默认容量 40，沿用护甲和深口袋的容量加成。
- 压缩黄金和辛宝石按件入袋、按原版速度倾倒，每件照原始数量结算。妙绝珠和玉石仍按实际材料数量入袋。
- 掉线时，尚未存入的按件物品尝试恢复为原物件。按实际数量入袋的资源由原版矿物包回收。

## 安装

从 [GitHub Releases](https://github.com/LostPatrol/LargeLootPickup/releases/latest) 下载 `LargeLootPickup-1.0.0.zip`，在 MintCat 中添加本地模组并应用。使用同一模组的订阅发布时，请在游戏的模组菜单启用。更新前请关闭旧版 `LargeLootPickupBeta` 或 `LargeLootPickupProbe`。

在 Steam 启动选项添加 `-LLPNoAquarq` 可保留水痕碑石的原版搬运方式。

## 构建

使用 Unreal Engine 4.27.2 和 Windows C++ 构建工具。运行 `pwsh -File scripts/Build-Beta.ps1 -Release` 生成正式 ZIP。
