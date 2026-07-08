#include "app/app.h"

#include "ui/components/main_component.h"

#include <fmt/format.h>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <fstream>
#include <nlohmann/json.hpp>

namespace f1dash::app {
namespace {

// OpenF1 free tier: 3 req/s and 30 req/min. Spacing satisfies the per-second
// cap; the sliding-window budget (with reserve) satisfies the per-minute cap.
constexpr auto k_request_spacing = std::chrono::milliseconds{350};
constexpr int k_minute_budget = 28;
constexpr auto k_budget_window = std::chrono::minutes{1};
constexpr auto k_rate_limit_cooldown = std::chrono::seconds{60};
constexpr auto k_throttle_window = std::chrono::minutes{5};
constexpr auto k_retry_delay = std::chrono::seconds{30};
constexpr auto k_idle_slice = std::chrono::milliseconds{100};

constexpr auto k_park_delay = std::chrono::minutes{5};        // after repeated failures
constexpr auto k_idle_probe = std::chrono::seconds{60};       // intervals probe while idle
constexpr auto k_idle_slow = std::chrono::seconds{120};       // position/laps while idle
constexpr auto k_full_fetch_timeout = std::chrono::seconds{20};  // one-time large payloads
constexpr auto k_intervals_window_s = 15 * 60;                // recent-data window
constexpr auto k_outline_start_offset_s = 10 * 60;            // track outline sample window
constexpr auto k_outline_window_s = 2 * 60;

constexpr auto k_never = std::chrono::steady_clock::time_point::max();

bool is_rate_limit(const std::string& message) {
    return message.find("429") != std::string::npos;
}

// OpenF1 answers zero-match queries with HTTP 404 "No results found."
bool is_no_results(const std::string& message) {
    return message.find("404") != std::string::npos;
}

// Parse the first 19 chars of an ISO timestamp ("2026-07-05T14:00:00"), add
// an offset, and format back. OpenF1 timestamps are UTC.
std::string iso_add(const std::string& iso, long offset_seconds) {
    std::tm tm{};
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday,
                    &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) {
        return iso;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    const auto when = timegm(&tm) + offset_seconds;
    std::tm out{};
    gmtime_r(&when, &out);
    char buffer[20];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &out);
    return buffer;
}

std::string utc_now_iso(long offset_seconds) {
    const auto when = std::time(nullptr) + offset_seconds;
    std::tm out{};
    gmtime_r(&when, &out);
    char buffer[20];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &out);
    return buffer;
}

}  // namespace

App::App() {
    using std::chrono::seconds;
    jobs_ = {
        {Endpoint::SessionsList, seconds{0}, {}},
        {Endpoint::Drivers, seconds{0}, {}},
        {Endpoint::Sessions, seconds{300}, {}},
        {Endpoint::Weather, seconds{60}, {}},
        {Endpoint::Stints, seconds{60}, {}},
        {Endpoint::Pit, seconds{60}, {}},
        {Endpoint::Laps, seconds{15}, {}},
        {Endpoint::Position, seconds{12}, {}},
        {Endpoint::Intervals, seconds{6}, {}},
        {Endpoint::Location, seconds{0}, {}},
        {Endpoint::SessionResult, seconds{0}, {}},
    };
    if (const char* log_path = std::getenv("F1DASH_REQUEST_LOG")) {
        request_log_path_ = log_path;
    }
    if (const char* base = std::getenv("F1DASH_API_BASE")) {
        api_client_ = api::ApiClient{base};
    }
    if (const char* session = std::getenv("F1DASH_SESSION")) {
        selected_session_key_ = session;
    }
}

