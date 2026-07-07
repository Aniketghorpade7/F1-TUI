#pragma once

#include "models/weather.h"

#include <ftxui/dom/elements.hpp>

namespace f1dash::ui::widgets {

class WeatherWidget {
public:
    [[nodiscard]] ftxui::Element render(const models::Weather& weather, bool focused) const;
};

}  // namespace f1dash::ui::widgets

