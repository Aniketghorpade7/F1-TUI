#pragma once

#include "models/comparison.h"

#include <ftxui/dom/elements.hpp>

namespace f1dash::ui::widgets {

class ComparisonWidget {
public:
    [[nodiscard]] ftxui::Element render(const models::Comparison& comparison, bool focused) const;
};

}  // namespace f1dash::ui::widgets

