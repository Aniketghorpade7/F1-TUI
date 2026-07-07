#include "ui/renderer.h"

#include <ftxui/dom/elements.hpp>
#include <ftxui/dom/canvas.hpp>
#include <fmt/format.h>
#include "models/time_utils.h"

#include <string>
#include <vector>
#include <algorithm>

namespace f1dash::ui {

ftxui::Element Renderer::render(const core::AppSnapshot& snapshot,
                                int focused_widget,
                                int selected_driver_index) const {
    using namespace ftxui;

    // Header tab titles
    auto tabs = hbox({
        text(snapshot.current_tab == 0 ? " [1: LIVE TIMING] " : "  1: Live Timing  ") | (snapshot.current_tab == 0 ? bold | color(Color::Cyan) : color(Color::GrayLight)),
        text(snapshot.current_tab == 1 ? " [2: ANALYTICS] " : "  2: Analytics  ") | (snapshot.current_tab == 1 ? bold | color(Color::Cyan) : color(Color::GrayLight)),
        text(snapshot.current_tab == 2 ? " [3: STANDINGS] " : "  3: Standings  ") | (snapshot.current_tab == 2 ? bold | color(Color::Cyan) : color(Color::GrayLight)),
    });

    Element content = text("No data");

    if (snapshot.current_tab == 0) {
        // Tab 0: Live View
        auto left_column = vbox({
            leaderboard_.render(snapshot.leaderboard, selected_driver_index, focused_widget == 0) | flex_grow,
            weather_.render(snapshot.weather, focused_widget == 2) | size(HEIGHT, GREATER_THAN, 10),
        });

        auto right_column = vbox({
            comparison_.render(snapshot.comparison, focused_widget == 1) | flex_grow,
            window(text(" SESSION INFO") | bold | color(Color::Cyan),
                   vbox({
                       hbox(text("Type: ") | color(Color::GrayLight), text(snapshot.session.session_type)),
                       hbox(text("Country: ") | color(Color::GrayLight), text(snapshot.session.country_name.empty() ? "--" : snapshot.session.country_name)),
                       hbox(text("Circuit: ") | color(Color::GrayLight), text(snapshot.session.circuit_short_name.empty() ? "--" : snapshot.session.circuit_short_name)),
                       hbox(text("Session key: ") | color(Color::GrayLight), text(std::to_string(snapshot.session.session_key))),
                   })) |
                color(focused_widget == 3 ? Color::Yellow : Color::BlueLight) | size(HEIGHT, GREATER_THAN, 10),
        });

        content = hbox({
            left_column | flex_grow,
            right_column | flex_grow,
        }) | flex;
    } else if (snapshot.current_tab == 1) {
        // Tab 1: Analytics View (Lap History, Pit Stop Log, and Circuit Map Canvas)
        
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
        
        const auto& laps_to_show = snapshot.driver_laps;
        if (laps_to_show.empty()) {
            lap_rows.push_back(text("No lap data for this driver") | color(Color::GrayDark));
        } else {
            const auto show_limit = std::min<size_t>(laps_to_show.size(), 10U);
            for (size_t i = 0; i < show_limit; ++i) {
                const auto& lap = laps_to_show[i];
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
        // Determine canvas dimensions based on average text resolution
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
                    // Fit coordinate within 5 to 115 in X, and 5 to 55 in Y
                    int cx = static_cast<int>(5.0f + 110.0f * (x - min_x) / range_x);
                    int cy = static_cast<int>(5.0f + 50.0f * (max_y - y) / range_y); // Invert Y
                    return {cx, cy};
                };
                for (size_t i = 1; i < snapshot.track_coordinates.size(); ++i) {
                    auto [x1, y1] = to_canvas(snapshot.track_coordinates[i-1].first, snapshot.track_coordinates[i-1].second);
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

        content = hbox({
            left_side | size(WIDTH, EQUAL, 52),
            right_side | flex_grow,
        }) | flex;

    } else if (snapshot.current_tab == 2) {
        // Tab 2: Standings View
        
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

        content = hbox({
            left_side | flex_grow,
            right_side | flex_grow,
        }) | flex;
    }

    auto main_layout = vbox({
        hbox({
            header_.render(snapshot) | flex_grow,
            window(text(" TABS "), tabs) | size(HEIGHT, EQUAL, 3),
        }) | size(HEIGHT, EQUAL, 3),
        content,
        footer_.render(snapshot, focused_widget) | size(HEIGHT, EQUAL, 3),
    }) | bgcolor(Color::RGB(12, 15, 21));

    if (snapshot.show_session_selector && !snapshot.historical_sessions.empty()) {
        Elements selector_rows;
        selector_rows.push_back(text("  SELECT HISTORICAL RACE  ") | bold | color(Color::Yellow) | center);
        selector_rows.push_back(separator());

        const auto selector_limit = std::min<size_t>(snapshot.historical_sessions.size(), 12U);
        for (size_t i = 0; i < selector_limit; ++i) {
            const auto& s = snapshot.historical_sessions[i];
            std::string date_str = s.date_start.size() >= 10 ? s.date_start.substr(0, 10) : "";
            auto label = fmt::format(" [{}] {} - {} ", date_str, s.circuit_short_name, s.session_name);
            auto element = text(label);
            if (static_cast<int>(i) == snapshot.selected_session_idx) {
                element = element | inverted | color(Color::Yellow);
            }
            selector_rows.push_back(element);
        }

        auto selector_dialog = vbox(std::move(selector_rows)) | borderDouble | color(Color::Yellow) | center | size(WIDTH, LESS_THAN, 60);

        return dbox({
            main_layout,
            selector_dialog,
        });
    }

    return main_layout;
}

}  // namespace f1dash::ui
