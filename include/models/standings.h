#pragma once

#include <string>
#include <vector>

namespace f1dash::models {

struct DriverStanding {
    int position{};
    std::string driver_name;
    std::string team_name;
    int points{};
};

struct ConstructorStanding {
    int position{};
    std::string team_name;
    int points{};
};

}  // namespace f1dash::models
