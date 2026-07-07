#pragma once

#include "api/api_client.h"
#include "core/app_state.h"
#include "parser/openf1_parser.h"
#include "ui/renderer.h"

#include <atomic>
#include <thread>

namespace f1dash::app {

class App {
public:
    App();
    int run();

private:
    void refresh_once();
    void network_loop(std::stop_token stop_token);
    void update_comparison(core::AppSnapshot& snapshot) const;
    void update_driver_laps(core::AppSnapshot& snapshot) const;

    api::ApiClient api_client_;
    parser::OpenF1Parser parser_;
    core::AppState state_;
    ui::Renderer renderer_;
    std::atomic_bool refresh_requested_{true};
    int focused_widget_{0};
    std::atomic_int selected_driver_index_{0};

    // New member variables
    std::string selected_session_key_{"latest"};
    std::string loaded_location_session_key_{""};
    std::atomic_int current_tab_{0};
    std::atomic_bool show_session_selector_{false};
    std::atomic_int selected_session_idx_{0};

    std::vector<models::Session> historical_sessions_;
    std::vector<std::pair<float, float>> track_coordinates_;
    std::vector<models::PitStop> pit_stops_;
};

}  // namespace f1dash::app
