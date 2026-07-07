#pragma once

#include <optional>
#include <string>

namespace f1dash::models {

struct PitStop {
    int driver_number{};
    std::string driver_acronym;
    std::optional<int> lap_number;
    std::optional<double> stop_duration;
    std::optional<double> lane_duration;
    std::string date;
};

}  // namespace f1dash::models
