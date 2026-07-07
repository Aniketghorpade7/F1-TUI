#pragma once

#include <string>

namespace f1dash::models {

struct Session {
    int session_key{};
    int meeting_key{};
    std::string session_name{"Unknown Session"};
    std::string session_type{"Unknown"};
    std::string country_name;
    std::string circuit_short_name;
    std::string date_start;
    std::string date_end;
};

}  // namespace f1dash::models

