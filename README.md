<!-- Player guide for Heavy Loot Auto-Pickup. -->
# Heavy Loot Auto-Pickup

[简体中文](README.zh-CN.md)

[![Latest release](https://img.shields.io/github/v/release/LostPatrol/HeavyLootAutoPickup?label=release&color=58a6ff&logo=github)](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest)
[![GitHub stars](https://img.shields.io/github/stars/LostPatrol/HeavyLootAutoPickup?style=flat&label=GitHub%20stars&color=2ea043)](https://github.com/LostPatrol/HeavyLootAutoPickup/stargazers)
[![Subscribe on mod.io](https://img.shields.io/badge/mod.io-subscribe-00b0b9)](https://mod.io/g/drg/m/heavy-loot-auto-pickup)
[![MIT license](https://img.shields.io/github/license/LostPatrol/HeavyLootAutoPickup?color=97ca00)](LICENSE)

![Heavy Loot Auto-Pickup cover showing heavy objects in the mineral inventory HUD](docs/images/modio-cover.png)

Automatically pick up supported heavy objects in Deep Rock Galactic by walking near them once they are unearthed or on the ground. Carry several items in your mineral bag and deposit them at the usual deposit points. The mod is designed for host-only installation and uses the game's existing HUD and controls.

- The default capacity is 40. Armor upgrades and the Deep Pockets perk still apply.
- Compressed Gold and Bittergems take one inventory unit each and deposit at the normal rate. Each piece credits its original value. Enor Pearls and Jadiz still add their material amounts to your bag.
- On disconnect, the mod attempts to drop undeposited items counted by piece. Resources carried as material amounts go into the game's mineral pouch.

## Installation

The build with Memory Core support targets Season 07.

- **MintCat.** Download the ZIP from [GitHub Releases](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest). Add it as a local mod and apply it.
- **mod.io.** Subscribe and enable the mod in the in-game mod menu.

When switching to a build named `HeavyLootAutoPickup`, disable earlier `LargeLootPickup`, `LargeLootPickupBeta`, or `LargeLootPickupProbe` installs first.

## Settings

Enable [Mod Hub](https://mod.io/g/drg/m/mod-hub) to configure pickup. As host, press **H** and open **Heavy Loot Auto-Pickup → Auto-Pickup**. Click any of the 23 item cards to toggle pickup. Disabled cards are dimmed. Changes apply to new pickups immediately and save automatically. The page content follows the game's English or Simplified Chinese language setting.

New configurations start with Aquarq, Alien Egg, Ommoran Heartstone, and Data Rack disabled. The other 19 items start enabled. This includes the Season 07 Memory Core, which becomes eligible when the crashed pod unlocks the core. The `-HLAPNoAquarq` and `-LLPNoAquarq` launch options force Aquarq auto-pickup off.

![In-game Mod Hub settings in English with the default auto-pickup configuration](docs/images/mod-hub-settings.png)

## Build

With Unreal Engine 4.27.2 and the Windows C++ build tools installed, run `pwsh -File scripts/Build-Beta.ps1 -Release` to build the ZIP. The script stages the pinned Mod Hub editor interfaces automatically.

## Copyright and license

Copyright © 2026 LostPatrol. The mod's original source code is available under the [MIT License](LICENSE).

The cover uses a Deep Rock Galactic gameplay screenshot and HUD assets. These assets belong to their respective rights holders. [Deep Rock Galactic on Steam](https://store.steampowered.com/app/548430/Deep_Rock_Galactic/)
