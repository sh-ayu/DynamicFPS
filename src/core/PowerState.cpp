// DynamicFPS for LeviLamina - power state resolution and frame pacing.

#include "core/PowerState.hpp"

namespace dfps {

std::string_view toString(PowerState s) noexcept {
    switch (s) {
    case PowerState::Focused: return "focused";
    case PowerState::Hovered: return "hovered";
    case PowerState::Unfocused: return "unfocused";
    case PowerState::Minimized: return "minimized";
    case PowerState::Idle: return "idle";
    case PowerState::Disabled: return "disabled";
    }
    return "unknown";
}

PowerState resolveState(
    ConfigData const& cfg, std::optional<bool> enabledOverride, WindowObservation const& obs
) noexcept {
    if (!enabledOverride.value_or(cfg.enabled) || !obs.hasWindow) return PowerState::Disabled;
    if (obs.minimized) return PowerState::Minimized;
    if (!obs.foreground) return obs.hovered ? PowerState::Hovered : PowerState::Unfocused;
    if (cfg.idle.enabled && obs.idleSeconds >= static_cast<double>(cfg.idle.timeoutSeconds)) {
        return PowerState::Idle;
    }
    return PowerState::Focused;
}

Profile profileFor(ConfigData const& cfg, PowerState s) noexcept {
    switch (s) {
    case PowerState::Focused: return cfg.focused;
    case PowerState::Hovered: return cfg.hovered;
    case PowerState::Unfocused: return cfg.unfocused;
    case PowerState::Minimized: return cfg.minimized;
    case PowerState::Idle: return cfg.idle.profile;
    case PowerState::Disabled: break;
    }
    return Profile{0, 100};
}

FramePacer::clock::duration FramePacer::markFrame(int fps, clock::time_point now) noexcept {
    if (fps <= 0) {
        mHasLast = false;
        return clock::duration::zero();
    }
    auto const interval = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / fps));
    if (!mHasLast) {
        commit(now);
        return clock::duration::zero();
    }
    auto const deadline = mLast + interval;
    if (now >= deadline) {
        // Behind schedule (the game itself is slower than the limit): never try to "catch up".
        commit(now);
        return clock::duration::zero();
    }
    return deadline - now;
}

} // namespace dfps
