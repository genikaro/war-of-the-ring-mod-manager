# CLAUDE.md

War of the Ring Mod Manager: `ModManager.exe` (`launcher/`), `loader.exe` (`loader/`) and the
mods (`mods/`). README.md describes the layout; `./build.ps1` builds everything into `build/`.

## Documentation rules

Follow these on every change.

1. **Plan in `docs/FEATURES.md` before implementing.** Before writing code for a feature or a
   larger change, add its plan to `docs/FEATURES.md`: the goal, the design, the files it touches
   and how it will be checked. Its status goes from **Planned** to **In progress** to **Done**
   (with the version it shipped in). When the work goes another way than planned, correct the
   plan. A large design may live in its own file, linked from there (like The One Patch's
   `HOTKEYS.md`).
2. **Keep `docs/` up to date.** `docs/` holds the project's documentation. When a change makes
   something in it, or in a README, wrong or incomplete, fix it in the same commit. New
   documentation about the mod manager goes in `docs/`; a mod's own documentation stays in its
   folder.
3. **The mod manager's versions in `docs/CHANGELOG.md`.** Every change to `ModManager.exe` or
   `loader.exe` gets a line under `## [Unreleased]`. A release moves those lines under
   `## [x.y.z] - YYYY-MM-DD` and sets the same version in `launcher/version.h` (both defines;
   `launcher.rc` and `loader/loader.rc` take it from there) and in `launcher/launcher.manifest`
   (`assemblyIdentity`, as `x.y.z.0`).
4. **The One Patch's changes in `mods/the-one-patch/CHANGELOG.md`.** Every change to the mod
   (its code, `mod.json`, `hotkeys.json`, `TheOnePatch.ini`) gets a line under
   `## [Unreleased]`. A release moves those lines under `## [x.y.z] - YYYY-MM-DD`, the same
   version as `version` in its `mod.json` and in the first line of its log (`op_log` in
   `src/main.c`).

Changelog lines say what changed for the player, grouped under **Added**, **Changed** and
**Fixed**; the technical detail belongs in the commit message.
