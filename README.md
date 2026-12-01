<!-- Player guide for Large Loot Pickup. -->
# Large Loot Pickup

[简体中文](README.zh-CN.md)

![Large Loot Pickup cover showing large resources in the mineral inventory HUD](docs/images/modio-cover.png)

Automatically pick up large loot in Deep Rock Galactic by walking near it once it is unearthed or on the ground. Carry several items in your mineral bag and deposit them at the usual deposit points. The mod is designed for host-only installation and uses the game's existing HUD and controls.

- The default capacity is 40. Armor upgrades and the Deep Pockets perk still apply.
- Compressed Gold and Bittergems take one inventory unit each and deposit at the normal rate. Each piece credits its original value. Enor Pearls and Jadiz still add their material amounts to your bag.
- On disconnect, the mod attempts to drop undeposited items counted by piece. Resources carried as material amounts go into the game's mineral pouch.

## Installation

- **MintCat.** Download `LargeLootPickup-1.0.0.zip` from [GitHub Releases](https://github.com/LostPatrol/LargeLootPickup/releases/latest). Add the ZIP as a local mod and apply it.
- **mod.io.** Subscribe and enable the mod in the in-game mod menu.

Disable `LargeLootPickupBeta` or `LargeLootPickupProbe` if you previously installed either one. To keep the original carry behavior for Aquarqs, add `-LLPNoAquarq` to your Steam launch options.

## Build

With Unreal Engine 4.27.2 and the Windows C++ build tools installed, run `pwsh -File scripts/Build-Beta.ps1 -Release` to build the release ZIP.

## Copyright and license

Copyright © 2026 LostPatrol. The mod's original source code is available under the [MIT License](LICENSE).

The cover uses a Deep Rock Galactic gameplay screenshot and HUD assets. These assets belong to their respective rights holders. [Deep Rock Galactic on Steam](https://store.steampowered.com/app/548430/Deep_Rock_Galactic/)
