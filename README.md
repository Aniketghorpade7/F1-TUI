# f1dash — Formula 1 Terminal Dashboard

A btop-inspired, fully interactive Formula 1 timing dashboard for the terminal, built in modern C++20. It renders live timing, analytics, and championship standings from the free [OpenF1 API](https://openf1.org), keeping network I/O, parsing, shared state, and rendering cleanly separated so the UI stays responsive while data refreshes in the background.

![screenshot placeholder](assets/screenshot-placeholder.svg)

## Features

- **Live Timing** — broadcast-style leaderboard with team colours, official tyre-compound colours, position-change arrows (vs. race start), and purple/green lap times; a weather panel, a driver comparison panel, and session info.
- **Analytics** — scrollable lap history and pit-stop log, plus a circuit map that sizes itself to the terminal and shows live car positions as team-coloured dots during a running session.
- **Standings** — real driver and constructor championship tables, aggregated from the season's race and sprint results, with an automatic fallback to the free [Jolpica](https://jolpi.ca) API so the tab keeps working even when OpenF1 locks anonymous access during a live session.
- **Two-level session selector** — pick a Grand Prix weekend, then any session (practice, qualifying, sprint, race), across recent seasons.
- **Fully interactive** — click tabs, rows, and footer buttons; scroll with the mouse wheel or `PgUp`/`PgDn`; hover highlights; a help overlay; and an options menu (refresh rate, panel visibility, column toggles) persisted to a config file.
- **Honest status** — a `LIVE` / `HISTORICAL` / `SYNCING` badge and a connection-loss banner when the network drops.
- **Rate-limit friendly** — a budget-aware fetch scheduler keeps requests within OpenF1's free tier (3 req/s, 30 req/min) structurally, so the app is a well-behaved API citizen.

## Stack / libraries

| Library | Role | How it's obtained |
| --- | --- | --- |
| [FTXUI](https://github.com/ArthurSonzogni/FTXUI) `v5.0.0` | Terminal UI (components, layout, canvas, mouse) | Fetched automatically at configure time via CMake `FetchContent` |
| [libcurl](https://curl.se/libcurl/) | HTTP client for the OpenF1 REST API | System package |
| [nlohmann/json](https://github.com/nlohmann/json) | JSON parsing | System package |
| [{fmt}](https://github.com/fmtlib/fmt) | String formatting | System package |

Also required: CMake ≥ 3.20 and a C++20 compiler (GCC 10+, Clang 12+, or AppleClang).

## Platform support

The code is portable C++20. Platform differences (POSIX `gmtime_r`/`timegm` vs. MSVC `gmtime_s`/`_mkgmtime`, and `$HOME`/`$XDG_CONFIG_HOME` vs. `%APPDATA%`) are handled behind `include/platform/time_compat.h` and a small `#ifdef` in the config path, so all major desktop platforms build from the same source.

| Platform | Status | Notes |
| --- | --- | --- |
| **Linux** | ✅ Supported (primary target) | Builds and runs directly; all dependencies are in the standard repos. |
| **macOS** | ✅ Supported | Install the dependencies with Homebrew and build with AppleClang/Clang. |
| **Windows (native MSVC)** | ✅ Supported | Build with Visual Studio / MSVC; get the dependencies from vcpkg (see below). Config is stored under `%APPDATA%\f1dash`. |
| **Windows (WSL / MSYS2 / MinGW)** | ✅ Supported | Under WSL it behaves exactly like Linux; MSYS2/MinGW work with their MinGW GCC toolchain. |

Any terminal with mouse support (kitty, alacritty, gnome-terminal, iTerm2, Windows Terminal, tmux with `mouse on`) gets the full clickable/scroll experience; keyboard-only terminals still work.

## Prerequisites

### Arch Linux
```bash
sudo pacman -S --needed base-devel cmake curl nlohmann-json fmt
```

### Ubuntu / Debian
```bash
sudo apt update
sudo apt install build-essential cmake libcurl4-openssl-dev nlohmann-json3-dev libfmt-dev
```

### macOS (Homebrew)
```bash
brew install cmake curl nlohmann-json fmt
```

### Windows (native MSVC, via [vcpkg](https://vcpkg.io))
Install Visual Studio 2022 (with the "Desktop development with C++" workload) and vcpkg, then:
```powershell
vcpkg install curl fmt nlohmann-json
```

### Windows (MSYS2 / MinGW)
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake \
                   mingw-w64-ucrt-x86_64-curl mingw-w64-ucrt-x86_64-fmt \
                   mingw-w64-ucrt-x86_64-nlohmann-json
```

(FTXUI is downloaded automatically during the CMake configure step — no manual install needed on any platform.)

## Build & run

### Linux / macOS / WSL / MSYS2
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/f1dash
```

### Windows (native MSVC)
Point CMake at the vcpkg toolchain, then build and run the Release binary:
```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
.\build\Release\f1dash.exe
```
Use [Windows Terminal](https://aka.ms/terminal) (not the legacy console) for colours and mouse support.

The binary needs network access to `api.openf1.org`. Build options:

- `-DF1DASH_WARNINGS_AS_ERRORS=ON` — promote warnings to errors (`-Wall -Wextra -Wpedantic`, or `/W4` on MSVC, are always on).

## Controls

| Key | Action | | Mouse | Action |
| --- | --- | --- | --- | --- |
| `1` `2` `3` | Switch tab | | Click tab | Switch tab |
| `Tab` | Cycle panel focus | | Click row | Select driver |
| `↑` `↓` | Move selection | | Wheel | Scroll a list |
| `PgUp` `PgDn` | Page a list | | Click footer | Run that action |
| `s` | Session selector | | Hover | Highlight |
| `o` | Options menu | | | |
| `h` / `?` | Help overlay | | | |
| `r` | Refresh now | | | |
| `Esc` | Close dialog / step back | | | |
| `q` | Quit | | | |

## Configuration

User preferences (refresh interval, panel visibility, leaderboard column toggles) are edited from the in-app options menu (`o`) and persisted to:

```
$XDG_CONFIG_HOME/f1dash/config.json      # or ~/.config/f1dash/config.json
```

A missing or malformed file falls back to defaults silently.

### Debug / test environment variables

| Variable | Effect |
| --- | --- |
| `F1DASH_REQUEST_LOG=/path` | Log every request (`epoch_ms endpoint`) for rate-budget verification |
| `F1DASH_API_BASE=http://host:port` | Override the OpenF1 base URL (e.g. point at an unreachable host to exercise the connection-loss banner) |
| `F1DASH_SESSION=<key>` | Start on a specific session key instead of the latest |

## Project structure

```text
F1-TUI/
├── include/ / src/          # headers mirror sources; includes are rooted at include/
│   ├── api/                 # ApiClient — libcurl wrapper
│   ├── app/                 # App — threading, the budget-aware fetch scheduler
│   ├── core/                # AppState (shared snapshot), config, derived (pure UI-thread helpers)
│   ├── models/              # plain data structs (Driver, Lap, Session, Meeting, Standings, …)
│   ├── parser/              # OpenF1Parser — pure JSON → domain models
│   ├── platform/            # time_compat.h — POSIX/MSVC time-function shims
│   └── ui/
│       ├── components/      # interactive FTXUI components (main, tab bar, leaderboard,
│       │                    #   analytics, standings, session selector, options, footer)
│       ├── widgets/         # pure render-only widgets (header, weather, comparison)
│       ├── theme.*          # shared team/tyre colour scheme
│       ├── keymap.*         # single source of truth for key bindings
│       └── help_overlay.*   # help modal
├── docs/architecture.md
├── assets/
├── CMakeLists.txt
└── README.md
```

## Architecture

Strict one-way data flow across two threads:

```text
OpenF1 API → ApiClient → OpenF1Parser → AppState → MainComponent → Components/Widgets → FTXUI
```

The FTXUI event loop runs on the main thread; a single background worker fetches on a per-endpoint schedule and publishes an immutable `AppSnapshot` into the mutex-guarded `AppState`. The UI reads a fresh copy each frame and never performs I/O. See [`docs/architecture.md`](docs/architecture.md) and `CLAUDE.md` for the deeper design notes.
