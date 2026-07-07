#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace f1dash::models {

std::string format_seconds(std::optional<double> seconds);
std::string format_gap(std::optional<double> seconds);
std::string format_temperature(std::optional<double> celsius);
std::string format_percent(std::optional<double> percent);
std::string format_number(std::optional<double> value, int precision, std::string_view suffix);

}  // namespace f1dash::models
