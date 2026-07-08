#include "ui/components/leaderboard_component.h"

#include "models/time_utils.h"
#include "ui/theme.h"

#include <cmath>
#include <fmt/format.h>
#include <ftxui/component/event.hpp>
#include <ftxui/component/mouse.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace f1dash::ui {
namespace {

// Movement-since-start indicator: green ▲n gained, red ▼n lost, dim dot level.
ftxui::Element movement_cell(const std::optional<int>& gained) {
    using namespace ftxui;
    if (!gained.has_value() || *gained == 0) {
        return text("  -") | color(Color::GrayDark);
    }
    if (*gained > 0) {
        return text(fmt::format("▲{}", *gained)) | color(Color::Green);
    }
    return text(fmt::format("▼{}", -*gained)) | color(Color::Red);
}

bool nearly_equal(double a, double b) {
    return std::fabs(a - b) < 0.001;
}

// Purple for the overall session-best lap, green for a personal best, else default.
ftxui::Element last_lap_cell(const models::Driver& driver, const std::optional<double>& session_best) {
    using namespace ftxui;
    auto element = text(models::format_seconds(driver.last_lap_seconds));
    if (!driver.last_lap_seconds.has_value()) {
        return element;
    }
    const double last = *driver.last_lap_seconds;
    if (session_best.has_value() && nearly_equal(last, *session_best)) {
        return element | color(Color::Magenta) | bold;
    }
    if (driver.best_lap_seconds.has_value() && nearly_equal(last, *driver.best_lap_seconds)) {
        return element | color(Color::Green);
    }
    return element;
}

}  // namespace

LeaderboardComponent::LeaderboardComponent(std::function<const core::AppSnapshot&()> snapshot,
                                           std::function<int()> selected_index,
                                           std::function<void(int)> on_select,
                                           std::function<bool()> focused)
    : snapshot_{std::move(snapshot)},
      selected_index_{std::move(selected_index)},
      on_select_{std::move(on_select)},
      focused_{std::move(focused)} {}

ftxui::Element LeaderboardComponent::Render() {
    using namespace ftxui;

    const auto& drivers = snapshot_().leaderboard;
    const auto selected = selected_index_();
    const auto driver_count = static_cast<int>(drivers.size());

    // Viewport height from last frame's box: subtract border (2) and header (1).
    const auto inner_height = box_.y_max - box_.y_min + 1;
    if (inner_height >= 4) {
        visible_rows_ = inner_height - 3;
    }
    scroll_offset_ = std::clamp(scroll_offset_, 0, std::max(0, driver_count - visible_rows_));
    first_visible_ = scroll_offset_;

    const auto& session_best = snapshot_().session_best_lap_seconds;

    Elements rows;
    rows.push_back(hbox({
        text("POS") | size(WIDTH, EQUAL, 5) | bold,
        text("+/-") | size(WIDTH, EQUAL, 4) | bold,
        text("DRIVER") | size(WIDTH, EQUAL, 15) | bold,
        text("TEAM") | size(WIDTH, EQUAL, 17) | bold,
        text("GAP") | size(WIDTH, EQUAL, 11) | bold,
        text("LAST") | size(WIDTH, EQUAL, 11) | bold,
        text("TYRE") | size(WIDTH, EQUAL, 6) | bold,
    }) | color(Color::Cyan));

    if (drivers.empty()) {
        rows.push_back(text("Waiting for OpenF1 timing data...") | color(Color::GrayLight));
    }

    const auto shown = std::max(0, std::min(driver_count - scroll_offset_, visible_rows_));
    row_boxes_.assign(static_cast<std::size_t>(shown), Box{});
    for (int slot = 0; slot < shown; ++slot) {
        const auto index = scroll_offset_ + slot;
        const auto& driver = drivers[static_cast<std::size_t>(index)];
        // Team color applies to the identity columns; tyre and lap colors are
        // applied per-cell so they aren't overridden by a whole-row color.
        auto row = hbox({
            text(driver.position.has_value() ? fmt::format("P{}", *driver.position) : "--") |
                size(WIDTH, EQUAL, 5) | color(theme::team_color(driver.team_colour)),
            movement_cell(driver.positions_gained) | size(WIDTH, EQUAL, 4),
            text(driver.broadcast_name) | size(WIDTH, EQUAL, 15) | color(theme::team_color(driver.team_colour)),
            text(driver.team_name) | size(WIDTH, EQUAL, 17) | color(theme::team_color(driver.team_colour)),
            text(models::format_gap(driver.gap_to_leader)) | size(WIDTH, EQUAL, 11),
            last_lap_cell(driver, session_best) | size(WIDTH, EQUAL, 11),
            text(theme::tyre_label(driver.tyre_compound)) | size(WIDTH, EQUAL, 6) |
                color(theme::tyre_color(driver.tyre_compound)),
        });

        if (index == selected) {
            row = row | inverted;
        } else if (index == hovered_row_) {
            row = row | bgcolor(Color::RGB(40, 50, 70));
        }
        rows.push_back(row | reflect(row_boxes_[static_cast<std::size_t>(slot)]));
    }

    const auto border_color = focused_() ? Color::Yellow : Color::BlueLight;
    return vbox(std::move(rows)) | flex | borderRounded | color(border_color) | reflect(box_);
}

bool LeaderboardComponent::OnEvent(ftxui::Event event) {
    using namespace ftxui;

    const auto driver_count = static_cast<int>(snapshot_().leaderboard.size());

    if (event.is_mouse()) {
        const auto& mouse = event.mouse();
        hovered_row_ = -1;
        if (!box_.Contain(mouse.x, mouse.y)) {
            return false;
        }
        for (std::size_t slot = 0; slot < row_boxes_.size(); ++slot) {
            if (row_boxes_[slot].Contain(mouse.x, mouse.y)) {
                hovered_row_ = first_visible_ + static_cast<int>(slot);
                break;
            }
        }
        if (mouse.button == Mouse::WheelUp) {
            scroll_offset_ = std::max(0, scroll_offset_ - 1);
            return true;
        }
        if (mouse.button == Mouse::WheelDown) {
            scroll_offset_ = std::min(std::max(0, driver_count - visible_rows_), scroll_offset_ + 1);
            return true;
        }
        if (mouse.button == Mouse::Left && mouse.motion == Mouse::Pressed && hovered_row_ >= 0) {
            on_select_(hovered_row_);
            return true;
        }
        return false;
    }

    if (!focused_()) {
        return false;
    }
    if (event == Event::ArrowDown) {
        on_select_(selected_index_() + 1);
        ensure_visible(selected_index_());
        return true;
    }
    if (event == Event::ArrowUp) {
        on_select_(selected_index_() - 1);
        ensure_visible(selected_index_());
        return true;
    }
    if (event == Event::PageDown) {
        scroll_offset_ = std::min(std::max(0, driver_count - visible_rows_), scroll_offset_ + visible_rows_);
        return true;
    }
    if (event == Event::PageUp) {
        scroll_offset_ = std::max(0, scroll_offset_ - visible_rows_);
        return true;
    }
    return false;
}

void LeaderboardComponent::ensure_visible(int index) {
    if (index < scroll_offset_) {
        scroll_offset_ = index;
    } else if (index >= scroll_offset_ + visible_rows_) {
        scroll_offset_ = index - visible_rows_ + 1;
    }
}

}  // namespace f1dash::ui
