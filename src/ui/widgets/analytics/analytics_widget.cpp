#include "ui/widgets/analytics/analytics_widget.h"

#include "models/time_utils.h"

#include <fmt/format.h>
#include <ftxui/dom/canvas.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace f1dash::ui::widgets {

ftxui::Element AnalyticsWidget::render(const core::AppSnapshot& snapshot,
                                       const std::vector<models::Lap>& driver_laps) const {
    using namespace ftxui;

    // Lap History Table
    Elements lap_rows;
    lap_rows.push_back(hbox({
        text("LAP") | size(WIDTH, EQUAL, 6) | bold | color(Color::Cyan),
        text("LAP TIME") | size(WIDTH, EQUAL, 12) | bold | color(Color::Cyan),
        text("S1") | size(WIDTH, EQUAL, 10) | bold | color(Color::Cyan),
        text("S2") | size(WIDTH, EQUAL, 10) | bold | color(Color::Cyan),
        text("S3") | size(WIDTH, EQUAL, 10) | bold | color(Color::Cyan),
    }));
    lap_rows.push_back(separator());

    if (driver_laps.empty()) {
        lap_rows.push_back(text("No lap data for this driver") | color(Color::GrayDark));
    } else {
        const auto show_limit = std::min<size_t>(driver_laps.size(), 10U);
        for (size_t i = 0; i < show_limit; ++i) {
            const auto& lap = driver_laps[i];
            lap_rows.push_back(hbox({
                text(lap.lap_number.has_value() ? std::to_string(*lap.lap_number) : "--") | size(WIDTH, EQUAL, 6),
                text(models::format_seconds(lap.lap_duration_seconds)) | size(WIDTH, EQUAL, 12),
                text(models::format_seconds(lap.sector_1_seconds)) | size(WIDTH, EQUAL, 10),
                text(models::format_seconds(lap.sector_2_seconds)) | size(WIDTH, EQUAL, 10),
                text(models::format_seconds(lap.sector_3_seconds)) | size(WIDTH, EQUAL, 10),
            }));
        }
    }

    // Pit Stop Table
    Elements pit_rows;
    pit_rows.push_back(hbox({
        text("LAP") | size(WIDTH, EQUAL, 6) | bold | color(Color::Cyan),
        text("DRIVER") | size(WIDTH, EQUAL, 8) | bold | color(Color::Cyan),
        text("STOP") | size(WIDTH, EQUAL, 10) | bold | color(Color::Cyan),
        text("LANE") | size(WIDTH, EQUAL, 10) | bold | color(Color::Cyan),
    }));
    pit_rows.push_back(separator());

    if (snapshot.pit_stops.empty()) {
        pit_rows.push_back(text("No pit stops recorded") | color(Color::GrayDark));
    } else {
        const auto show_limit = std::min<size_t>(snapshot.pit_stops.size(), 10U);
        for (size_t i = 0; i < show_limit; ++i) {
            const auto& pit = snapshot.pit_stops[i];
            pit_rows.push_back(hbox({
                text(pit.lap_number.has_value() ? std::to_string(*pit.lap_number) : "--") | size(WIDTH, EQUAL, 6),
                text(pit.driver_acronym) | size(WIDTH, EQUAL, 8),
                text(pit.stop_duration.has_value() ? fmt::format("{:.2f}s", *pit.stop_duration) : "--") | size(WIDTH, EQUAL, 10),
                text(pit.lane_duration.has_value() ? fmt::format("{:.2f}s", *pit.lane_duration) : "--") | size(WIDTH, EQUAL, 10),
            }));
        }
    }

    // Draw Circuit Map on Canvas
    auto map_canvas = Canvas(120, 60);
    if (!snapshot.track_coordinates.empty()) {
        float min_x = snapshot.track_coordinates[0].first;
        float max_x = min_x;
        float min_y = snapshot.track_coordinates[0].second;
        float max_y = min_y;
        for (const auto& p : snapshot.track_coordinates) {
            min_x = std::min(min_x, p.first);
            max_x = std::max(max_x, p.first);
            min_y = std::min(min_y, p.second);
            max_y = std::max(max_y, p.second);
        }
        float range_x = max_x - min_x;
        float range_y = max_y - min_y;
        if (range_x > 0.0f && range_y > 0.0f) {
            auto to_canvas = [&](float x, float y) -> std::pair<int, int> {
                int cx = static_cast<int>(5.0f + 110.0f * (x - min_x) / range_x);
                int cy = static_cast<int>(5.0f + 50.0f * (max_y - y) / range_y);  // Invert Y
                return {cx, cy};
            };
            for (size_t i = 1; i < snapshot.track_coordinates.size(); ++i) {
                auto [x1, y1] = to_canvas(snapshot.track_coordinates[i - 1].first, snapshot.track_coordinates[i - 1].second);
                auto [x2, y2] = to_canvas(snapshot.track_coordinates[i].first, snapshot.track_coordinates[i].second);
                map_canvas.DrawPointLine(x1, y1, x2, y2, Color::Cyan);
            }
            auto [x1, y1] = to_canvas(snapshot.track_coordinates.back().first, snapshot.track_coordinates.back().second);
            auto [x2, y2] = to_canvas(snapshot.track_coordinates.front().first, snapshot.track_coordinates.front().second);
            map_canvas.DrawPointLine(x1, y1, x2, y2, Color::Cyan);
        }
    }

    auto left_side = vbox({
        window(text(" LAP HISTORY (Selected Driver)") | bold | color(Color::Cyan), vbox(std::move(lap_rows))) | flex_grow,
        window(text(" PIT STOP LOG") | bold | color(Color::Cyan), vbox(std::move(pit_rows))) | size(HEIGHT, EQUAL, 12),
    });

    auto right_side = window(text(" CIRCUIT MAP") | bold | color(Color::Cyan),
                             vbox({
                                 canvas(std::move(map_canvas)) | center | flex,
                                 text("  (Sampled location telemetry)") | color(Color::GrayDark) | center
                             })) | flex_grow;

    return hbox({
        left_side | size(WIDTH, EQUAL, 52),
        right_side | flex_grow,
    }) | flex;
}

}  // namespace f1dash::ui::widgets
