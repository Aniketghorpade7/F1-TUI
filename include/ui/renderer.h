#pragma once

#include "core/app_state.h"
#include "ui/widgets/comparison/comparison_widget.h"
#include "ui/widgets/footer/footer_widget.h"
#include "ui/widgets/header/header_widget.h"
#include "ui/widgets/leaderboard/leaderboard_widget.h"
#include "ui/widgets/weather/weather_widget.h"

#include <ftxui/dom/elements.hpp>

namespace f1dash::ui {

class Renderer {
public:
    [[nodiscard]] ftxui::Element render(const core::AppSnapshot& snapshot,
                                        int focused_widget,
                                        int selected_driver_index) const;

private:
    widgets::HeaderWidget header_;
    widgets::LeaderboardWidget leaderboard_;
    widgets::ComparisonWidget comparison_;
    widgets::WeatherWidget weather_;
    widgets::FooterWidget footer_;
};

}  // namespace f1dash::ui

