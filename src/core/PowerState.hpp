// DynamicFPS for LeviLamina - power state resolution and frame pacing (no LeviLamina dependency).

#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "core/Config.hpp"

namespace dfps {

enum class PowerState : uint8_t {
    Focused,
    Hovered,
    Unfocused,
    Minimized,
    Idle,
    Disabled, // DynamicFPS switched off (config or toggle key): nothing is limited.
};

std::string_view toString(PowerState s) noexcept;

// What the window tracker observed this poll.
struct WindowObservation {
    bool   hasWindow   = false;
    bool   foreground  = false; // The foreground window belongs to the game process.
    bool   minimized   = false; // Iconic or hidden.
    bool   hovered     = false; // The cursor is over the game window.
    double idleSeconds = 0.0;   // Time since the last keyboard/mouse input.
};

PowerState resolveState(
    ConfigData const& cfg, std::optional<bool> enabledOverride, WindowObservation const& obs
) noexcept;

// The profile that applies in a state. Disabled maps to "no limit, full volume".
Profile profileFor(ConfigData const& cfg, PowerState s) noexcept;

// Deadline-based frame limiter. Call markFrame() once per frame after the game's
// own update; it returns how long to wait before the next frame may start.
class FramePacer {
public:
    using clock = std::chrono::steady_clock;

    // Returns the wait needed now to keep at most fps frames per second (0 if none).
    // fps <= 0 resets the pacer and never waits.
    clock::duration markFrame(int fps, clock::time_point now) noexcept;

    // Called after waiting to commit the frame time.
    void commit(clock::time_point frameTime) noexcept {
        mLast    = frameTime;
        mHasLast = true;
    }

    void reset() noexcept { mHasLast = false; }

private:
    clock::time_point mLast{};
    bool              mHasLast = false;
};

} // namespace dfps
