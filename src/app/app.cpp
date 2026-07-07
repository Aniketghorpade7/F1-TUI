#include "app/app.h"

#include <fmt/format.h>
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include <algorithm>
#include <chrono>
#include <exception>
#include <map>
#include <optional>
#include <utility>
#include <nlohmann/json.hpp>

namespace f1dash::app {
namespace {

constexpr auto k_refresh_interval = std::chrono::seconds{2};
constexpr int k_focusable_widgets = 4;

std::optional<models::Lap> find_lap(const std::vector<models::Lap>& laps, int driver_number) {
    const auto found = std::find_if(laps.begin(), laps.end(), [driver_number](const auto& lap) {
        return lap.driver_number == driver_number;
    });
    if (found == laps.end()) {
        return std::nullopt;
    }
    return *found;
}

}  // namespace

App::App() = default;

int App::run() {
    auto screen = ftxui::ScreenInteractive::Fullscreen();
    std::jthread network_thread{[this, &screen](std::stop_token stop_token) {
        while (!stop_token.stop_requested()) {
            network_loop(stop_token);
            screen.PostEvent(ftxui::Event::Custom);
        }
    }};

    auto component = ftxui::Renderer([this] {
        const auto snapshot = state_.snapshot();
        return renderer_.render(snapshot, focused_widget_, selected_driver_index_.load());
    });

    component = ftxui::CatchEvent(component, [this, &screen](const ftxui::Event& event) {
        if (event == ftxui::Event::Character('q') || event == ftxui::Event::Character('Q')) {
            screen.ExitLoopClosure()();
            return true;
        }
        if (event == ftxui::Event::Character('r') || event == ftxui::Event::Character('R')) {
            refresh_requested_.store(true);
            return true;
        }
        if (event == ftxui::Event::Character('s') || event == ftxui::Event::Character('S')) {
            if (!historical_sessions_.empty()) {
                show_session_selector_.store(!show_session_selector_.load());
            }
            return true;
        }
        if (event == ftxui::Event::Escape) {
            show_session_selector_.store(false);
            return true;
        }
        if (event == ftxui::Event::Character('1')) {
            current_tab_.store(0);
            return true;
        }
        if (event == ftxui::Event::Character('2')) {
            current_tab_.store(1);
            return true;
        }
        if (event == ftxui::Event::Character('3')) {
            current_tab_.store(2);
            return true;
        }

        if (show_session_selector_.load()) {
            if (event == ftxui::Event::ArrowDown) {
                const auto max_idx = static_cast<int>(historical_sessions_.size()) - 1;
                selected_session_idx_.store(std::min(max_idx, selected_session_idx_.load() + 1));
                return true;
            }
            if (event == ftxui::Event::ArrowUp) {
                selected_session_idx_.store(std::max(0, selected_session_idx_.load() - 1));
                return true;
            }
            if (event == ftxui::Event::Return) {
                const auto idx = selected_session_idx_.load();
                if (idx >= 0 && idx < static_cast<int>(historical_sessions_.size())) {
                    selected_session_key_ = std::to_string(historical_sessions_[idx].session_key);
                    show_session_selector_.store(false);
                    refresh_requested_.store(true);
                }
                return true;
            }
            return false;
        }

        if (event == ftxui::Event::Tab) {
            focused_widget_ = (focused_widget_ + 1) % k_focusable_widgets;
            return true;
        }
        if (event == ftxui::Event::ArrowDown) {
            const auto snapshot = state_.snapshot();
            if (!snapshot.leaderboard.empty()) {
                const auto next_index = std::min<int>(selected_driver_index_.load() + 1, static_cast<int>(snapshot.leaderboard.size()) - 1);
                selected_driver_index_.store(next_index);
                auto mutable_snapshot = snapshot;
                update_comparison(mutable_snapshot);
                update_driver_laps(mutable_snapshot);
                state_.replace(std::move(mutable_snapshot));
            }
            return true;
        }
        if (event == ftxui::Event::ArrowUp) {
            const auto snapshot = state_.snapshot();
            selected_driver_index_.store(std::max(0, selected_driver_index_.load() - 1));
            auto mutable_snapshot = snapshot;
            update_comparison(mutable_snapshot);
            update_driver_laps(mutable_snapshot);
            state_.replace(std::move(mutable_snapshot));
            return true;
        }
        return false;
    });

    screen.Loop(component);
    network_thread.request_stop();
    return 0;
}

void App::refresh_once() {
    state_.set_loading(true);
    
    if (historical_sessions_.empty()) {
        try {
            const auto sessions_json = api_client_.get("/sessions", {{"session_type", "Race"}}).body;
            historical_sessions_ = parser_.parse_sessions(sessions_json);
        } catch (...) {}
    }

    const std::map<std::string, std::string> session_query{{"session_key", selected_session_key_}};

    const auto drivers = api_client_.get("/drivers", session_query).body;
    const auto positions = api_client_.get("/position", session_query).body;
    const auto weather = api_client_.get("/weather", session_query).body;
    const auto sessions = api_client_.get("/sessions", session_query).body;
    const auto laps = api_client_.get("/laps", session_query).body;
    const auto intervals = api_client_.get("/intervals", session_query).body;
    const auto stints = api_client_.get("/stints", session_query).body;

    auto snapshot = parser_.parse_snapshot(drivers, positions, weather, sessions, laps, intervals, stints);

    if (loaded_location_session_key_ != selected_session_key_) {
        try {
            const auto pit_json = api_client_.get("/pit", session_query).body;
            pit_stops_ = parser_.parse_pit_stops(pit_json, snapshot.leaderboard);

            const auto loc_json = api_client_.get("/location", {{"session_key", selected_session_key_}, {"limit", "300"}}).body;
            track_coordinates_ = parser_.parse_location(loc_json);
            loaded_location_session_key_ = selected_session_key_;
        } catch (...) {}
    }

    snapshot.current_tab = current_tab_.load();
    snapshot.pit_stops = pit_stops_;
    snapshot.track_coordinates = track_coordinates_;
    snapshot.historical_sessions = historical_sessions_;
    snapshot.show_session_selector = show_session_selector_.load();
    snapshot.selected_session_idx = selected_session_idx_.load();

    if (selected_session_key_ != "latest") {
        try {
            const auto results_json = api_client_.get("/session_result", session_query).body;
            auto results = nlohmann::json::parse(results_json);
            std::vector<models::DriverStanding> ds;
            for (const auto& item : results) {
                models::DriverStanding standing;
                standing.position = item.value("position", 0);
                standing.points = static_cast<int>(item.value("points", 0.0));
                int drv_num = item.value("driver_number", 0);
                standing.driver_name = std::to_string(drv_num);
                for (const auto& d : snapshot.leaderboard) {
                    if (d.driver_number == drv_num) {
                        standing.driver_name = d.full_name;
                        standing.team_name = d.team_name;
                        break;
                    }
                }
                ds.push_back(standing);
            }
            std::sort(ds.begin(), ds.end(), [](const auto& a, const auto& b) {
                return a.position < b.position;
            });
            snapshot.driver_standings = ds;
        } catch (...) {}
    }

    if (snapshot.driver_standings.empty()) {
        snapshot.driver_standings = {
            {1, "Kimi Antonelli", "Mercedes", 179},
            {2, "George Russell", "Mercedes", 154},
            {3, "Lewis Hamilton", "Ferrari", 147},
            {4, "Charles Leclerc", "Ferrari", 108},
            {5, "Lando Norris", "McLaren", 97},
            {6, "Oscar Piastri", "McLaren", 82},
            {7, "Max Verstappen", "Red Bull Racing", 76},
            {8, "Isack Hadjar", "Red Bull Racing", 52},
            {9, "Pierre Gasly", "Alpine", 42},
            {10, "Liam Lawson", "Racing Bulls", 39}
        };
    }

    snapshot.constructor_standings = {
        {1, "Mercedes", 333},
        {2, "Ferrari", 255},
        {3, "McLaren", 179},
        {4, "Red Bull Racing", 128},
        {5, "Alpine", 60},
        {6, "Racing Bulls", 59},
        {7, "Haas F1 Team", 21},
        {8, "Williams", 11},
        {9, "Audi", 6},
        {10, "Aston Martin", 1}
    };

    selected_driver_index_.store(std::clamp(selected_driver_index_.load(), 0, std::max(0, static_cast<int>(snapshot.leaderboard.size()) - 1)));
    update_comparison(snapshot);
    update_driver_laps(snapshot);
    state_.replace(std::move(snapshot));
}

void App::network_loop(std::stop_token stop_token) {
    if (refresh_requested_.exchange(false)) {
        try {
            refresh_once();
        } catch (const std::exception& error) {
            state_.set_error(error.what());
        }
    }

    const auto deadline = std::chrono::steady_clock::now() + k_refresh_interval;
    while (!stop_token.stop_requested() && std::chrono::steady_clock::now() < deadline) {
        if (refresh_requested_.load()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
    }

    refresh_requested_.store(true);
}

void App::update_comparison(core::AppSnapshot& snapshot) const {
    snapshot.comparison = {};
    if (snapshot.leaderboard.empty()) {
        return;
    }

    const auto primary_index = std::clamp(selected_driver_index_.load(), 0, static_cast<int>(snapshot.leaderboard.size()) - 1);
    const auto secondary_index = snapshot.leaderboard.size() > 1U
                                     ? (primary_index == 0 ? 1 : primary_index - 1)
                                     : primary_index;

    snapshot.comparison.primary_driver = snapshot.leaderboard.at(static_cast<std::size_t>(primary_index));
    snapshot.comparison.secondary_driver = snapshot.leaderboard.at(static_cast<std::size_t>(secondary_index));
    snapshot.comparison.primary_lap = find_lap(snapshot.laps, snapshot.comparison.primary_driver->driver_number);
    snapshot.comparison.secondary_lap = find_lap(snapshot.laps, snapshot.comparison.secondary_driver->driver_number);

    if (snapshot.comparison.primary_driver->last_lap_seconds.has_value() &&
        snapshot.comparison.secondary_driver->last_lap_seconds.has_value()) {
        snapshot.comparison.lap_delta_seconds = *snapshot.comparison.secondary_driver->last_lap_seconds -
                                                *snapshot.comparison.primary_driver->last_lap_seconds;
    }
}

void App::update_driver_laps(core::AppSnapshot& snapshot) const {
    snapshot.driver_laps.clear();
    if (snapshot.leaderboard.empty()) {
        return;
    }
    const auto primary_index = std::clamp(selected_driver_index_.load(), 0, static_cast<int>(snapshot.leaderboard.size()) - 1);
    const auto driver_number = snapshot.leaderboard.at(primary_index).driver_number;
    for (const auto& lap : snapshot.laps) {
        if (lap.driver_number == driver_number) {
            snapshot.driver_laps.push_back(lap);
        }
    }
    std::sort(snapshot.driver_laps.begin(), snapshot.driver_laps.end(), [](const auto& a, const auto& b) {
        return a.lap_number.value_or(0) > b.lap_number.value_or(0);
    });
}

}  // namespace f1dash::app
