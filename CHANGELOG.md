# Changelog

All notable changes to **DynamicFPS for LeviLamina** are documented in this file.

## [1.0.3] - 2026-12-14

### Fixed

- Fix `lip install`: depend on `github.com/LiteLDev/LeviLamina` with a version range instead of the removed `#client` variant / an exact version. No code changes; the DLL is the same as in v1.0.2.

## [1.0.2] - 2026-11-29

### Fixed
- The first `config.json` is written to a temporary file and then renamed, so an interrupted first launch no longer leaves a broken or empty config.
- Audio sessions whose volume cannot be read or restored (for example, sessions that have ended) are dropped after three failed attempts instead of being retried forever.

## [1.0.1] - 2026-11-27

### Added
- Added the Dynamic FPS mod icon (`assets/icon.png`, MIT License from upstream [juliand665/Dynamic-FPS](https://github.com/juliand665/Dynamic-FPS)) for LeviMC Mods listing (`lip.toml`) and ModMenuBE (`modmenu.json` + bundled `icon.png`).
- Added ModMenuBE metadata fields (`authors`, `license`, `icon`, `badges`, `lip`, `links`) to `modmenu.json`.

## [1.0.0] - 2026-11-27

Initial public release for **Minecraft: Bedrock Edition 1.26.60.5 / LeviLamina Client 26.60.x**.

### Added
- **Window-State Power Profiles (`src/core/`, `src/mod/`)**:
  - Automatic frame rate pacing (`MinecraftGame::$update`) and relative Windows audio session volume scaling (`ISimpleAudioVolume`) for `focused`, `hovered`, `unfocused`, `minimized`, and optional `idle` states.
  - Automatic pause of frame limiting during loading screens (`fullSpeedWhileLoading`, enabled by default).
  - Automatic restoration of the original Windows mixer volume on focus gain, disable, or clean game exit, while preserving manual mixer adjustments.
- **Configuration & ModMenuBE Integration**:
  - Auto-generated JSON config at `mods/DynamicFPS/config/config.json` with validation, value clamping, and ~500 ms live hot-reload (no restart required).
  - Bundled `modmenu.json` with English and Japanese labels for live editing in ModMenuBE.
- **Client-Side Commands & Optional Hotkey**:
  - Local-only chat command interception (`/dfps`, `/dynamicfps`, `.dfps`, `.dynamicfps`) supporting `status`, `on`, `off`, `toggle`, `reload`, and `help` without transmitting to remote servers.
  - Optional modifier-aware toggle hotkey (`toggleKey`, default `"none"`).
- **Testing & Documentation**:
  - Standalone `dynamicfps_tests` core unit test suite (state precedence, config sanitization, frame pacer deadlines, command and hotkey parsing).
  - Bilingual documentation (`README.md`, `README.ja.md`, `CHANGELOG.md`), MIT `LICENSE`, and `lip.toml` / `tooth.json` package manifests.
