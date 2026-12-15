// DynamicFPS for LeviLamina - JSON config parsing and normalization.

#include "core/ConfigJson.hpp"

#include <climits>
#include <cmath>
#include <stdexcept>

namespace dfps {

void normalizeConfig(nlohmann::json& value, nlohmann::json const& defaults) {
    if (defaults.is_object()) {
        if (!value.is_object()) throw std::runtime_error("expected a JSON object");
        for (auto const& [key, field] : defaults.items()) {
            if (auto it = value.find(key); it != value.end()) normalizeConfig(*it, field);
        }
    } else if (defaults.is_number_integer()) {
        if (value.is_number_unsigned()) {
            auto const number = value.get<nlohmann::json::number_unsigned_t>();
            if (number > static_cast<nlohmann::json::number_unsigned_t>(INT_MAX)) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(number);
        } else if (value.is_number_integer()) {
            auto const number = value.get<nlohmann::json::number_integer_t>();
            if (number < INT_MIN || number > INT_MAX) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(number);
        } else if (value.is_number_float()) {
            double const raw = value.get<double>();
            double const rounded = std::round(raw);
            if (!std::isfinite(raw) || !std::isfinite(rounded) ||
                rounded < static_cast<double>(INT_MIN) || rounded > static_cast<double>(INT_MAX)) {
                throw std::runtime_error("expected a 32-bit integer");
            }
            value = static_cast<int>(rounded);
        } else {
            throw std::runtime_error("expected a 32-bit integer");
        }
    } else if (value.type() != defaults.type()) {
        throw std::runtime_error("unexpected JSON field type");
    }
}

ConfigData parseConfigJson(std::string_view contents) {
    nlohmann::json defaults = ConfigData{};
    auto edited = nlohmann::json::parse(contents);
    normalizeConfig(edited, defaults);
    defaults.update(edited, true);
    auto config = defaults.get<ConfigData>();
    sanitize(config);
    return config;
}

std::string serializeConfigJson(ConfigData const& config) {
    return nlohmann::json(config).dump(4) + '\n';
}

} // namespace dfps
