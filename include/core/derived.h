#pragma once

#include "core/app_state.h"
#include "models/comparison.h"

#include <vector>

namespace f1dash::core {

// Pure derivations computed on the UI thread from a snapshot plus the local
// driver selection. These replace the old pattern of mutating the shared
// snapshot when the selection changed.

[[nodiscard]] int clamp_driver_index(const AppSnapshot& snapshot, int index);

[[nodiscard]] models::Comparison derive_comparison(const AppSnapshot& snapshot,
                                                   int selected_driver_index);

[[nodiscard]] std::vector<models::Lap> derive_driver_laps(const AppSnapshot& snapshot,
                                                          int selected_driver_index);

}  // namespace f1dash::core
