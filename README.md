<!-- Player guide for Heavy Loot Auto-Pickup. -->
# Heavy Loot Auto-Pickup

[简体中文](README.zh-CN.md)

![Heavy Loot Auto-Pickup cover showing heavy objects in the mineral inventory HUD](docs/images/modio-cover.png)

Automatically pick up supported heavy objects in Deep Rock Galactic by walking near them once they are unearthed or on the ground. Carry several items in your mineral bag and deposit them at the usual deposit points. The mod is designed for host-only installation and uses the game's existing HUD and controls.

- The default capacity is 40. Armor upgrades and the Deep Pockets perk still apply.
- Compressed Gold and Bittergems take one inventory unit each and deposit at the normal rate. Each piece credits its original value. Enor Pearls and Jadiz still add their material amounts to your bag.
- On disconnect, the mod attempts to drop undeposited items counted by piece. Resources carried as material amounts go into the game's mineral pouch.

## Installation

- **MintCat.** Download the ZIP from [GitHub Releases](https://github.com/LostPatrol/HeavyLootAutoPickup/releases/latest). Add it as a local mod and apply it.
- **mod.io.** Subscribe and enable the mod in the in-game mod menu.

When switching to a build named `HeavyLootAutoPickup`, disable earlier `LargeLootPickup`, `LargeLootPickupBeta`, or `LargeLootPickupProbe` installs first. To keep the original carry behavior for Aquarqs, add `-HLAPNoAquarq` to your Steam launch options. The `-LLPNoAquarq` option also works and is the one to use with earlier builds.

## Build

With Unreal Engine 4.27.2 and the Windows C++ build tools installed, run `pwsh -File scripts/Build-Beta.ps1 -Release` to build the release ZIP.

## Copyright and license

Copyright © 2026 LostPatrol. The mod's original source code is available under the [MIT License](LICENSE).

The cover uses a Deep Rock Galactic gameplay screenshot and HUD assets. These assets belong to their respective rights holders. [Deep Rock Galactic on Steam](https://store.steampowered.com/app/548430/Deep_Rock_Galactic/)
