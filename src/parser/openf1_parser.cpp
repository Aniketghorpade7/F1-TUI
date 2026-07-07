#include "parser/openf1_parser.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace f1dash::parser {
namespace {

using Json = nlohmann::json;

template <typename T>
std::optional<T> optional_number(const Json& value, std::string_view key) {
    const std::string field{key};
    if (!value.contains(field) || value.at(field).is_null()) {
        return std::nullopt;
    }

    const auto& item = value.at(field);
    if (item.is_number()) {
        return item.get<T>();
    }

    if (item.is_string()) {
        auto text = item.get<std::string>();
        if (!text.empty() && text.front() == '+') {
            text.erase(text.begin());
        }

        char* end = nullptr;
        if constexpr (std::is_integral_v<T>) {
            const auto parsed = std::strtol(text.c_str(), &end, 10);
            if (end != text.c_str()) {
                return static_cast<T>(parsed);
            }
        } else {
            const auto parsed = std::strtod(text.c_str(), &end);
            if (end != text.c_str()) {
                return static_cast<T>(parsed);
            }
        }
    }

    return std::nullopt;
}

std::string optional_string(const Json& value, std::string_view key, std::string fallback = {}) {
    const std::string field{key};
    if (!value.contains(field) || value.at(field).is_null()) {
        return fallback;
    }
    if (value.at(field).is_string()) {
        return value.at(field).get<std::string>();
    }
    return value.at(field).dump();
}

Json parse_array(const std::string& body, std::string_view endpoint) {
    try {
        auto parsed = Json::parse(body);
        if (!parsed.is_array()) {
            throw std::runtime_error{"response was not a JSON array"};
        }
        return parsed;
    } catch (const Json::exception& error) {
        throw std::runtime_error{std::string{"Failed to parse "} + std::string{endpoint} + ": " + error.what()};
    }
}

}  // namespace

