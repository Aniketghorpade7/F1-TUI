#pragma once

#include "core/app_state.h"

#include <ftxui/dom/elements.hpp>

namespace f1dash::ui::widgets {

class FooterWidget {
public:
    [[nodiscard]] ftxui::Element render(const core::AppSnapshot& snapshot, int focused_widget) const;
};

}  // namespace f1dash::ui::widgets

