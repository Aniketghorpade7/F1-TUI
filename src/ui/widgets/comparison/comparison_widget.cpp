#include "ui/widgets/comparison/comparison_widget.h"

#include "models/time_utils.h"

#include <fmt/format.h>

#include <optional>
#include <string>

namespace f1dash::ui::widgets {
namespace {

std::string driver_name(const std::optional<models::Driver>& driver) {
    if (!driver.has_value()) {
        return "--";
    }
    return driver->broadcast_name.empty() ? driver->full_name : driver->broadcast_name;
}

std::string tyre(const std::optional<models::Driver>& driver) {
    if (!driver.has_value()) {
        return "--";
    }
    return driver->tyre_compound.value_or("--");
}

std::string position(const std::optional<models::Driver>& driver) {
    if (!driver.has_value() || !driver->position.has_value()) {
        return "--";
    }
    return fmt::format("P{}", *driver->position);
}

std::optional<double> last_lap(const std::optional<models::Driver>& driver) {
    if (!driver.has_value()) {
        return std::nullopt;
    }
    return driver->last_lap_seconds;
}

std::optional<double> best_lap(const std::optional<models::Driver>& driver) {
    if (!driver.has_value()) {
        return std::nullopt;
    }
    return driver->best_lap_seconds;
}

std::optional<double> sector_1(const std::optional<models::Lap>& lap) {
    if (!lap.has_value()) {
        return std::nullopt;
    }
    return lap->sector_1_seconds;
}

std::optional<double> sector_2(const std::optional<models::Lap>& lap) {
    if (!lap.has_value()) {
        return std::nullopt;
    }
    return lap->sector_2_seconds;
}

std::optional<double> sector_3(const std::optional<models::Lap>& lap) {
    if (!lap.has_value()) {
        return std::nullopt;
    }
    return lap->sector_3_seconds;
}

ftxui::Element stat_row(std::string label, std::string left, std::string right) {
    using namespace ftxui;
    return hbox({
        text(std::move(label)) | color(Color::GrayLight) | size(WIDTH, EQUAL, 13),
        text(std::move(left)) | size(WIDTH, EQUAL, 13),
        text(std::move(right)) | size(WIDTH, EQUAL, 13),
    });
}

}  // namespace

ftxui::Element ComparisonWidget::render(const models::Comparison& comparison, bool focused) const {
    using namespace ftxui;

    const auto border_color = focused ? Color::Yellow : Color::BlueLight;
    const auto& left_driver = comparison.primary_driver;
    const auto& right_driver = comparison.secondary_driver;
    const auto& left_lap = comparison.primary_lap;
    const auto& right_lap = comparison.secondary_lap;

    return vbox({
               text(" DRIVER COMPARISON") | bold | color(Color::Cyan),
               separator(),
               hbox({
                   text(driver_name(left_driver)) | bold | color(Color::White) | size(WIDTH, EQUAL, 13),
                   filler(),
                   text(driver_name(right_driver)) | bold | color(Color::White) | size(WIDTH, EQUAL, 13),
               }),
               separator(),
               stat_row("Position", position(left_driver), position(right_driver)),
               stat_row("Last Lap",
                        models::format_seconds(last_lap(left_driver)),
                        models::format_seconds(last_lap(right_driver))),
               stat_row("Best Lap",
                        models::format_seconds(best_lap(left_driver)),
                        models::format_seconds(best_lap(right_driver))),
               stat_row("Sector 1",
                        models::format_seconds(sector_1(left_lap)),
                        models::format_seconds(sector_1(right_lap))),
               stat_row("Sector 2",
                        models::format_seconds(sector_2(left_lap)),
                        models::format_seconds(sector_2(right_lap))),
               stat_row("Sector 3",
                        models::format_seconds(sector_3(left_lap)),
                        models::format_seconds(sector_3(right_lap))),
               stat_row("Tyre", tyre(left_driver), tyre(right_driver)),
               separator(),
               text("Delta " + models::format_gap(comparison.lap_delta_seconds)) | color(Color::MagentaLight),
           }) |
           flex | borderRounded | color(border_color);
}

}  // namespace f1dash::ui::widgets