int App::run() {
    auto screen = ftxui::ScreenInteractive::Fullscreen();
    std::jthread network_thread{[this, &screen](std::stop_token stop_token) {
        while (!stop_token.stop_requested()) {
            if (network_pass(stop_token)) {
                screen.PostEvent(ftxui::Event::Custom);
            }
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

bool App::network_pass(std::stop_token stop_token) {
    const auto session_key = current_session_key();
    if (session_key != active_session_key_) {
        handle_session_change(session_key);
    }

    if (refresh_requested_.exchange(false)) {
        if (session_key == "latest") {
            mark_due({Endpoint::Intervals, Endpoint::Position, Endpoint::Laps});
        } else {
            mark_all_due();
        }
    }

    const auto now = std::chrono::steady_clock::now();
    Job* due = nullptr;
    for (auto& job : jobs_) {
        if (job.endpoint == Endpoint::SessionResult && session_key == "latest") {
            continue;
        }
        if (job.next_due > now) {
            continue;
        }
        if (due == nullptr || job.next_due < due->next_due) {
            due = &job;
        }
    }

    if (due == nullptr || now < cooldown_until_) {
        std::this_thread::sleep_for(k_idle_slice);
        return false;
    }

    wait_for_budget(stop_token);
    if (stop_token.stop_requested()) {
        return false;
    }

    return execute_job(*due, session_key);
}

void App::wait_for_budget(std::stop_token stop_token) {
    for (;;) {
        if (stop_token.stop_requested()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        while (!request_times_.empty() && now - request_times_.front() >= k_budget_window) {
            request_times_.pop_front();
        }
        if (static_cast<int>(request_times_.size()) >= k_minute_budget) {
            std::this_thread::sleep_for(k_idle_slice);
            continue;
        }
        if (now - last_request_ < k_request_spacing) {
            std::this_thread::sleep_for(k_request_spacing - (now - last_request_));
            continue;
        }
        return;
    }
}

bool App::execute_job(Job& job, const std::string& session_key) {
    std::string endpoint_path;
    std::map<std::string, std::string> query{{"session_key", session_key}};
    std::optional<std::chrono::seconds> timeout_override;
    // A 404 on the recent-window intervals refresh specifically means the live
    // session has gone quiet, which drives idle mode (other 404s just park).
    bool windowed_intervals = false;

    switch (job.endpoint) {
        case Endpoint::SessionsList:
            endpoint_path = "/sessions";
            query = {};  // all sessions, all types; grouped into weekends in the UI
            timeout_override = k_full_fetch_timeout;
            break;
        case Endpoint::Drivers: endpoint_path = "/drivers"; break;
        case Endpoint::Sessions: endpoint_path = "/sessions"; break;
        case Endpoint::Weather: endpoint_path = "/weather"; break;
        case Endpoint::Stints: endpoint_path = "/stints"; break;
        case Endpoint::Pit: endpoint_path = "/pit"; break;
        case Endpoint::Laps: endpoint_path = "/laps"; break;
        case Endpoint::Position: endpoint_path = "/position"; break;
        case Endpoint::Intervals:
            endpoint_path = "/intervals";
            if (bodies_.find(Endpoint::Intervals) == bodies_.end()) {
                // First fetch per session: full history (can be MBs for a
                // finished race), so allow a longer timeout.
                timeout_override = k_full_fetch_timeout;
            } else {
                // Refresh: only recent records; tiny during live running.
                query.emplace("date>", utc_now_iso(-k_intervals_window_s));
                windowed_intervals = true;
            }
            break;
        case Endpoint::Location: {
            // Track outline: one driver over a 2-minute window mid-session
            // (the undocumented "limit" filter is rejected with a 404).
            const auto driver = first_driver_number();
            const auto start = session_start_iso();
            if (!driver.has_value() || !start.has_value()) {
                job.next_due = std::chrono::steady_clock::now() + std::chrono::seconds{5};
                return false;  // dependencies not cached yet; no request made
            }
            endpoint_path = "/location";
            query.emplace("driver_number", *driver);
            query.emplace("date>", iso_add(*start, k_outline_start_offset_s));
            query.emplace("date<", iso_add(*start, k_outline_start_offset_s + k_outline_window_s));
            break;
        }
        case Endpoint::SessionResult: endpoint_path = "/session_result"; break;
    }

    state_.set_loading(true);

    const auto started = std::chrono::steady_clock::now();
    last_request_ = started;
    request_times_.push_back(started);
    log_request(endpoint_path);

    std::string body;
    try {
        body = api_client_.get(endpoint_path, query, timeout_override).body;
    } catch (const std::exception& error) {
        const std::string message{error.what()};
        const auto now = std::chrono::steady_clock::now();
        if (is_no_results(message)) {
            // OpenF1 answers "no matching data" with a 404. This is a data gap,
            // not a failure: an idle/not-yet-started live session, a dataless or
            // future session, or an endpoint this session simply has no data for.
            // Keep whatever is cached, don't flash an error, and probe/park
            // rather than churn on the 30s retry path.
            job.failures = 0;
            if (windowed_intervals) {
                session_idle_ = true;
                job.next_due = now + k_idle_probe;
            } else {
                job.next_due = now + k_park_delay;
            }
            state_.set_loading(false);
            return false;
        }
        ++consecutive_failures_;
        if (is_rate_limit(message)) {
            cooldown_until_ = now + k_rate_limit_cooldown;
            throttle_until_ = now + k_throttle_window;
            state_.set_error(message + " - cooling down for 60s", consecutive_failures_);
        } else {
            state_.set_error(message, consecutive_failures_);
        }
        ++job.failures;
        job.next_due = now + (job.failures >= 3 ? std::chrono::steady_clock::duration{k_park_delay}
                                                : std::chrono::steady_clock::duration{k_retry_delay});
        return true;  // error state changed; wake the UI
    }
    job.failures = 0;
    consecutive_failures_ = 0;

    // Fresh interval records prove the session is active again: restore the
    // fast cadences and pull position/laps forward immediately.
    if (windowed_intervals && session_idle_) {
        session_idle_ = false;
        mark_due({Endpoint::Position, Endpoint::Laps});
    }

    // Schedule the next run: historical sessions are immutable, so every job
    // runs once; on "latest", cadenced jobs repeat (slowed while the session
    // is idle, doubled while throttled after a 429).
    const bool live = session_key == "latest";
    if (!live || job.live_period == std::chrono::seconds{0}) {
        job.next_due = k_never;
    } else {
        auto period = job.live_period;
        if (session_idle_) {
            if (job.endpoint == Endpoint::Intervals) {
                period = k_idle_probe;
            } else if (job.endpoint == Endpoint::Position || job.endpoint == Endpoint::Laps) {
                period = k_idle_slow;
            }
        }
        if (std::chrono::steady_clock::now() < throttle_until_) {
            period *= 2;
        }
        job.next_due = std::chrono::steady_clock::now() + period;
    }

    try {
        switch (job.endpoint) {
            case Endpoint::SessionsList:
                historical_sessions_ = parser_.parse_sessions(body);
                break;
            case Endpoint::Location:
                track_coordinates_ = parser_.parse_location(body);
                break;
            case Endpoint::Sessions:
                if (live) {
                    detect_session_rollover(body);
                }
                bodies_[job.endpoint] = std::move(body);
                break;
            default:
                bodies_[job.endpoint] = std::move(body);
                break;
        }
        publish_snapshot(session_key);
    } catch (const std::exception& error) {
        // A parse failure means data arrived but was malformed — surface it,
        // but it is not a connection loss, so don't arm the banner.
        state_.set_error(error.what(), consecutive_failures_);
        job.next_due = std::chrono::steady_clock::now() + k_retry_delay;
    }
    return true;
}

bool App::publish_snapshot(const std::string& session_key) {
    // The driver list is the anchor: without it there is nothing to show, so we
    // keep the previous snapshot until it arrives. Every other endpoint is
    // optional — some sessions (e.g. practice) have no position or interval
    // data, and requiring all of them would leave such sessions never
    // displaying. Missing bodies parse as empty arrays.
    if (bodies_.find(Endpoint::Drivers) == bodies_.end()) {
        return false;
    }
    const auto body_or_empty = [this](Endpoint endpoint) -> const std::string& {
        static const std::string empty = "[]";
        const auto it = bodies_.find(endpoint);
        return it == bodies_.end() ? empty : it->second;
    };

    auto snapshot = parser_.parse_snapshot(body_or_empty(Endpoint::Drivers), body_or_empty(Endpoint::Position),
                                           body_or_empty(Endpoint::Weather), body_or_empty(Endpoint::Sessions),
                                           body_or_empty(Endpoint::Laps), body_or_empty(Endpoint::Intervals),
                                           body_or_empty(Endpoint::Stints));

    if (const auto pit = bodies_.find(Endpoint::Pit); pit != bodies_.end()) {
        try {
            pit_stops_ = parser_.parse_pit_stops(pit->second, snapshot.leaderboard);
        } catch (...) {}
    }
    snapshot.pit_stops = pit_stops_;
    snapshot.track_coordinates = track_coordinates_;
    snapshot.historical_sessions = historical_sessions_;
    snapshot.is_historical = session_key != "latest";

    if (session_key != "latest") {
        if (const auto results = bodies_.find(Endpoint::SessionResult); results != bodies_.end()) {
            try {
                auto parsed = nlohmann::json::parse(results->second);
                std::vector<models::DriverStanding> ds;
                for (const auto& item : parsed) {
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
    return true;
}

void App::handle_session_change(const std::string& session_key) {
    active_session_key_ = session_key;
    session_idle_ = false;
    bodies_.clear();
    pit_stops_.clear();
    track_coordinates_.clear();
    for (auto& job : jobs_) {
        if (job.endpoint != Endpoint::SessionsList) {
            job.next_due = {};
        }
    }
    state_.set_loading(true);
}

void App::detect_session_rollover(const std::string& sessions_body) {
    try {
        const auto parsed = nlohmann::json::parse(sessions_body);
        if (!parsed.is_array() || parsed.empty()) {
            return;
        }
        const int key = parsed.back().value("session_key", 0);
        if (key != 0 && live_session_key_seen_ != 0 && key != live_session_key_seen_) {
            // "latest" now points at a new session: force a full reload.
            active_session_key_.clear();
        }
        live_session_key_seen_ = key;
    } catch (...) {}
}

std::optional<std::string> App::first_driver_number() const {
    const auto drivers = bodies_.find(Endpoint::Drivers);
    if (drivers == bodies_.end()) {
        return std::nullopt;
    }
    try {
        const auto parsed = nlohmann::json::parse(drivers->second);
        if (!parsed.is_array() || parsed.empty()) {
            return std::nullopt;
        }
        const int number = parsed.front().value("driver_number", 0);
        if (number == 0) {
            return std::nullopt;
        }
        return std::to_string(number);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> App::session_start_iso() const {
    const auto sessions = bodies_.find(Endpoint::Sessions);
    if (sessions == bodies_.end()) {
        return std::nullopt;
    }
    try {
        const auto parsed = nlohmann::json::parse(sessions->second);
        if (!parsed.is_array() || parsed.empty()) {
            return std::nullopt;
        }
        auto start = parsed.back().value("date_start", std::string{});
        if (start.size() < 19) {
            return std::nullopt;
        }
        return start.substr(0, 19);
    } catch (...) {
        return std::nullopt;
    }
}

void App::mark_due(std::initializer_list<Endpoint> endpoints) {
    for (auto& job : jobs_) {
        for (const auto endpoint : endpoints) {
            if (job.endpoint == endpoint) {
                job.next_due = {};
            }
        }
    }
}

void App::mark_all_due() {
    for (auto& job : jobs_) {
        // The race list and track outline never change; leave them cached.
        if (job.endpoint != Endpoint::SessionsList && job.endpoint != Endpoint::Location) {
            job.next_due = {};
        }
    }
}

void App::log_request(const std::string& endpoint_path) {
    if (request_log_path_.empty()) {
        return;
    }
    std::ofstream log{request_log_path_, std::ios::app};
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();
    log << fmt::format("{} {}\n", now, endpoint_path);
}

}  // namespace f1dash::app
