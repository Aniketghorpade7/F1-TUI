#pragma once

#include <optional>

namespace f1dash::models {

struct Weather {
    std::optional<double> air_temperature_celsius;
    std::optional<double> track_temperature_celsius;
    std::optional<double> humidity_percent;
    std::optional<double> wind_speed_mps;
    std::optional<double> rainfall;
    std::optional<double> pressure_mbar;
};

}  // namespace f1dash::models

