#pragma once

#include "models/driver.h"
#include "models/lap.h"

#include <optional>

namespace f1dash::models {

struct Comparison {
    std::optional<Driver> primary_driver;
    std::optional<Driver> secondary_driver;
    std::optional<Lap> primary_lap;
    std::optional<Lap> secondary_lap;
    std::optional<double> lap_delta_seconds;
};

}  // namespace f1dash::models

