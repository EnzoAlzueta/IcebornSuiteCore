# Iceborn Suite Core

[![Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/imkyril)

Shared DX11/DX12 runtime for the Iceborn Suite HUDs. Tracker downloads already include Core. The standalone package updates installed trackers.

![Shared settings menu showing the Monster health page in English. HUD preview with sample data.](assets/readme/hud-detail.png)

**0.1.0-dev.24 — DX11/DX12 release candidate.** This repository contains the source for the shared runtime included with Monster Info, Buff Tracker, Crown Tracker and Clock. Use the standalone Core ZIP to update an existing installation. Dev.24 loads the newest installed version of each module, so module updates no longer need a Core update. Dev.23 added the [Clock](https://github.com/EnzoAlzueta/IcebornClock) module and its Settings tab, and made the adapter start the newest installed Core runtime. Dev.21 added click-to-cycle layouts and crown notification size. Earlier builds added game-language detection and localized names to the HUD. See [language support and text sources](LOCALIZATION.md).

**0.1.0-dev.22 adds DirectX 12 support.** The HUD panels now draw in DX12 through D3D11On12 on the game's own command queue. The player confirmed DX12 and DX11 in the real game.

[Install](#install) · [Controls](#default-controls) · [Language](#language) · [Validation](#validation) · [Build](#build-and-contribute)

## Features

- Load Monster Info, Buff Tracker, Crown Tracker and Clock independently.
- Start the newest installed Core runtime automatically when several versions are present.
- Move and resize supported panels without leaving the game.
- Reuse the last rendered HUD while the displayed values are unchanged.

## Install

Close the game. From Steam, choose **Manage → Browse local files**. Open the standard ZIP and copy the files for your setup into the folder containing `MonsterHunterWorld.exe`.

| Your setup | What to copy from the ZIP |
|---|---|
| Clean game folder with no root loader | Copy `nativePC` and `xinput9_1_0.dll`. |
| Stracker already loads plugins, the suite bootstrap works, or you are adding another tracker | Copy only `nativePC` and merge the folders. Keep your existing root loader. |

Keep any existing root loader, settings and hunt files. The standalone Damage Meter bootstrap loads only the meter. Running both mods requires a loader that also loads the suite adapter from `nativePC/plugins`. Keep newer shared files when adding an older package.

## Default controls

Open Settings (F6 by default) and select an installed tracker. Click a layout choice or press Enter to cycle it. Drag numeric settings to preview changes. Use Move HUD (M) to reposition the selected tracker.


## Using Core with Damage Meter

The suite-development meter can share the settings menu. The public standalone meter keeps its own controls. Use F10 for Core when it detects a legacy meter. A working plugin loader is required to load both DLLs together.

## Language

The HUD follows the game language selected in Steam. Supported languages are English, Spanish, Portuguese, French, German, Italian, Japanese, Korean, Simplified Chinese, Traditional Chinese, Russian, Polish and Arabic. Latin American Spanish uses Spanish menus and its own game text. The menu, monster names and supported timer labels follow this setting. To override detection, set Language under `[ui]` in `nativePC/IcebornSuite/user/core.ini` (for example, `Language=es-419`). Restart after editing the file.

## Requirements and limits

Monster Hunter: World / Iceborne on Windows x64, supported Steam executable build 421810, DirectX 11 or DirectX 12 (DX12 from dev.22).

Core alone has no gameplay panel. The menu shown in the images has Monster Info installed.

## Validation

Core dev.18 ran alongside Damage Meter and all three trackers during a solo DX11 hunt. The earlier dev.17/dev.18 performance comparison used one 60-second in-game run per version.

In a solo DX11 hunt on Steam build 421810 (quest 67106), the player confirmed the Spanish settings menu and the name Gran Jagras on the health bar. Both load orders with the suite-development Damage Meter also passed isolated tests in Spanish.

Isolated DX11 rendering tests covered all 13 interface languages and the Latin American Spanish variant.

Core dev.23 passed isolated DX11 and DX12 rendering tests (both attachment orders), including the Clock tab, the 12/24-hour and side-bar switches and one redraw per displayed time change, plus loader tests for runtime selection. The player confirmed the clock and its settings in the real game.

Core dev.24 passed module discovery tests (version order, broken and incompatible newer folders, extra panel folders, a real Clock module) and the DX11/DX12 suites. The player confirmed the HUD in DX11 and DX12 in the real game.

## Troubleshooting and removal

Check `nativePC/IcebornSuite/user/core-dev5.log` for the supported build and loaded modules. Preserve `core.ini` and the Damage Meter settings, history and hunt archive.

To remove Core, first remove or disable the trackers that use it. Close the game and remove `nativePC/plugins/iceborn_suite_adapter.dll` and `nativePC/IcebornSuite/runtime/0.1.0-dev.24/iceborn_suite_core.dll` (and any older runtime folders). Remove the root bootstrap only if you copied it from the suite ZIP and it still belongs to this suite.

## Build and contribute

Run `build-core.cmd` with the Visual Studio C++ x64 build tools installed. The build runs `module_scan.exe` and `render_dx12.exe early` and `late` on WARP. Run `build\render_dx11.exe --locales` to check language selection and localized labels. The optional graphics fixture accepts a built Monster Info module.

Core dev.24 loads the newest `modules/<id>/<version>/module.dll` of each module and tries unknown folders as panel modules. New timer, crown or clock modules and new settings tabs still require a change to Core. The [SDK headers](sdk) and [contract notes](CONTRACT-STATUS.md) describe the interfaces used by the existing modules.

Include your Core and module versions, loader, game language and reproduction steps in [bug reports](https://github.com/EnzoAlzueta/IcebornSuiteCore/issues).

## License and notices

Iceborn Suite by Enzo. The shared runtime includes code from Iceborn Damage Meter (MIT) and MinHook (BSD 2-Clause). The package includes the third-party notices. CAPCOM owns the localized game text and the arena artwork in the gallery.

## AI disclosure

OpenAI Codex helped prepare the documentation and mod-page text. The preview uses the suite’s HUD renderer and sample data.

## Iceborn Suite projects

- [IcebornDamageMeter](https://github.com/EnzoAlzueta/IcebornDamageMeter)
- [IcebornMonsterInfo](https://github.com/EnzoAlzueta/IcebornMonsterInfo)
- [IcebornBuffTracker](https://github.com/EnzoAlzueta/IcebornBuffTracker)
- [IcebornCrownTracker](https://github.com/EnzoAlzueta/IcebornCrownTracker)
- [IcebornClock](https://github.com/EnzoAlzueta/IcebornClock)
- [IcebornHuntAnalyzer](https://github.com/EnzoAlzueta/IcebornHuntAnalyzer) (planning)
- [IcebornToolTracker](https://github.com/EnzoAlzueta/IcebornToolTracker) (planning)

### Experimental SDK

Developer preview. The source includes experimental headers for panel rows, timers, crown notices, the clock and settings. A new panel module can ship in its own `modules/<id>/<version>` folder without rebuilding Core. See [the SDK contract](CONTRACT-STATUS.md).
