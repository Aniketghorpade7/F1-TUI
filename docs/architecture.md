# Architecture

`f1dash` is structured around a simple unidirectional data flow:

```text
OpenF1 API -> APIClient -> OpenF1Parser -> AppState -> Renderer -> Widgets -> FTXUI
```

## Responsibilities

- `App` owns lifecycle, keyboard handling, network scheduling, and state refreshes.
- `APIClient` owns HTTP requests, timeouts, URL construction, and HTTP error handling.
- `OpenF1Parser` converts endpoint JSON payloads into typed domain models.
- `AppState` provides mutex-protected snapshots for the UI thread.
- `Renderer` composes pure widgets into the final terminal layout.
- Widgets render models only; they never perform IO or mutate shared state.

## Threading

The application uses one terminal UI thread and one `std::jthread` network worker. The worker refreshes OpenF1 data every two seconds and publishes an immutable snapshot into `AppState`.

