#include "core/derived.h"

#include <algorithm>
#include <optional>

namespace f1dash::core {
namespace {

std::optional<models::Lap> find_lap(const std::vector<models::Lap>& laps, int driver_number) {
    const auto found = std::find_if(laps.begin(), laps.end(), [driver_number](const auto& lap) {
        return lap.driver_number == driver_number;
    });
    if (found == laps.end()) {
        return std::nullopt;
    }
    return *found;
}

}  // namespace

int clamp_driver_index(const AppSnapshot& snapshot, int index) {
    return std::clamp(index, 0, std::max(0, static_cast<int>(snapshot.leaderboard.size()) - 1));
}

models::Comparison derive_comparison(const AppSnapshot& snapshot, int selected_driver_index) {
    models::Comparison comparison;
    if (snapshot.leaderboard.empty()) {
        return comparison;
    }

    const auto primary_index = clamp_driver_index(snapshot, selected_driver_index);
    const auto secondary_index = snapshot.leaderboard.size() > 1U
                                     ? (primary_index == 0 ? 1 : primary_index - 1)
                                     : primary_index;

    comparison.primary_driver = snapshot.leaderboard.at(static_cast<std::size_t>(primary_index));
    comparison.secondary_driver = snapshot.leaderboard.at(static_cast<std::size_t>(secondary_index));
    comparison.primary_lap = find_lap(snapshot.laps, comparison.primary_driver->driver_number);
    comparison.secondary_lap = find_lap(snapshot.laps, comparison.secondary_driver->driver_number);

    if (comparison.primary_driver->last_lap_seconds.has_value() &&
        comparison.secondary_driver->last_lap_seconds.has_value()) {
        comparison.lap_delta_seconds = *comparison.secondary_driver->last_lap_seconds -
                                       *comparison.primary_driver->last_lap_seconds;
    }
    return comparison;
}

std::vector<models::Lap> derive_driver_laps(const AppSnapshot& snapshot, int selected_driver_index) {
    std::vector<models::Lap> driver_laps;
    if (snapshot.leaderboard.empty()) {
        return driver_laps;
    }
    const auto primary_index = clamp_driver_index(snapshot, selected_driver_index);
    const auto driver_number = snapshot.leaderboard.at(static_cast<std::size_t>(primary_index)).driver_number;
    for (const auto& lap : snapshot.laps) {
        if (lap.driver_number == driver_number) {
            driver_laps.push_back(lap);
        }
    }
    std::sort(driver_laps.begin(), driver_laps.end(), [](const auto& a, const auto& b) {
        return a.lap_number.value_or(0) > b.lap_number.value_or(0);
    });
    return driver_laps;
}

}  // namespace f1dash::core
