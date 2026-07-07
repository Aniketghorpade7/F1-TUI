#include "ui/widgets/leaderboard/leaderboard_widget.h"

#include "models/time_utils.h"

#include <fmt/format.h>

#include <algorithm>

namespace f1dash::ui::widgets {
namespace {

ftxui::Color team_color(const models::Driver& driver) {
    if (driver.team_colour.size() != 6U) {
        return ftxui::Color::RGB(90, 115, 140);
    }
    try {
        const auto red = std::stoi(driver.team_colour.substr(0, 2), nullptr, 16);
        const auto green = std::stoi(driver.team_colour.substr(2, 2), nullptr, 16);
        const auto blue = std::stoi(driver.team_colour.substr(4, 2), nullptr, 16);
        return ftxui::Color::RGB(red, green, blue);
    } catch (...) {
        return ftxui::Color::RGB(90, 115, 140);
    }
}

}  // namespace

ftxui::Element LeaderboardWidget::render(const std::vector<models::Driver>& drivers, int selected_index, bool focused) const {
    using namespace ftxui;

    Elements rows;
    rows.push_back(hbox({
        text("POS") | size(WIDTH, EQUAL, 5) | bold,
        text("DRIVER") | size(WIDTH, EQUAL, 16) | bold,
        text("TEAM") | size(WIDTH, EQUAL, 18) | bold,
        text("GAP") | size(WIDTH, EQUAL, 12) | bold,
        text("LAST") | size(WIDTH, EQUAL, 12) | bold,
        text("TYRE") | size(WIDTH, EQUAL, 8) | bold,
    }) | color(Color::Cyan));

    if (drivers.empty()) {
        rows.push_back(text("Waiting for OpenF1 timing data...") | color(Color::GrayLight));
    }

    const auto row_count = std::min<std::size_t>(drivers.size(), 20U);
    for (std::size_t index = 0; index < row_count; ++index) {
        const auto& driver = drivers[index];
        const auto is_selected = static_cast<int>(index) == selected_index;
        auto row = hbox({
            text(driver.position.has_value() ? fmt::format("P{}", *driver.position) : "--") | size(WIDTH, EQUAL, 5),
            text(driver.broadcast_name) | size(WIDTH, EQUAL, 16),
            text(driver.team_name) | size(WIDTH, EQUAL, 18),
            text(models::format_gap(driver.gap_to_leader)) | size(WIDTH, EQUAL, 12),
            text(models::format_seconds(driver.last_lap_seconds)) | size(WIDTH, EQUAL, 12),
            text(driver.tyre_compound.value_or("--")) | size(WIDTH, EQUAL, 8),
        });

        row = row | color(team_color(driver));
        if (is_selected) {
            row = row | inverted;
        }
        rows.push_back(row);
    }

    const auto border_color = focused ? Color::Yellow : Color::BlueLight;
    return vbox(std::move(rows)) | flex | borderRounded | color(border_color);
}

}  // namespace f1dash::ui::widgets

