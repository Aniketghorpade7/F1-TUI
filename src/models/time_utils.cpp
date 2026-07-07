#include "models/time_utils.h"

#include <fmt/format.h>

#include <cmath>

namespace f1dash::models {

std::string format_seconds(std::optional<double> seconds) {
    if (!seconds.has_value() || *seconds <= 0.0) {
        return "--";
    }

    const auto minutes = static_cast<int>(*seconds / 60.0);
    const auto remaining = *seconds - (static_cast<double>(minutes) * 60.0);
    if (minutes > 0) {
        return fmt::format("{}:{:06.3f}", minutes, remaining);
    }
    return fmt::format("{:.3f}s", remaining);
}

std::string format_gap(std::optional<double> seconds) {
    if (!seconds.has_value()) {
        return "--";
    }
    if (std::abs(*seconds) < 0.001) {
        return "LEADER";
    }
    return fmt::format("+{:.3f}s", *seconds);
}

std::string format_temperature(std::optional<double> celsius) {
    if (!celsius.has_value()) {
        return "--";
    }
    return fmt::format("{:.1f} C", *celsius);
}

std::string format_percent(std::optional<double> percent) {
    if (!percent.has_value()) {
        return "--";
    }
    return fmt::format("{:.0f}%", *percent);
}

std::string format_number(std::optional<double> value, int precision, std::string_view suffix) {
    if (!value.has_value()) {
        return "--";
    }
    return fmt::format("{:.{}f}{}", *value, precision, suffix);
}

}  // namespace f1dash::models