core::AppSnapshot OpenF1Parser::parse_snapshot(const std::string& drivers_json,
                                               const std::string& positions_json,
                                               const std::string& weather_json,
                                               const std::string& sessions_json,
                                               const std::string& laps_json,
                                               const std::string& intervals_json,
                                               const std::string& stints_json) const {
    std::map<int, models::Driver> drivers;

    for (const auto& item : parse_array(drivers_json, "drivers")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        if (!driver_number.has_value()) {
            continue;
        }

        auto& driver = drivers[*driver_number];
        driver.driver_number = *driver_number;
        driver.broadcast_name = optional_string(item, "broadcast_name", "DRV");
        driver.full_name = optional_string(item, "full_name", driver.broadcast_name);
        driver.name_acronym = optional_string(item, "name_acronym", driver.broadcast_name);
        driver.team_name = optional_string(item, "team_name", "Unknown Team");
        driver.team_colour = optional_string(item, "team_colour");
        driver.country_code = optional_string(item, "country_code");
    }

    for (const auto& item : parse_array(positions_json, "position")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        const auto position = optional_number<int>(item, "position");
        if (driver_number.has_value() && position.has_value()) {
            drivers[*driver_number].driver_number = *driver_number;
            drivers[*driver_number].position = *position;
        }
    }

    std::map<int, models::Lap> latest_laps;
    std::map<int, double> best_laps;
    for (const auto& item : parse_array(laps_json, "laps")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        if (!driver_number.has_value()) {
            continue;
        }

        models::Lap lap;
        lap.driver_number = *driver_number;
        lap.lap_duration_seconds = optional_number<double>(item, "lap_duration");
        lap.sector_1_seconds = optional_number<double>(item, "duration_sector_1");
        lap.sector_2_seconds = optional_number<double>(item, "duration_sector_2");
        lap.sector_3_seconds = optional_number<double>(item, "duration_sector_3");
        lap.lap_number = optional_number<int>(item, "lap_number");
        lap.recorded_at = optional_string(item, "date_start");
        latest_laps[*driver_number] = lap;

        if (lap.lap_duration_seconds.has_value() && *lap.lap_duration_seconds > 0.0) {
            auto best = best_laps.find(*driver_number);
            if (best == best_laps.end() || *lap.lap_duration_seconds < best->second) {
                best_laps[*driver_number] = *lap.lap_duration_seconds;
            }
        }
    }

    for (const auto& [driver_number, lap] : latest_laps) {
        drivers[driver_number].driver_number = driver_number;
        drivers[driver_number].last_lap_seconds = lap.lap_duration_seconds;
    }

    for (const auto& [driver_number, best_lap] : best_laps) {
        drivers[driver_number].best_lap_seconds = best_lap;
    }

    for (const auto& item : parse_array(intervals_json, "intervals")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        if (!driver_number.has_value()) {
            continue;
        }
        drivers[*driver_number].driver_number = *driver_number;
        drivers[*driver_number].gap_to_leader = optional_number<double>(item, "gap_to_leader");
        drivers[*driver_number].interval_to_ahead = optional_number<double>(item, "interval");
    }

    for (const auto& item : parse_array(stints_json, "stints")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        if (!driver_number.has_value()) {
            continue;
        }
        const auto compound = optional_string(item, "compound");
        if (!compound.empty()) {
            drivers[*driver_number].driver_number = *driver_number;
            drivers[*driver_number].tyre_compound = compound;
        }
    }

    models::Weather weather;
    const auto weather_records = parse_array(weather_json, "weather");
    if (!weather_records.empty()) {
        const auto& latest = weather_records.back();
        weather.air_temperature_celsius = optional_number<double>(latest, "air_temperature");
        weather.track_temperature_celsius = optional_number<double>(latest, "track_temperature");
        weather.humidity_percent = optional_number<double>(latest, "humidity");
        weather.wind_speed_mps = optional_number<double>(latest, "wind_speed");
        weather.rainfall = optional_number<double>(latest, "rainfall");
        weather.pressure_mbar = optional_number<double>(latest, "pressure");
    }

    models::Session session;
    const auto session_records = parse_array(sessions_json, "sessions");
    if (!session_records.empty()) {
        const auto& latest = session_records.back();
        session.session_key = optional_number<int>(latest, "session_key").value_or(0);
        session.meeting_key = optional_number<int>(latest, "meeting_key").value_or(0);
        session.session_name = optional_string(latest, "session_name", "Unknown Session");
        session.session_type = optional_string(latest, "session_type", "Unknown");
        session.country_name = optional_string(latest, "country_name");
        session.circuit_short_name = optional_string(latest, "circuit_short_name");
        session.date_start = optional_string(latest, "date_start");
        session.date_end = optional_string(latest, "date_end");
    }

    std::vector<models::Driver> leaderboard;
    leaderboard.reserve(drivers.size());
    for (auto& [_, driver] : drivers) {
        if (driver.broadcast_name.empty()) {
            driver.broadcast_name = driver.name_acronym.empty() ? std::to_string(driver.driver_number) : driver.name_acronym;
        }
        if (driver.full_name.empty()) {
            driver.full_name = driver.broadcast_name;
        }
        if (driver.team_name.empty()) {
            driver.team_name = "Unknown Team";
        }
        leaderboard.push_back(std::move(driver));
    }

    std::sort(leaderboard.begin(), leaderboard.end(), [](const auto& left, const auto& right) {
        return left.position.value_or(999) < right.position.value_or(999);
    });

    std::vector<models::Lap> laps;
    laps.reserve(latest_laps.size());
    for (const auto& [_, lap] : latest_laps) {
        laps.push_back(lap);
    }

    models::Comparison comparison;
    if (!leaderboard.empty()) {
        comparison.primary_driver = leaderboard.front();
        const auto lap = latest_laps.find(leaderboard.front().driver_number);
        if (lap != latest_laps.end()) {
            comparison.primary_lap = lap->second;
        }
    }
    if (leaderboard.size() > 1U) {
        comparison.secondary_driver = leaderboard.at(1);
        const auto lap = latest_laps.find(leaderboard.at(1).driver_number);
        if (lap != latest_laps.end()) {
            comparison.secondary_lap = lap->second;
        }
    }
    if (comparison.primary_driver.has_value() && comparison.secondary_driver.has_value() &&
        comparison.primary_driver->last_lap_seconds.has_value() &&
        comparison.secondary_driver->last_lap_seconds.has_value()) {
        comparison.lap_delta_seconds = *comparison.secondary_driver->last_lap_seconds -
                                       *comparison.primary_driver->last_lap_seconds;
    }

    return core::AppSnapshot{
        .leaderboard = std::move(leaderboard),
        .laps = std::move(laps),
        .weather = weather,
        .session = session,
        .comparison = comparison,
        .error_message = std::nullopt,
        .last_updated = std::chrono::system_clock::now(),
        .loading = false,
        .current_tab = 0,
        .pit_stops = {},
        .driver_standings = {},
        .constructor_standings = {},
        .track_coordinates = {},
        .historical_sessions = {},
        .show_session_selector = false,
        .selected_session_idx = 0,
        .driver_laps = {}
    };
}

