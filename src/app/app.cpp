#include "app/app.h"

#include "ui/components/main_component.h"

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include <algorithm>
#include <chrono>
#include <exception>
#include <map>
#include <nlohmann/json.hpp>

namespace f1dash::app {
namespace {

constexpr auto k_refresh_interval = std::chrono::seconds{2};
// OpenF1's free tier allows 3 req/s and 30 req/min; pace bursts and rest a
// full minute-budget after a 429.
constexpr auto k_request_spacing = std::chrono::milliseconds{350};
constexpr auto k_rate_limit_backoff = std::chrono::seconds{30};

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

    auto main_component = ftxui::Make<ui::MainComponent>(
        state_,
        ui::MainComponent::Callbacks{
            .quit = [&screen] { screen.Exit(); },
            .refresh_now = [this] { refresh_requested_.store(true); },
            .select_session = [this](std::string session_key) { select_session(std::move(session_key)); },
        });

    screen.Loop(main_component);
    network_thread.request_stop();
    return 0;
}

std::string App::current_session_key() {
    const std::lock_guard lock{session_key_mutex_};
    return selected_session_key_;
}

void App::select_session(std::string session_key) {
    {
        const std::lock_guard lock{session_key_mutex_};
        selected_session_key_ = std::move(session_key);
    }
    refresh_requested_.store(true);
}

void App::refresh_once() {
    state_.set_loading(true);

    const auto session_key = current_session_key();

    const auto fetch = [this](const std::string& endpoint, const std::map<std::string, std::string>& query) {
        std::this_thread::sleep_for(k_request_spacing);
        return api_client_.get(endpoint, query).body;
    };

    if (historical_sessions_.empty()) {
        try {
            const auto sessions_json = fetch("/sessions", {{"session_type", "Race"}});
            historical_sessions_ = parser_.parse_sessions(sessions_json);
        } catch (...) {}
    }

    const std::map<std::string, std::string> session_query{{"session_key", session_key}};

    const auto drivers = fetch("/drivers", session_query);
    const auto positions = fetch("/position", session_query);
    const auto weather = fetch("/weather", session_query);
    const auto sessions = fetch("/sessions", session_query);
    const auto laps = fetch("/laps", session_query);
    const auto intervals = fetch("/intervals", session_query);
    const auto stints = fetch("/stints", session_query);

    auto snapshot = parser_.parse_snapshot(drivers, positions, weather, sessions, laps, intervals, stints);

    if (loaded_location_session_key_ != session_key) {
        try {
            const auto pit_json = fetch("/pit", session_query);
            pit_stops_ = parser_.parse_pit_stops(pit_json, snapshot.leaderboard);

            const auto loc_json = fetch("/location", {{"session_key", session_key}, {"limit", "300"}});
            track_coordinates_ = parser_.parse_location(loc_json);
            loaded_location_session_key_ = session_key;
        } catch (...) {}
    }

    snapshot.pit_stops = pit_stops_;
    snapshot.track_coordinates = track_coordinates_;
    snapshot.historical_sessions = historical_sessions_;

    if (session_key != "latest") {
        try {
            const auto results_json = fetch("/session_result", session_query);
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

    state_.replace(std::move(snapshot));
}

void App::network_loop(std::stop_token stop_token) {
    if (refresh_requested_.exchange(false)) {
        try {
            refresh_once();
            rate_limit_backoff_ = false;
        } catch (const std::exception& error) {
            const std::string message{error.what()};
            rate_limit_backoff_ = message.find("429") != std::string::npos;
            state_.set_error(rate_limit_backoff_ ? message + " - pausing 30s before retrying" : message);
        }
    }

    const auto deadline = std::chrono::steady_clock::now() +
                          (rate_limit_backoff_ ? std::chrono::duration_cast<std::chrono::steady_clock::duration>(k_rate_limit_backoff)
                                               : std::chrono::duration_cast<std::chrono::steady_clock::duration>(k_refresh_interval));
    while (!stop_token.stop_requested() && std::chrono::steady_clock::now() < deadline) {
        if (refresh_requested_.load()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
    }

    refresh_requested_.store(true);
}

}  // namespace f1dash::app
