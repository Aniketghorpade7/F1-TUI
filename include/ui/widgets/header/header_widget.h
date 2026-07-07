#pragma once

#include "core/app_state.h"

#include <ftxui/dom/elements.hpp>

namespace f1dash::ui::widgets {

class HeaderWidget {
public:
    [[nodiscard]] ftxui::Element render(const core::AppSnapshot& snapshot) const;
};

}  // namespace f1dash::ui::widgets

