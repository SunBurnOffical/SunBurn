# Contributing

Thanks for considering a contribution to SunBurn. It's a fork of
[Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit, extended with features adapted from
[Menyoo](https://github.com/joeplenty/menyoo-dx12), built on the **ViceHook** SDK. All of those are MIT-licensed, and
SunBurn stays MIT: fork it, change it, send it back.

## Golden rule

SunBurn ships **no game files**. Everything in `data/` and `research/` is either original work or text (name lists,
notes), and the `tools/` scripts read your own installed copy of the game. Keep it that way: don't commit anything
extracted from the game's archives (`.rpf`, `.xvd`, `.zmt`, `.ymt`, `.awc`, model/sound/texture dumps). Reviewers will
reject PRs that leak game assets, and it keeps the repo out of takedown territory.

## What you can help with

- **Bugs** — see [Reporting bugs](README.md#reporting-bugs) in the README for what to include.
- **Native research** — features are labelled by how confirmed they are (see the README's Badges). If you can verify an
  unconfirmed native in game (1.0.2.1), add your findings to the matching `research/<topic>/NOTES.md`.
- **Features and fixes** — small, focused PRs are easiest to review.

## Building

1. Install [Visual Studio](https://visualstudio.microsoft.com) 2022 or newer (Community is free) or the Build Tools,
   with the **Desktop development with C++** workload.
2. `build.bat` compiles against the ViceHook SDK in `sdk\vicehook` and writes `build\SunBurn.asi`.
3. `release.bat` also produces the two install zips in `dist\` (victory- and larp-layout) and prints their SHA-256.

Full details on how the code is organised and how the data pipeline works: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Testing

Test on a **1.0.2.1** game copy under at least one launcher (VIctory / foxhound / darner / Ocean Drive / larp). State
which launcher(s) and zip layout you verified. In-game, use **Menu Settings > Diagnostics** to confirm the natives for
any feature you touch are live.

## Submitting a change

- Keep PRs small and single-purpose; describe the repro for bugs.
- Match the existing style (see `docs/DEVELOPING.md` for conventions).
- If you add or change a feature's status, update `README.md`'s Features and `docs/FEATURES.md` / `docs/KNOWN-LIMITS.md`
  as needed, and note it in `CHANGELOG.md`.
- Keep the credits and licence intact. Third-party code keeps its own licence (see `release/THIRD-PARTY.txt`).

## Licence

SunBurn is MIT-licensed. See [LICENSE](LICENSE). By contributing you agree your work is released under those terms.
The copyright notice covers ACDevkit, the Kerosene contributors, `bandithell0`, and the SunBurn contributors.
