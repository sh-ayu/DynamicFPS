# DynamicFPS for LeviLamina

[日本語版 README はこちら (README.ja.md)](README.ja.md)

A native C++20 client mod for **Minecraft: Bedrock Edition** (**LeviLamina Client 26.60.x**) that automatically reduces frame rate and game volume when the Minecraft window is unfocused, minimized, or idle—cutting background GPU/CPU load and power draw without affecting active gameplay.

Behaviour is inspired by Java Edition's [**Dynamic FPS**](https://github.com/juliand665/Dynamic-FPS) by juliand665 & contributors (MIT).

---

## Compatibility

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64)
- **LeviLamina Client**: `26.60.x` (built against LeviLamina `26.60.8` client SDK, verified on `26.60.9`)
- **ModMenuBE**: Supported via bundled `modmenu.json` (English & Japanese UI labels, live apply without restart)
- **Multiplayer**: Fully client-side. Commands (`/dfps`, `/dynamicfps`, `.dfps`, `.dynamicfps`) are intercepted locally and never sent to remote servers.

---

## Measured Background Load Reduction

Measured on **Intel Core i5-12400F** (12 logical cores) + **AMD Radeon RX 7800 XT** on the Minecraft Bedrock `1.26.60.05` title screen (12-second average per state at 1 s sampling intervals, verified for repeatability):

| Window State | DynamicFPS | GPU 3D Usage | CPU Usage (1-core equiv.) | CPU Usage (total system) | Relative Volume |
| --- | --- | ---: | ---: | ---: | ---: |
| **Unfocused** | OFF (uncapped) | `63.2%` | `51.9%` | `4.33%` | `100%` |
| **Unfocused** | **ON (10 FPS)** | **`6.6%` (-89.5%)** | **`6.3%` (-87.9%)** | **`0.52%`** | `25%` |
| **Minimized** | OFF (uncapped) | `62.2%` | `50.3%` | `4.19%` | `100%` |
| **Minimized** | **ON (1 FPS)** | **`0.7%` (-98.9%)** | **`1.7%` (-96.7%)** | **`0.14%`** | `0%` |

> Vanilla Minecraft Bedrock keeps rendering at full speed even when minimized (~62% GPU 3D usage). DynamicFPS brings background GPU usage down below 1% when minimized.
> Note: DynamicFPS does **not** raise maximum FPS while actively playing (`focused.fpsLimit = 0` follows your in-game setting); it is a background power- and resource-saving mod.

---

## Default Profiles

| State | Max FPS | Game Volume | Description |
| --- | ---: | ---: | --- |
| **Focused** | `0` (game setting) | `100%` | Window is active and in use |
| **Hovered** | `60` | `100%` | Window is unfocused, but the mouse cursor is over it |
| **Unfocused** | `10` | `25%` | Window is visible in the background |
| **Minimized** | `1` | `0%` | Window is minimized or hidden |
| **Idle** *(disabled by default)* | `10` | `100%` | Focused with no keyboard/mouse input for `300s` |

### Key Details
- **Relative Windows Volume Scaling**: Volume percentages scale your existing Minecraft volume in the Windows Volume Mixer (e.g., if your mixer is at `10%`, `25%` scales it to `2.5%`). Manual changes you make in the mixer are respected, and the original volume is automatically restored when focusing, disabling, or exiting the game.
- **Full Speed While Loading**: Enabled by default (`fullSpeedWhileLoading: true`) so world loads and dimension changes are never slowed down.
- **Live Config Reload**: Changes saved to `mods/DynamicFPS/config/config.json` (via ModMenuBE or a text editor) take effect automatically within ~500 ms.
- **Frame Loop Note**: Frame pacing is applied to the client update loop (`MinecraftGame::$update`), so very low FPS caps also throttle client-side input/UI updates while in that background state.

---

## Installation

### Via Lip (LeviMC)
```bash
lip install github.com/sh-ayu/DynamicFPS
```

### Manual Installation
1. Install **LeviLamina Client** (`26.60.x`) for Minecraft Bedrock `1.26.60.5` (e.g., via LeviLauncher).
2. Download `DynamicFPS-client-windows-x64.zip` from the GitHub Releases page.
3. Extract the `DynamicFPS` folder into your instance's `mods/` directory:
   ```text
   <Instance>/mods/DynamicFPS/
     ├── DynamicFPS.dll
     ├── manifest.json
     ├── modmenu.json
     └── LICENSE
   ```
4. Launch Minecraft. On first startup, `mods/DynamicFPS/config/config.json` is generated automatically.

---

## Usage

### Client Commands
Both `/` and `.` prefixes are supported (`/dfps`, `/dynamicfps`, `.dfps`, `.dynamicfps`). All commands are handled locally on the client.

| Command | Action |
| --- | --- |
| `/dfps` or `/dfps status` | Show current power state, FPS cap, and volume percentage |
| `/dfps on` / `/dfps off` | Temporarily enable or disable DynamicFPS for this session |
| `/dfps toggle` | Toggle DynamicFPS on/off for this session |
| `/dfps reload` | Reload `config.json` from disk and clear any session override |
| `/dfps help` | Show command summary in local chat |

### Hotkey
Set `toggleKey` in `config.json` or ModMenuBE to bind a quick toggle key (active while the game window is focused). Examples: `"F12"`, `"Ctrl+Shift+D"`, `"Alt+F8"`, or `"none"` (default, unbound).

### Configuration (`mods/DynamicFPS/config/config.json`)
```json
{
    "version": 1,
    "enabled": true,
    "toggleKey": "none",
    "fullSpeedWhileLoading": true,
    "showToggleMessages": true,
    "focused":   { "fpsLimit": 0,  "volumePercent": 100 },
    "hovered":   { "fpsLimit": 60, "volumePercent": 100 },
    "unfocused": { "fpsLimit": 10, "volumePercent": 25 },
    "minimized": { "fpsLimit": 1,  "volumePercent": 0 },
    "idle": {
        "enabled": false,
        "timeoutSeconds": 300,
        "profile": { "fpsLimit": 10, "volumePercent": 100 }
    }
}
```
- `fpsLimit`: `0` = uncapped (follows game settings); otherwise clamped to `1`–`1000`.
- `volumePercent`: `0`–`100` (percentage of the player's normal Minecraft mixer volume).
- `idle.timeoutSeconds`: clamped to `10`–`86400` seconds.

---

## Building from Source

### Prerequisites
- Windows x64, [xmake](https://xmake.io/) 3.0+, LLVM `clang-cl`, Visual Studio Build Tools (MSVC)

### Build & Run Core Unit Tests
```powershell
xmake f -m release -y
xmake build DynamicFPS
xmake build dynamicfps_tests
xmake run dynamicfps_tests
```
The packaged mod output is generated in `bin/DynamicFPS/`.

To build and run only the standalone unit tests without LeviLamina:
```powershell
xmake f -m release --with_mod=n -y
xmake build dynamicfps_tests
xmake run dynamicfps_tests
```

---

## Credits & License

- **Inspiration & Icon**: [juliand665/Dynamic-FPS](https://github.com/juliand665/Dynamic-FPS) by **Julian Dunskus (juliand665) & Contributors** (MIT License). The mod icon (`assets/icon.png`) is reused from the upstream project under the MIT License.
- **License**: Released under the **MIT License**. See [LICENSE](LICENSE) for details.
