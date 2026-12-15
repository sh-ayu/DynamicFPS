// DynamicFPS for LeviLamina - JSON config parsing and normalization (no LeviLamina dependency).

#pragma once

#include "core/Config.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>

namespace dfps {

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Profile, fpsLimit, volumePercent)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(IdleConfig, enabled, timeoutSeconds, profile)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ConfigData, version, enabled, toggleKey, fullSpeedWhileLoading,
                                   showToggleMessages, focused, hovered, unfocused, minimized, idle)

// Validates field types recursively against defaults and rewrites numbers for integer fields as
// 32-bit int. Settings editors (such as ModMenuBE sliders) may write 60 as 60.0, so finite floats
// within the 32-bit int range are rounded and accepted.
void normalizeConfig(nlohmann::json& value, nlohmann::json const& defaults);

ConfigData  parseConfigJson(std::string_view contents);
std::string serializeConfigJson(ConfigData const& config);

} // namespace dfps
