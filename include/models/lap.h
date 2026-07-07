#pragma once

#include <optional>
#include <string>

namespace f1dash::models {

struct Lap {
    int driver_number{};
    std::optional<double> lap_duration_seconds;
    std::optional<double> sector_1_seconds;
    std::optional<double> sector_2_seconds;
    std::optional<double> sector_3_seconds;
    std::optional<int> lap_number;
    std::string recorded_at;
};

}  // namespace f1dash::models

