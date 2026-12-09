# SunBurn features

Status of every requested feature. Badges: no badge = checked in game, **EXP** = native exists but arguments unconfirmed, **N/A** = no native in 1.0.2.1. See the [README](../README.md) for install and controls.

| # | Feature | Status |
|---|---|---|
| 1 | Vehicle model names from .rpf | Done. 327 names ship in `vehicles.txt`; all 327 hash to the 64-bit keys of the game's vehicle model table. `tools\extract_models.py` rebuilds the list, with exact archive categories, from **your** files |
| 2 | Ped / character model names from .rpf | Done. 2,319 ped names in `peds.txt`; each is checked in game and the ones the game rejects are hidden. Same tool rebuilds it |
| 3 | Multi-page menu, submenus, back | Done |
| 4 | Categorized spawner (Super, Sports, Muscle, Emergency, Helicopters, Planes, Boats, Unreleased...) | **Works in game** (own creation path through the game's TLS slot; see CHANGELOG 0.3.0). Default categories are a best guess from names; run the tool for exact ones |
| 5 | Spawn inside toggle | Done |
| 6 | Despawn previous toggle | **Works in game**; a hard limit since 0.9.1 (one spawned vehicle at a time; the one you sit in is held still, the new one appears clear of it, you're moved in, then the old one goes) |
| 6a | Placement (Beside You / On the Road) and Spawn Limit | 0.9.1: every spot checked against the vehicles around it; On the Road is EXP (the game's road nodes, not yet checked in game: lab `vplace`) |
| 7 | Custom RGB primary / secondary paint | **N/A**: no GTA V-style colour setter exists in 1.0.2.1; paint is an item the mod shop's own script fits, and calls from a plugin outside the shop do nothing (traced and tested 0.8.0) |
| 8 | Performance upgrades, instant repair | Repair, auto repair, indestructible, engine power x1-x50, top speed boost, max performance: **work in game** (0.8.0, top speed checked with the speedometer). Part upgrades: **N/A** (only the mod shop's own script can fit them) |
| 9 | Player model changer (story, police, gangs, animals) | **Works in game, checked on screen** (0.3.1): you become the ped with control and camera, it is visible, you keep your seat in a vehicle; your story character is kept hidden and restorable, and comes back by itself if the borrowed ped dies |
| 10 | Player clothing & hair components | **Wardrobe (0.4.0, EXP)** for Jason and Lucia through the game's own wardrobe items. It shows what they are wearing by name, switches between every owned clothing, hair and cosmetic item in 43 categories, lets you take items off, and saves outfits. You can browse the full 6,311-item catalog, but items the character doesn't own yet can't be added. Changes are saved in the game's wardrobe; the on-screen look didn't update in the first test. Other peds: NPC Inspector > Next / Previous Outfit. |
| 11 | Nearby NPC scanner | **Works in game** (reads the game's own array) |
| 12 | 3D marker above the selected NPC | Done on ViceHook's overlay (GTA VI has no 3D draw natives) |
| 13 | NPC clothing & appearance | Outfit swap **works in game**; component editing **N/A** |
| 14 | Give weapons to NPC | Weapon sets: done (the game's cheat loadouts). For you: **Weapons menu (0.4.0)**: every weapon by name and category, **Loadouts** (0.9.0: presets, your own and a builder for the 2 long guns, 2 handguns, melee and throwable you carry, swapped without drops), ammo, infinite ammo, no reload, explosive / incendiary rounds, teleport, delete and force guns, one-hit kills |
| 15 | Freeze, unfreeze, clone, delete NPC | **All work in game** |
| 16 | NPC flee, attack, animations, scenarios | Flee / attack / hands up: **work in game**. **Animations menu (0.4.0)**: 1,424 scenario animations, named and grouped, on you, the nearest ped or everyone nearby. Playing a single clip on its own: **N/A** |
| 17 | Mass world: freeze traffic/peds, riot, clear area | Freeze and riot: **work in game** (built on the confirmed scan, freeze and combat). Clear Area (0.9.0): clears peds and vehicles itself with the tested deletion (also what you spawned), spares story-mission characters (EXP, by population type), optional Keep Area Clear; the game's own `CLEAR_AREA` (fires, debris) runs too with Experimental Options on. Densities, peds flee, no police and gravity: EXP (not checked in game yet) |
| 18 | One-click Ghost Observer | Done (F9, changeable): freeze + invisible + everyone & police ignore + freecam |
| 19 | Detached freecam, WASD + mouse | Script camera: EXP, checked in game and remembered. If none renders: no-clip fallback (tested natives) |
| 20 | Freecam speed & FOV | Done (FOV applies in script-camera mode) |
| 21 | Hide menu HUD for OBS | Done: Clean Recording Mode (F8, changeable) hides every SunBurn drawing and notification. The game's own HUD can't be hidden (no natives) |
| 22 | Coordinate bookmarks | Done: `bookmarks.txt`, name / rename / overwrite / delete, waypoint, coordinates |
| 23 | Game speed presets 0.1 / 0.25 / 0.5 / 1.0 | Done, plus a fine slider |
| 24 | Time-of-day scrubber, weather presets | Done (11 weathers tested in game by ViceMenu) |
| 25 | Abort mission / checkpoint fail-skip | Force Mission Fail (EXP): gets you wasted so the game's own fail screen runs. Direct abort / checkpoint skip: **N/A** |

Since then: **Bodyguards** (0.6.0, no longer flee from a fight as of 0.6.6, never turn on you as of 0.9.1: no police outfits), **Undo Last Teleport** (0.6.0),
**Ped Spawner** (0.6.2, on the Peds page: every ped in the list, spawned in front of you), the **Speedometer**
(0.8.0, Vehicle Options: speed on screen in mph, km/h or m/s, peak speed, and a check against how far you actually moved), **Noclip** (0.8.0, Player: fly through everything on foot or in a vehicle, see-through, F11), **First Person** (0.9.0, Player: the game's own built-in first-person view, F5, optional in vehicles), **Loadouts** (0.9.0, Weapons: presets, your own and a builder for what you carry, swapped without drops), **Locations** (0.8.0: teleport to 1,414 named places, with search, nearest, regions, categories and interiors), **Custom themes** (0.8.0: a `.ini` file in `themes\` themes the whole menu, colours, sizes, images, frame and effects; picked in Menu Settings > Accent Color), a **Cash** display (0.8.0, Player, EXP) and **Add Cash / Set Cash / Add BuckMe / Set BuckMe** (0.9.0, Player, EXP: cash up to the game's $20,000 pocket-cash limit, BuckMe up to $999,999,999, needs at least $1 in the wallet, the game's own display catches up after your next purchase), **Visuals** (0.8.0: ped and vehicle ESP filtered by type, distance and count, waypoint marker, crosshair, radar, info panel, colours by type, 0.9.0: **Game Minimap Blips** (EXP), the peds and vehicles around you as the game's own blips on its minimap, and Hide From Capture to keep it all off recordings), **larp (CNF) support** (0.8.1: a loader for larp's `bin` folder, larp's hotkeys, and PlayStation pads through larp's SDL), **larp-amd and Ocean Drive** (0.9.0, verified with the existing downloads), and a working **Clear Area** (0.9.0, World: with Clear What and Keep Area Clear). The old Ped & Clothing page is now **Peds**.

**Since 1.0.0** — the 1.x line in brief. Vehicle and ped spawning, model changer and the menus above stayed through every version; these came on top:
- **Criminal Profile** (Player, 1.4.x): a temperament tier, Psycho → Ruthless → Violent → Hardened → Neutral, set by scrolling and pressing Select. **Irredeemable** (1.4.2) is its own deeper tier: the score clamps at the same floor as Psycho, so it reproduces the game's separate temperament state (state field 8, held lock 3) instead of pushing the score lower, which only relanded as Psycho.
- **Relationship** (Player, 1.3.x): a relationship tier slider, same set-on-Select behaviour.
- **Infinite Focus / Eagle Eye** (Player, 1.3.0): keeps the special-ability bar full.
- **Held 6th wanted star** (1.3.0): raises the wanted score into the 6-star band so the level holds at 6 instead of clamping back to 5.
- **Drop Items** (World / Player, 1.3.1): toss money or stashable drugs (pills / ecstasy / marked money) onto the ground next to you to collect into a stash bag; **Clear Area > Items** clears them.
- **Gooner Dances** (Animations, 1.4.0): the community dance / emote collection, on you, the nearest ped or everyone nearby.
- **Cash & Bank** (Player / Money, 1.4.0): read and move the pocket cash, checking / wallet, safe and stash-bag balances.
- **No Recoil & Perfect Accuracy** (Weapons, 1.4.0): a persisted toggle wired to the inaccuracy modifier and spread control, reversible.
- **Vehicle Freeze / Lock doors** (Vehicles, 1.4.0): pin a vehicle in place and lock its doors.
- **Tracker & heat tools** (Player / Law): jam or remove the vehicle trackers, and clear your wanted heat / bounty.
- **1.4.1 → 1.4.3** (World): the 1.4.1 'Clear Fog of War' and the older disabled 'Reveal Map' row are gone — no native exposes the pause-map fog, so the map-fog rows were removed rather than left dead (see CHANGELOG).
