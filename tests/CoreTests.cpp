#include "core/Commands.hpp"
#include "core/PowerState.hpp"

#include <cstdlib>
#include <iostream>

using namespace dfps;
using namespace std::chrono_literals;

void check(bool condition, char const* description) {
    if (!condition) {
        std::cerr << description << '\n';
        std::exit(1);
    }
}

int main() {
    ConfigData config;
    WindowObservation obs;
    check(resolveState(config, std::nullopt, obs) == PowerState::Disabled, "No game window");
    obs.hasWindow = true;
    check(resolveState(config, std::nullopt, obs) == PowerState::Unfocused, "Background profile");
    obs.hovered = true;
    check(resolveState(config, std::nullopt, obs) == PowerState::Hovered, "Hover profile");
    obs.minimized = true;
    check(resolveState(config, std::nullopt, obs) == PowerState::Minimized, "Minimization takes precedence");
    obs.minimized = false;
    obs.foreground = true;
    obs.idleSeconds = config.idle.timeoutSeconds;
    check(resolveState(config, std::nullopt, obs) == PowerState::Focused, "Idle defaults to off");
    config.idle.enabled = true;
    check(resolveState(config, std::nullopt, obs) == PowerState::Idle, "Idle starts at the configured threshold");
    check(resolveState(config, false, obs) == PowerState::Disabled, "Runtime override disables profiles");
    config.enabled = false;
    check(resolveState(config, true, obs) == PowerState::Idle, "Runtime override enables profiles");
    check(profileFor(config, PowerState::Disabled).volumePercent == 100, "Disabling restores game volume");

    config.unfocused = {2000, -10};
    check(sanitize(config) && config.unfocused.fpsLimit == 1000 && config.unfocused.volumePercent == 0,
          "Out-of-range profile values are clamped");
    check(!sanitize(config), "Sanitizing already valid settings preserves them");

    FramePacer pacer;
    auto time = FramePacer::clock::time_point{};
    check(pacer.markFrame(10, time) == 0ms, "First frame does not wait");
    check(pacer.markFrame(10, time + 20ms) == 80ms, "10 FPS paces to a 100 ms interval");
    pacer.commit(time + 100ms);
    check(pacer.markFrame(10, time + 250ms) == 0ms, "Slow frames do not wait");
    check(pacer.markFrame(0, time + 251ms) == 0ms, "Uncapped frames never wait");
    check(pacer.markFrame(10, time + 252ms) == 0ms, "Changing to a cap starts a new cycle");

    check(parseCommand(".DYNAMICFPS toggle ").kind == CommandKind::Toggle, "Command alias and case");
    check(parseCommand("/dfps reload extra").kind == CommandKind::Invalid, "Extra arguments are rejected");
    check(parseCommand("/say dfps").kind == CommandKind::NotOurs, "Other commands are untouched");
    auto hotkey = parseHotkey("Ctrl+Shift+F12");
    check(hotkey.valid && hotkey.ctrl && hotkey.shift && !hotkey.alt && hotkey.vk == 0x7B, "Modifier hotkey");
    check(!parseHotkey("F99999999999999999999").valid, "Oversized function key is rejected");
    check(parseHotkey("none").valid && parseHotkey("none").vk == 0, "Unbound hotkey");
}
