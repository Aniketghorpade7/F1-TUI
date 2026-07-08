#pragma once

namespace f1dash::core {

// User preferences persisted to $XDG_CONFIG_HOME/f1dash/config.json (or
// ~/.config/f1dash/config.json). Only fields the options menu edits live here.
struct Config {
    int refresh_interval_seconds{2};  // hot-path cadence base; clamped to [1,10]
};

// Read the config; returns defaults if the file is missing or malformed.
[[nodiscard]] Config load_config();

// Write the config atomically (temp file + rename). Best-effort: failures are
// swallowed so a read-only home never breaks the app.
void save_config(const Config& config);

}  // namespace f1dash::core
