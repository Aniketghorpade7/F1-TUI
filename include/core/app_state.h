#pragma once

#include "models/comparison.h"
#include "models/driver.h"
#include "models/lap.h"
#include "models/session.h"
#include "models/weather.h"
#include "models/pit_stop.h"
#include "models/standings.h"

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include <utility>

namespace f1dash::core {

struct AppSnapshot {
    std::vector<models::Driver> leaderboard;
    std::vector<models::Lap> laps;
    models::Weather weather;
    models::Session session;
    models::Comparison comparison;
    std::optional<std::string> error_message;
    std::chrono::system_clock::time_point last_updated{};
    bool loading{true};

    // New fields
    int current_tab{0}; // 0: Live, 1: Laps & Pit & Track, 2: Championship Standings
    std::vector<models::PitStop> pit_stops;
    std::vector<models::DriverStanding> driver_standings;
    std::vector<models::ConstructorStanding> constructor_standings;
    std::vector<std::pair<float, float>> track_coordinates;
    std::vector<models::Session> historical_sessions;
    bool show_session_selector{false};
    int selected_session_idx{0};
    std::vector<models::Lap> driver_laps; // Laps of currently selected driver
};

class AppState {
public:
    AppState() = default;

    AppSnapshot snapshot() const;
    void replace(AppSnapshot snapshot);
    void set_error(std::string message);
    void set_loading(bool loading);

private:
    mutable std::mutex mutex_;
    AppSnapshot snapshot_;
};

}  // namespace f1dash::core

