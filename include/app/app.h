#pragma once

#include "api/api_client.h"
#include "core/app_state.h"
#include "parser/openf1_parser.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace f1dash::app {

class App {
public:
    App();
    int run();

private:
    void refresh_once();
    void network_loop(std::stop_token stop_token);
    [[nodiscard]] std::string current_session_key();
    void select_session(std::string session_key);

    api::ApiClient api_client_;
    parser::OpenF1Parser parser_;
    core::AppState state_;
    std::atomic_bool refresh_requested_{true};
    bool rate_limit_backoff_{false};  // network-thread-only

    // Written by the UI thread (session selector), read by the network thread.
    std::mutex session_key_mutex_;
    std::string selected_session_key_{"latest"};

    // Network-thread-only caches; published to the UI via the snapshot.
    std::string loaded_location_session_key_{};
    std::vector<models::Session> historical_sessions_;
    std::vector<std::pair<float, float>> track_coordinates_;
    std::vector<models::PitStop> pit_stops_;
};

}  // namespace f1dash::app
