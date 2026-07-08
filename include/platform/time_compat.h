#pragma once

#include <ctime>

// Cross-platform wrappers over the POSIX/MSVC time functions. POSIX has
// gmtime_r / localtime_r / timegm; MSVC has gmtime_s / localtime_s (with the
// arguments reversed) and _mkgmtime. These normalize to one signature.

namespace f1dash::platform {

inline void gmtime_utc(std::time_t t, std::tm& out) {
#ifdef _WIN32
    gmtime_s(&out, &t);
#else
    gmtime_r(&t, &out);
#endif
}

inline void localtime_local(std::time_t t, std::tm& out) {
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
}

inline std::time_t timegm_utc(std::tm& tm) {
#ifdef _WIN32
    return _mkgmtime(&tm);
#else
    return timegm(&tm);
#endif
}

}  // namespace f1dash::platform
