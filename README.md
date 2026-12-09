# SunBurn v1.4.3

<img width="49%" alt="SunBurn main menu" src="art/sunburn-main.png" /> <img width="49%" alt="SunBurn model changer" src="art/sunburn-animals.png" />

SunBurn is an offline, story-mode mod menu for GTA VI (Xbox Series build **1.0.2.1**): vehicle and ped spawning,
player and weapon options, bodyguards, freecam and recording tools.

Works with VIctory, foxhound, darner, Ocean Drive, and larp (including GIMZZY's build and larp-amd). Built on ViceHook.

**[Download the latest release](https://github.com/SunBurnOffical/SunBurn/releases/latest)**

## Features

- **Spawning:** 300+ vehicles by category and 2,319 peds, plus a player model changer (become any ped and keep control).
  Every vehicle goes to a clear spot (never into another car), one at a time with Despawn Previous, or parked side by
  side up to a limit without it
- **Player and weapons:** god mode, invisibility, wanted level (with a held **6th star**), Noclip, First Person (even in vehicles), cash, every weapon by name, infinite ammo, no reload, explosive / incendiary rounds, one-hit kills, **No Recoil & Perfect Accuracy**, **Loadouts**, and Infinite Focus / Eagle Eye
- **Criminal Profile & Relationship:** a temperament tier (Psycho → Ruthless → Violent → Hardened → Neutral) with **Irredeemable** as its own deeper tier, and a separate relationship tier — both set by scrolling and pressing Select; plus law tools to clear your wanted **heat / bounty** and to **jam or remove** vehicle trackers
- **Money & stashes:** **Cash & Bank** (pocket cash, checking / wallet, safe / stash bag) and **Drop Items** — toss money or stashable drugs onto the ground next to you to stash in a bag
- **Bodyguards:** armed guards that follow you, ride with you and stay and fight, and never turn on you (police outfits can't be guards in this game)
- **NPC Inspector:** scan nearby peds, then freeze, clone, arm, swap outfits, or make them flee / attack
- **Director tools:** freecam, Ghost Observer, Clean Recording Mode for OBS, slow-mo, time of day, weather, Speedometer, Visuals and Game Minimap Blips
- **World:** Clear Area (with Clear What + Keep Area Clear), freeze traffic, riots, teleport bookmarks, 1,414 named Locations, the 1,424 scenario animations plus the **Gooner Dances** collection
- **Vehicles:** spawn by category, despawn, freeze / lock the doors, indestructible, engine power & top speed, and a Vehicle Inspector
- Custom themes (`themes\*.ini`), keyboard and Xbox / PlayStation pads

Every feature, with its status, is in [docs/FEATURES.md](docs/FEATURES.md).

## Requirements

- **Windows 10/11 64-bit** (the emulators below are Windows-only).
- **GTA VI Xbox Series build 1.0.2.1** (the `game_scarlett_master.exe` 1.0.2.1 PE) — SunBurn targets this build exactly and uses its native set.
- **One supported launcher**: VIctory, foxhound, darner, Ocean Drive, or larp (including GIMZZY's build and larp-amd).
- A copy of the game files (SunBurn ships none). Story mode only — never touches online play.

If you're not on 1.0.2.1, most features will be missing (the menu lists them **N/A**); make sure to install on a 1.0.2.1 copy.

## Install

1. Download `SunBurn-<version>-victory.zip` from [Releases](https://github.com/SunBurnOffical/SunBurn/releases/latest)
   (for larp / CNF, GIMZZY's build or larp-amd, use `SunBurn-<version>-larp.zip`).
2. Copy the zip's `mods` folder into your emulator's mods folder, replacing files:
   - VIctory, foxhound, Ocean Drive: `%LOCALAPPDATA%\victory\mods`
   - darner: `%LOCALAPPDATA%\darner\mods`
3. Start the game. A notification names the menu key: **F7** (VIctory), **F6** (darner), **F5** (larp and its forks).

**larp (CNF)** has no mods folder of its own, so use `SunBurn-<version>-larp.zip`: copy its `bin` and `mods` folders
into larp's folder (the one with `series-x.cmd`, or `play.cmd` in GIMZZY's build), then start the game and press **F5**.

`INSTALL.txt` in each zip has the full steps, updating, uninstalling and what to check if the menu doesn't open.

## Troubleshooting

**Duplicate copies:** keep **one** copy of SunBurn in the mods folder.
- Two copies (an old `.asi`, a renamed/repackaged one, or ViceHook loaded twice) made every action happen twice before 0.9.1 (two cars per spawn, every message twice). From 0.9.1 only one runs; an old copy is stopped and a notification names its file, so you can delete it (*Menu Settings > Diagnostics > One Copy Check* shows the state).
- Copy only the zip's files: dropping another larp's `bin` over GIMZZY's build replaces its own `larp.exe` and scripts (its `play.cmd` then errors with "not an option: recording_threads").
- To remove SunBurn from larp, delete `bin\xinput1_4.dll` and the `mods` folder.

**Linux:** SunBurn is Windows-only, but a Linux user has run it on larp under Wine/Proton. larp's folder sits inside its Wine prefix, so install the larp zip there as usual:
`~/.local/share/larp/pfx/drive_c/users/steamuser/AppData/Local/larp`. The other launchers are untested on Linux; the same idea should apply, with their `mods` folder inside the launcher's Wine prefix (`%LOCALAPPDATA%\victory\mods` becomes `.../drive_c/users/steamuser/AppData/Local/victory/mods`), but nobody has confirmed it.

**Antivirus / SmartScreen false positives:** `.asi` files and the loader DLLs (`ViceHook.dll`, `xinput1_4.dll`) trip scanners constantly because they inject into a game process — that's expected, not a sign of a virus. To verify a zip is genuine, compare its SHA-256 against the one listed beside the release file (SunBurn publishes them; `release.bat` prints them too). Only download from this repository's Releases page.

## Controls

| | Keyboard | Pad (Xbox / PlayStation) |
|---|---|---|
| Open / close | F7 (F6 under darner, F5 under larp)* | RB + d-pad left (R1 + left) |
| Move | Up / Down (or Num 8 / 2) | d-pad |
| Change value / page long lists | Left / Right (Num 4 / 6) | d-pad left / right |
| Select | Enter (Num 5) | A (cross) |
| Back | Backspace (Num 0) | B (circle) |
| Ghost Observer on / off | F9 (F4 under larp and its forks)* | |
| Noclip on / off | F11* | |
| First Person on / off | F5 (F12 under larp, which has its own on F7)* | |
| Clean recording mode | F8 (F10 under darner)* | |
| Noclip | WASD (where the camera looks), Space/E up, Ctrl/Q down, Shift fast, Alt slow | left stick, triggers |
| Freecam | WASD, Space/E up, Ctrl/Q down, Shift fast, Alt slow, mouse or arrows look, Z/X zoom | left stick, triggers, right stick look |

\* **Changing hotkeys:** Menu Settings > Hotkeys (press a row, then the new key), or edit `SunBurn\settings.ini`
(`menu_key`, `clean_key`, `ghost_key`, `noclip_key`, `first_person_key`: F1-F12, Home, End, Page Up, Page Down, Delete, Num * / - +, Scroll Lock, Pause, or `auto`).

\* **Key conflicts:** darner already uses F1-F3, F7 and F8; larp uses F6 (lets the mouse go), F7 (its first-person view), F9 and F10 (GIMZZY's build also F2). Those can't be SunBurn hotkeys; there ViceHook uses ` and Insert.

\* **Pads:** Xbox pads (and anything DS4Windows or Steam shows as one) work under every layer; under larp, larp-amd and GIMZZY's build also every pad larp reads itself, PlayStation pads included. **Ocean Drive** doesn't pick up a PlayStation pad by itself: start DS4Windows (or Steam Input) first, as under VIctory.

Text prompts (bookmark names, searches, coordinates): type, Enter saves, Esc cancels.

## Badges

- **(no badge)**: built on natives that were checked in the running game (by ViceMenu, ViceHook or ScriptHook VI).
- **EXP**: built on natives that exist in your build but whose GTA VI arguments haven't been confirmed in game.
  They're on by default; *Menu Settings > Experimental Options* locks them.
- **N/A**: no native for it exists in 1.0.2.1 yet. The row explains why and names the working alternative.

*Menu Settings > Diagnostics* checks every feature's natives live in your game.

## Known limits

These need a native function GTA VI 1.0.2.1 doesn't have, or one nobody has found yet. The rows are in the menu,
marked **N/A**, and say what to use instead. The full list, with the reasons, is in [docs/KNOWN-LIMITS.md](docs/KNOWN-LIMITS.md).

- Custom RGB vehicle paint, liveries and part upgrades (engine power and top speed work).
- Ped clothing components (outfit variants work for any ped), and playing a single animation clip.
- Aborting a mission or skipping a checkpoint directly, and hiding the game's own HUD.
- Clearing the **pause-map fog of war** — no native exposes it, so the old 'Reveal Map' row was removed rather than left dead (see CHANGELOG 1.4.2 / 1.4.3).
- Cash is EXP, for game build 1.0.2.1 only, wallet up to $20,000; Set BuckMe is greyed out. See [research/cash/NOTES.md](research/cash/NOTES.md).
- Vehicle Spawner > Placement > On the Road is EXP (the game's road nodes, not yet checked in game); Beside You is the default.
- World: Clear Area works; Spare Story Missions and the game's own `CLEAR_AREA` flags aren't confirmed in game, and densities, Peds Flee, No Random Police and Gravity are EXP.
- Bodyguards: police outfits can't be guards (the game turns them on you when you're wanted). See [research/bodyguards/NOTES.md](research/bodyguards/NOTES.md).
- larp only: larp can stop with "GPU device removed"; the fix is the NVIDIA driver setting 0x001abc0f. larp's own first person (F7) and SunBurn's First Person (F12 there) are two ways to one view: use one. See [research/larp/NOTES.md](research/larp/NOTES.md).

## Building from source

1. Install [Visual Studio](https://visualstudio.microsoft.com) 2022 or newer (Community is free) or the Build
   Tools, with the **Desktop development with C++** workload.
2. Double-click `build.bat`. It finds the compiler, builds against the ViceHook SDK in `sdk\vicehook`, and writes
   `build\SunBurn.asi`.

`release.bat` does the same, then makes the two install zips in `dist\` (`SunBurn-<version>-victory.zip`, and
`SunBurn-<version>-larp.zip` laid out for larp; it prints their SHA-256, which GitHub also lists beside each file) (it expects the `ViceHook.dll` to ship at
`build\ViceHook.dll`, or `VICEHOOK_DLL`, and ViceHook's larp loader at `build\xinput1_4.dll`, or `VICEHOOK_LOADER`). To build against another ViceHook SDK, set `VICEHOOK_SDK` to the folder
with `inc\natives.h`. The version lives in `src\version.h`: bump it and add a `CHANGELOG.md` entry for every build
you hand out.

How the code is organised, the data files and the research notes are in [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Credits

- [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit (MIT) — SunBurn is a fork of Kerosene and would not exist
  without it; the menu engine, features and game research are all built on Kerosene's code.
- [Menyoo](https://github.com/joeplenty/menyoo-dx12) by joeplenty (MIT), a DirectX 12 port of MAFINS' Menyoo — the
  vehicle tracker (jam / remove) and the heat / bounty clear methods are adapted from it.
- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script hook SunBurn runs on. Its SDK headers ship in
  `sdk\vicehook` (with its licence and notices). The zip's `ViceHook.dll` and larp loader are built from the
  `larp-support` branch: upstream 0.3.2 plus larp support and SDL 3 pads, offered upstream as a pull request.
- ScriptHook VI's GTA VI NativeDB (CC BY 4.0): native names and signatures, through ViceHook's `natives.h`.
- ViceViewerVI / OpenVI-CE public name list (MIT): model names.
- vicerpf: archive tool used by the data scripts in `tools/`.
- [GTA VI Landmarks Data](https://map.gtadb.org) (CC BY 4.0) by gtadb.org and contributors: the positions in
  `locations.txt`. Changes: reformatted for the release, regions and categories added, only places with a position kept.
- [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) and [letilav0/VISE](https://github.com/letilav0/VISE)
  (MIT): how to reach the wallet (Add / Set Cash, BuckMe); their cheat menu: the weapon carry limits behind Loadouts; VISE: the vehicle mod component probe.
- [ChuangHoward902/first-person-native](https://github.com/ChuangHoward902/first-person-native) (MIT): the camera fields
  and call behind First Person.
- [openrage](https://github.com/ragetools/openrage) (MIT): the blip natives and names behind Game Minimap Blips.
- [oakboat/gta6master](https://github.com/oakboat/gta6master) (MIT): the `CLEAR_AREA` flags and the ambient ped density
  native used by World.

Each finding was checked against the game exe, and SunBurn's code is its own; `release\THIRD-PARTY.txt` has the
full licence and attribution details.

Not affiliated with Rockstar Games or Take-Two. Story mode only; SunBurn never touches online play.

## Licence

SunBurn is a fork of [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit (MIT), rebranded and extended.
The menu engine and features are built on Kerosene's code (credit above). It is MIT-licensed (`LICENSE`),
copyright (c) 2026 ACDevkit and the Kerosene contributors, and (c) 2026 bandithell0 and the SunBurn contributors for
this fork's changes. The source lives at [github.com/SunBurnOffical/SunBurn](https://github.com/SunBurnOffical/SunBurn).

Forks and rebuilds are welcome under the MIT terms: keep the copyright and permission notice in `LICENSE`, and keep
the third-party credits above and in `release\THIRD-PARTY.txt`, which carry their own terms (the NativeDB and the
landmarks data need attribution under CC BY 4.0). Third-party parts keep their own licences. This repository contains
no game files; the scripts in `tools/` read your own copy.

## Reporting bugs

Open a bug report with as much of this as you have:

- **Launcher** and version (VIctory / foxhound / darner / Ocean Drive / larp / GIMZZY's build / larp-amd).
- **Game build** (should be 1.0.2.1) and which zip you installed (larp or victory).
- **SunBurn version** and where you got it (only this repository's Releases).
- **What you did, expected, and saw** — a short repro beats a wall of logs.
- On a crash: the event-viewer faulting module and the launcher's log (`...\logs\play.log` for larp and its forks; the equivalent for your launcher).
- **Menu Settings > Diagnostics** output for the affected feature (it lists which natives are live).

See [CONTRIBUTING.md](CONTRIBUTING.md) for how to build, test, and submit a fix or feature.

## Contributing

SunBurn welcomes forks, fixes, and pull requests under the MIT terms. For how to build, what to test, and how a
change gets in, see [CONTRIBUTING.md](CONTRIBUTING.md).
