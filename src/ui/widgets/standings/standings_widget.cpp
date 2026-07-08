#include "ui/widgets/standings/standings_widget.h"

#include <fmt/format.h>

#include <string>
#include <utility>

namespace f1dash::ui::widgets {

ftxui::Element StandingsWidget::render(const core::AppSnapshot& snapshot) const {
    using namespace ftxui;

    // Driver standings list
    Elements ds_rows;
    ds_rows.push_back(hbox({
        text("POS") | size(WIDTH, EQUAL, 6) | bold | color(Color::Cyan),
        text("DRIVER") | size(WIDTH, EQUAL, 22) | bold | color(Color::Cyan),
        text("TEAM") | size(WIDTH, EQUAL, 20) | bold | color(Color::Cyan),
        text("PTS") | size(WIDTH, EQUAL, 8) | bold | color(Color::Cyan),
    }));
    ds_rows.push_back(separator());

    for (const auto& item : snapshot.driver_standings) {
        ds_rows.push_back(hbox({
            text(fmt::format("P{}", item.position)) | size(WIDTH, EQUAL, 6),
            text(item.driver_name) | size(WIDTH, EQUAL, 22),
            text(item.team_name) | size(WIDTH, EQUAL, 20),
            text(std::to_string(item.points)) | size(WIDTH, EQUAL, 8),
        }));
    }

    // Constructor standings list
    Elements cs_rows;
    cs_rows.push_back(hbox({
        text("POS") | size(WIDTH, EQUAL, 6) | bold | color(Color::Cyan),
        text("CONSTRUCTOR") | size(WIDTH, EQUAL, 26) | bold | color(Color::Cyan),
        text("PTS") | size(WIDTH, EQUAL, 8) | bold | color(Color::Cyan),
    }));
    cs_rows.push_back(separator());

    for (const auto& item : snapshot.constructor_standings) {
        cs_rows.push_back(hbox({
            text(fmt::format("P{}", item.position)) | size(WIDTH, EQUAL, 6),
            text(item.team_name) | size(WIDTH, EQUAL, 26),
            text(std::to_string(item.points)) | size(WIDTH, EQUAL, 8),
        }));
    }

    auto left_side = window(text(" DRIVERS STANDINGS ") | bold | color(Color::Cyan), vbox(std::move(ds_rows))) | flex_grow;
    auto right_side = window(text(" CONSTRUCTORS STANDINGS ") | bold | color(Color::Cyan), vbox(std::move(cs_rows))) | flex_grow;

    return hbox({
        left_side | flex_grow,
        right_side | flex_grow,
    }) | flex;
}

}  // namespace f1dash::ui::widgets
