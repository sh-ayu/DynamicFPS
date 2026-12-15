#include "core/Commands.hpp"
#include "core/ConfigJson.hpp"
#include "core/PowerState.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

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

    // Config JSON parsing: float values written by settings editors (e.g. ModMenuBE sliders).
    {
        auto const parsed = parseConfigJson(R"({
            "version": 1.0,
            "enabled": true,
            "focused": { "fpsLimit": 0.0, "volumePercent": 100.0 },
            "hovered": { "fpsLimit": 60.0, "volumePercent": 50.0 },
            "unfocused": { "fpsLimit": 15.6, "volumePercent": 24.4 },
            "minimized": { "fpsLimit": -10.0, "volumePercent": -5.0 },
            "idle": {
                "enabled": true,
                "timeoutSeconds": 120.0,
                "profile": { "fpsLimit": 30.0, "volumePercent": 80.0 }
            }
        })");
        check(parsed.version == 1, "Float version is accepted and converted to int");
        check(parsed.focused.fpsLimit == 0 && parsed.focused.volumePercent == 100, "Float 0.0 and 100.0 accepted");
        check(parsed.hovered.fpsLimit == 60 && parsed.hovered.volumePercent == 50,
              "Float 60.0 and 50.0 accepted for hovered profile");
        check(parsed.unfocused.fpsLimit == 16 && parsed.unfocused.volumePercent == 24,
              "Fractional floats are rounded to nearest int");
        check(parsed.minimized.fpsLimit == 0 && parsed.minimized.volumePercent == 0,
              "Negative floats are rounded then sanitized");
        check(parsed.idle.enabled && parsed.idle.timeoutSeconds == 120 &&
              parsed.idle.profile.fpsLimit == 30 && parsed.idle.profile.volumePercent == 80,
              "Nested idle float fields are accepted");
    }

    // Backwards compatibility: partial integer config, unknown keys, and serialization round-trip.
    {
        auto const parsed = parseConfigJson(R"({
            "unfocused": { "fpsLimit": 12 },
            "futureExtraField": "ignored"
        })");
        check(parsed.unfocused.fpsLimit == 12 && parsed.unfocused.volumePercent == 25,
              "Partial integer config keeps defaults for unspecified fields");
        check(parsed.hovered.fpsLimit == 60 && parsed.enabled, "Unspecified sections retain defaults");

        auto const roundTrip = parseConfigJson(serializeConfigJson(parsed));
        check(roundTrip.unfocused.fpsLimit == 12 && roundTrip.hovered.fpsLimit == 60,
              "Serialized config round-trips cleanly");
    }

    // Rejection of out-of-range floats, out-of-range integers, and wrong types.
    auto expectReject = [](char const* json, char const* label) {
        bool threw = false;
        try {
            (void)parseConfigJson(json);
        } catch (std::exception const&) {
            threw = true;
        }
        check(threw, label);
    };
    expectReject(R"({"hovered": {"fpsLimit": 2147483648.0}})", "Float above INT_MAX is rejected");
    expectReject(R"({"hovered": {"fpsLimit": -2147483649.0}})", "Float below INT_MIN is rejected");
    expectReject(R"({"hovered": {"fpsLimit": 1e20}})", "Huge float is rejected");
    expectReject(R"({"hovered": {"fpsLimit": 2147483648}})", "Integer above INT_MAX is rejected");
    expectReject(R"({"hovered": {"fpsLimit": "60"}})", "String for integer field is rejected");
    expectReject(R"({"hovered": {"fpsLimit": true}})", "Boolean for integer field is rejected");
    expectReject(R"({"hovered": {"fpsLimit": null}})", "Null for integer field is rejected");
    expectReject(R"({"enabled": 1})", "Number for boolean field is rejected");
    expectReject(R"([])", "Non-object root is rejected");
}
