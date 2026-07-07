#pragma once

#include "models/driver.h"

#include <ftxui/dom/elements.hpp>

#include <vector>

namespace f1dash::ui::widgets {

class LeaderboardWidget {
public:
    [[nodiscard]] ftxui::Element render(const std::vector<models::Driver>& drivers, int selected_index, bool focused) const;
};

}  // namespace f1dash::ui::widgets

