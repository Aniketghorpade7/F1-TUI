# F1 Terminal Dashboard

A production-style Formula 1 terminal dashboard built with Modern C++20, FTXUI, libcurl, nlohmann/json, and fmt.

`f1dash` renders a btop-inspired live timing view backed by the OpenF1 API. It keeps network IO, parsing, shared state, and terminal rendering separated so the UI stays responsive while data refreshes in the background.

![Screenshot placeholder](assets/screenshot-placeholder.svg)

## Features

- Live leaderboard refreshed every 2 seconds
- Driver position, team, gap, last lap, best lap, and tyre compound
- Weather panel with air temperature, track temperature, humidity, wind, rain, and pressure
- Driver comparison panel with lap delta and sector breakdowns
- Session information panel
- Keyboard controls for quitting, refreshing, focus switching, and driver selection
- One UI thread and one network thread using `std::jthread`
- Mutex-protected app state snapshots
- Robust handling for HTTP failures, timeouts, JSON parsing errors, and empty responses

## Architecture

```mermaid
flowchart TD
    Main["main()"] --> App["App"]
    App --> Client["APIClient"]
    Client --> OpenF1["OpenF1 API"]
    App --> Parser["OpenF1Parser"]
    Parser --> State["AppState"]
    App --> Renderer["Renderer"]
    State --> Renderer
    Renderer --> Widgets["Pure FTXUI Widgets"]
    Widgets --> FTXUI["FTXUI"]
```

Data flows one way:

```text
OpenF1 API -> APIClient -> OpenF1Parser -> AppState -> Widgets -> Renderer -> FTXUI
```

Widgets do not perform network requests. They only render immutable snapshots provided by `AppState`.

## Dependencies

Install these packages on Linux:

- CMake 3.20+
- g++ with C++20 support
- FTXUI
- libcurl
- nlohmann/json
- fmt

### Ubuntu

```bash
sudo apt update
sudo apt install build-essential cmake libcurl4-openssl-dev nlohmann-json3-dev libfmt-dev
```

FTXUI may need to be installed from source or through vcpkg/Conan depending on your Ubuntu release.

### Arch Linux

```bash
sudo pacman -S --needed base-devel cmake curl nlohmann-json fmt ftxui
```

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/f1dash
```

## Keyboard

| Key | Action |
| --- | --- |
| `Q` | Quit |
| `R` | Refresh now |
| `TAB` | Switch focused panel |
| `UP/DOWN` | Change selected driver |

## Project Layout

```text
F1-Dashboard/
├── include/
│   ├── app/
│   ├── api/
│   ├── core/
│   ├── models/
│   ├── parser/
│   └── ui/widgets/
├── src/
│   ├── app/
│   ├── api/
│   ├── core/
│   ├── models/
│   ├── parser/
│   └── ui/widgets/
├── assets/
├── docs/
├── CMakeLists.txt
└── README.md
```

## Roadmap

- Add configurable driver pair selection
- Add qualifying and race mode presets
- Persist user preferences in a config file
- Add car telemetry widgets for throttle, brake, speed, RPM, and DRS
- Add tests for parser edge cases and API error handling
- Package with vcpkg and Conan presets

## Future Improvements

- Offline demo mode with recorded OpenF1 snapshots
- Replay controls for historical sessions
- Prometheus-style metrics export for long-running displays
- Theme files for custom terminal palettes
- CI builds for Ubuntu and Arch containers

