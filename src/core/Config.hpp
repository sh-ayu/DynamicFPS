// DynamicFPS for LeviLamina (Minecraft Bedrock client).
// Behaviour modelled on Dynamic FPS by juliand665 & contributors (MIT).
// This file has no LeviLamina dependency so it can be unit-tested standalone.

#pragma once

#include <string>

namespace dfps {

// One power state's behaviour.
//  fpsLimit:      frames per second while in this state; 0 = do not limit.
//  volumePercent: game volume (per-app volume in the Windows mixer) as a percentage
//                 of the volume the player normally uses; 100 = unchanged.
struct Profile {
    int fpsLimit      = 0;
    int volumePercent = 100;
};

struct IdleConfig {
    bool    enabled        = false; // Java Dynamic FPS calls this "abandoned".
    int     timeoutSeconds = 300;
    Profile profile{10, 100};
};

struct ConfigData {
    int version = 1;

    bool        enabled   = true;
    std::string toggleKey = "none"; // e.g. "F12", "Ctrl+Shift+D"; "none" = unbound.
    // Do not limit while Minecraft shows a loading screen (world join, dimension change).
    bool fullSpeedWhileLoading = true;
    // Print a chat line when the toggle key / command switches DynamicFPS.
    bool showToggleMessages = true;

    Profile focused{0, 100};
    Profile hovered{60, 100};  // Not focused, but the mouse is over the game window.
    Profile unfocused{10, 25};
    Profile minimized{1, 0};
    IdleConfig idle{};
};

inline constexpr int kMinFps = 1;
inline constexpr int kMaxFps = 1000;

inline int clampInt(int v, int lo, int hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

inline void sanitizeProfile(Profile& p) noexcept {
    p.fpsLimit      = p.fpsLimit <= 0 ? 0 : clampInt(p.fpsLimit, kMinFps, kMaxFps);
    p.volumePercent = clampInt(p.volumePercent, 0, 100);
}

// Clamps every value into its valid range; returns true if anything changed.
inline bool sanitize(ConfigData& c) {
    ConfigData const before = c;
    sanitizeProfile(c.focused);
    sanitizeProfile(c.hovered);
    sanitizeProfile(c.unfocused);
    sanitizeProfile(c.minimized);
    sanitizeProfile(c.idle.profile);
    c.idle.timeoutSeconds = clampInt(c.idle.timeoutSeconds, 10, 24 * 60 * 60);
    if (c.toggleKey.empty()) c.toggleKey = "none";

    auto same = [](Profile const& a, Profile const& b) {
        return a.fpsLimit == b.fpsLimit && a.volumePercent == b.volumePercent;
    };
    return !(same(before.focused, c.focused) && same(before.hovered, c.hovered)
             && same(before.unfocused, c.unfocused) && same(before.minimized, c.minimized)
             && same(before.idle.profile, c.idle.profile) && before.idle.timeoutSeconds == c.idle.timeoutSeconds
             && before.toggleKey == c.toggleKey);
}

} // namespace dfps
