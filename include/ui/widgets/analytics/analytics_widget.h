#pragma once

#include "core/app_state.h"

#include <ftxui/dom/elements.hpp>

#include <vector>

namespace f1dash::ui::widgets {

class AnalyticsWidget {
public:
    [[nodiscard]] ftxui::Element render(const core::AppSnapshot& snapshot,
                                        const std::vector<models::Lap>& driver_laps) const;
};

}  // namespace f1dash::ui::widgets
