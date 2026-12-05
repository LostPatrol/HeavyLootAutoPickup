<!-- Simplified Chinese player guide for Heavy Loot Auto-Pickup. -->
# DRG 大件自动拾取

[English](README.md)

[![最新版本](https://img.shields.io/github/v/release/LostPatrol/HeavyLootAutoPickup?label=release&color=58a6ff&logo=github)](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest)
[![GitHub 星标](https://img.shields.io/github/stars/LostPatrol/HeavyLootAutoPickup?style=flat&label=GitHub%20stars&color=2ea043)](https://github.com/LostPatrol/HeavyLootAutoPickup/stargazers)
[![mod.io 订阅入口](https://img.shields.io/badge/mod.io-subscribe-00b0b9)](https://mod.io/g/drg/m/heavy-loot-auto-pickup)
[![MIT 许可证](https://img.shields.io/github/license/LostPatrol/HeavyLootAutoPickup?color=97ca00)](LICENSE)

![大件自动拾取封面，展示大件资源在矿袋 HUD 中的效果](docs/images/modio-cover.png)

在《深岩银河》中，走近已经出土或落地的可存矿大件即可自动拾取。矿袋里可以同时携带多个大件，并在原版存矿点一起倾倒。模组按仅房主安装的方式设计，沿用原版 HUD 和操作按键。

- 大件默认容量为 40，沿用护甲升级和「深口袋」的容量加成。
- 压缩黄金和辛宝石每块占 1 个容量，按原版速度倾倒，每块按原始价值结算。妙绝珠和玉石仍按实际材料数量入袋。
- 掉线时，模组会尝试将尚未存入的按件物品原地掉落。按实际材料数量携带的资源由原版矿物包回收。

## 安装

支持存储核心的构建适用于第 7 赛季。

- **MintCat。** 从 [GitHub Releases](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest) 下载 ZIP，作为本地模组添加并应用。
- **mod.io。** 订阅后在游戏内的模组菜单启用。

切换到 `HeavyLootAutoPickup` 构建前，请先停用旧的 `LargeLootPickup`、`LargeLootPickupBeta` 或 `LargeLootPickupProbe`。

## 配置

启用 [Mod Hub](https://mod.io/g/drg/m/mod-hub) 后，房主按 **H**，打开 **Heavy Loot Auto-Pickup → Auto-Pickup**。点击任一物品卡片即可切换，关闭后卡片会变暗。23 种物品可独立设置，更改立即影响新的拾取，并自动保存。页面内容随游戏语言切换简体中文或英文。

新配置默认关闭水痕碑石、外星虫蛋、奥魔兰心之石和数据储存器（Data Rack），其余 19 项开启。第 7 赛季的存储核心默认开启，等坠毁空降舱解锁核心后才可自动拾取。`-HLAPNoAquarq` 和 `-LLPNoAquarq` 启动参数可强制关闭水痕碑石的自动拾取。

![游戏内英文 Mod Hub 配置页，展示默认自动拾取设置](docs/images/mod-hub-settings.png)

## 构建

安装 Unreal Engine 4.27.2 和 Windows C++ 构建工具后，运行 `pwsh -File scripts/Build-Beta.ps1 -Release` 生成 ZIP。脚本会自动准备固定版本的 Mod Hub 编辑器接口。

## 版权与许可

Copyright © 2026 LostPatrol。模组原创代码采用 [MIT 许可证](LICENSE)。

封面使用的《深岩银河》实机截图和 HUD 素材归各自权利人所有。[《深岩银河》Steam 商店页](https://store.steampowered.com/app/548430/Deep_Rock_Galactic/)
