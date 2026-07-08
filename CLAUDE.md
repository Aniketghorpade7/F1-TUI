# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

`f1dash` is a btop-inspired Formula 1 terminal dashboard (C++20) that renders live timing from the [OpenF1 API](https://api.openf1.org/v1). Stack: FTXUI (terminal UI), libcurl (HTTP), nlohmann/json (parsing), fmt (formatting).

## Build & run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/f1dash                    # requires network access to api.openf1.org
```

- FTXUI is fetched at configure time via `FetchContent` (pinned to `v5.0.0`); CURL, fmt, and nlohmann_json must be installed system-wide (see README for apt/pacman packages).
- `-DF1DASH_WARNINGS_AS_ERRORS=ON` promotes warnings to errors. The build always compiles with `-Wall -Wextra -Wpedantic`.
- There is **no test or lint infrastructure** despite the README roadmap mentioning tests. Verify changes by building and running the binary.

## Architecture

Strict unidirectional data flow across two threads:

```
OpenF1 API → ApiClient → OpenF1Parser → AppState → MainComponent → Components/Widgets → FTXUI
```

Everything lives under namespace `f1dash::` with sub-namespaces `app`, `api`, `core`, `models`, `parser`, `ui`, `ui::widgets`. Headers are in `include/`, sources mirror them in `src/`; includes are rooted at `include/` (e.g. `#include "app/app.h"`).

**Threading model** (`src/app/app.cpp`) — this is the crux of the design:
- The FTXUI `ScreenInteractive` event loop runs on the **main thread**.
- A single `std::jthread` network worker runs `network_loop()` repeatedly. It only actually fetches when the `refresh_requested_` atomic is set, refreshing every `k_refresh_interval` (2s) or immediately on demand. After each pass it calls `screen.PostEvent(Event::Custom)` to wake the UI.
- `core::AppState` is the **single source of shared truth**: one mutex-protected `AppSnapshot` of pure data. The network thread publishes via `replace()`; the UI thread reads a copy via `snapshot()` once per frame (in `MainComponent::Render()`).
- The only other cross-thread state is `refresh_requested_` (atomic) and `selected_session_key_` (mutex-guarded string, written by the UI via the `select_session` callback, read by `refresh_once()`).
- **Transient UI state never crosses threads and never enters the snapshot**: current tab, panel focus, driver selection, scroll offsets, and open dialogs live inside the `ui` components. Derived views (comparison panel, selected driver's laps) are computed on the UI thread per frame via the pure functions in `core/derived.h` — do not reintroduce UI fields into `AppSnapshot` or mutate the snapshot from the UI thread.

**Layer responsibilities:**
- `api::ApiClient` — libcurl wrapper. One easy handle per `get()` call; RAII `CurlRuntime` owns global init/cleanup. Throws `std::runtime_error` on network failure, non-2xx status, or empty body. Query values are URL-encoded via `curl_easy_escape`.
- `parser::OpenF1Parser` — pure JSON→domain-model transformation, no IO. `parse_snapshot()` takes **7 raw endpoint bodies** (drivers, positions, weather, sessions, laps, intervals, stints) and merges them into an `AppSnapshot`, keying everything by `driver_number` into a `std::map`. Helpers `optional_number`/`optional_string` tolerate nulls, missing keys, and numeric-string values (OpenF1 sends both). Separate methods parse pit stops, track location coordinates, and the historical session list.
- `ui::MainComponent` (`src/ui/components/main_component.cpp`) — the composition root: an `ftxui::ComponentBase` that owns all transient UI state, refreshes its snapshot copy at the start of every `Render()`, owns the three-tab switch (0 Live Timing, 1 Analytics, 2 Standings), handles global keys in `OnEvent()`, and routes remaining events to the interactive children. It talks back to `App` only through the `Callbacks` struct (quit / refresh_now / select_session).
- Interactive panels are `ftxui::ComponentBase` subclasses in `ui/components/` (`TabBarComponent`, `LeaderboardComponent`, `SessionSelectorComponent`). They own their scroll/hover state and implement mouse support via `reflect(box)` hit-testing in `Render()` + `Box::Contain` checks in `OnEvent()`.
- Render-only panels stay as **pure widgets** (`ui::widgets::*`) — they take model structs and return `ftxui::Element`, never doing IO or holding state.

**`AppSnapshot`** (`include/core/app_state.h`) is the pure-data DTO published by the network thread: leaderboard, laps, weather, session, standings, pit stops, track coordinates, historical sessions, error/loading flags. No UI state.

## Things to know before editing

- **Standings are mostly stubbed.** In `refresh_once()` (`src/app/app.cpp`), constructor standings are *always* hardcoded, and driver standings only come from the API when a specific historical session is selected (not `"latest"`); otherwise a hardcoded fallback list is used. Treat these as placeholder data, not live results.
- **Session selection:** `selected_session_key_` defaults to `"latest"`. Track-map coordinates and pit-stop data are only re-fetched when the session key changes (guarded by `loaded_location_session_key_`), since they're expensive and static per session.
- **Adding a panel** requires three coordinated changes: create it under `include/ui/widgets/<name>/` (render-only) or `include/ui/components/` (interactive, subclass `ftxui::ComponentBase`) plus the mirrored `src/` file, add the `.cpp` to the `add_executable` list in `CMakeLists.txt`, and wire it into `ui::MainComponent` (member + `Render()` composition + event routing in `OnEvent()` if interactive).
- **Input handling** starts in `MainComponent::OnEvent()`: `q` quit, `r` refresh now, `s` toggle session selector, `Esc` close dialog, `1/2/3` switch tabs, `Tab` cycle panel focus. It then routes mouse events to the interactive components (which hit-test their reflected boxes) and keyboard events to the focused panel — the leaderboard handles arrows (selection), PgUp/PgDn and mouse wheel (scrolling), and click-to-select.
- **Running the binary on this machine**: miniconda's `LD_LIBRARY_PATH` shadows the system `libstdc++` and breaks the freshly built binary; launch with `LD_LIBRARY_PATH=/usr/lib ./build/f1dash` if you hit `GLIBCXX_... not found`.
