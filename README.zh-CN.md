<!-- Simplified Chinese player guide for Heavy Loot Auto-Pickup. -->
# DRG 大件自动拾取

[English](README.md)

![大件自动拾取封面，展示大件资源在矿袋 HUD 中的效果](docs/images/modio-cover.png)

在《深岩银河》中，走近已经出土或落地的可存矿大件即可自动拾取。矿袋里可以同时携带多个大件，并在原版存矿点一起倾倒。模组按仅房主安装的方式设计，沿用原版 HUD 和操作按键。

- 大件默认容量为 40，沿用护甲升级和「深口袋」的容量加成。
- 压缩黄金和辛宝石每块占 1 个容量，按原版速度倾倒，每块按原始价值结算。妙绝珠和玉石仍按实际材料数量入袋。
- 掉线时，模组会尝试将尚未存入的按件物品原地掉落。按实际材料数量携带的资源由原版矿物包回收。

## 安装

- **MintCat。** 从 [GitHub Releases](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest) 下载 ZIP，作为本地模组添加并应用。
- **mod.io。** 订阅后在游戏内的模组菜单启用。

切换到 `HeavyLootAutoPickup` 构建前，请先停用旧的 `LargeLootPickup`、`LargeLootPickupBeta` 或 `LargeLootPickupProbe`。要保留水痕碑石的原版搬运方式，可在 Steam 启动选项添加 `-HLAPNoAquarq`。`-LLPNoAquarq` 也仍然有效，使用旧构建时请选择它。

## 构建

安装 Unreal Engine 4.27.2 和 Windows C++ 构建工具后，运行 `pwsh -File scripts/Build-Beta.ps1 -Release` 生成正式 ZIP。

## 版权与许可

Copyright © 2026 LostPatrol。模组原创代码采用 [MIT 许可证](LICENSE)。

封面使用的《深岩银河》实机截图和 HUD 素材归各自权利人所有。[《深岩银河》Steam 商店页](https://store.steampowered.com/app/548430/Deep_Rock_Galactic/)