std::vector<models::PitStop> OpenF1Parser::parse_pit_stops(const std::string& pit_json, const std::vector<models::Driver>& leaderboard) const {
    std::vector<models::PitStop> pit_stops;
    for (const auto& item : parse_array(pit_json, "pit")) {
        const auto driver_number = optional_number<int>(item, "driver_number");
        if (!driver_number.has_value()) {
            continue;
        }

        models::PitStop pit;
        pit.driver_number = *driver_number;
        
        // Find driver acronym
        pit.driver_acronym = std::to_string(*driver_number);
        for (const auto& driver : leaderboard) {
            if (driver.driver_number == *driver_number) {
                pit.driver_acronym = driver.name_acronym;
                break;
            }
        }

        pit.lap_number = optional_number<int>(item, "lap_number");
        pit.stop_duration = optional_number<double>(item, "stop_duration");
        pit.lane_duration = optional_number<double>(item, "lane_duration");
        pit.date = optional_string(item, "date");
        pit_stops.push_back(pit);
    }
    // Sort pit stops chronologically or by lap number descending
    std::sort(pit_stops.begin(), pit_stops.end(), [](const auto& a, const auto& b) {
        return a.lap_number.value_or(0) > b.lap_number.value_or(0);
    });
    return pit_stops;
}

std::vector<std::pair<float, float>> OpenF1Parser::parse_location(const std::string& location_json) const {
    std::vector<std::pair<float, float>> coordinates;
    for (const auto& item : parse_array(location_json, "location")) {
        const auto x = optional_number<float>(item, "x");
        const auto y = optional_number<float>(item, "y");
        if (x.has_value() && y.has_value()) {
            coordinates.push_back({*x, *y});
        }
    }
    return coordinates;
}

std::vector<models::Session> OpenF1Parser::parse_sessions(const std::string& sessions_json) const {
    std::vector<models::Session> sessions;
    for (const auto& item : parse_array(sessions_json, "sessions")) {
        models::Session session;
        session.session_key = optional_number<int>(item, "session_key").value_or(0);
        session.meeting_key = optional_number<int>(item, "meeting_key").value_or(0);
        session.session_name = optional_string(item, "session_name", "Unknown Session");
        session.session_type = optional_string(item, "session_type", "Unknown");
        session.country_name = optional_string(item, "country_name");
        session.circuit_short_name = optional_string(item, "circuit_short_name");
        session.date_start = optional_string(item, "date_start");
        session.date_end = optional_string(item, "date_end");
        sessions.push_back(session);
    }
    // Sort sessions by date descending
    std::sort(sessions.begin(), sessions.end(), [](const auto& a, const auto& b) {
        return a.date_start > b.date_start;
    });
    return sessions;
}

}  // namespace f1dash::parser
