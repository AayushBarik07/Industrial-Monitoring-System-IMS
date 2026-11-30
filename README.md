# ORVEX — Industrial Equipment Monitoring & Fault Detection System

**ORVEX** is a Modern C++17 concurrent industrial telemetry simulator, fault-detection engine, and interactive terminal dashboard. It simulates industrial equipment (temperature, vibration, pressure, RPM), ingests telemetry over POSIX TCP/UDP sockets, processes readings through a bounded worker pool, detects threshold breaches and gradual trends, persists history to SQLite, and renders a live FTXUI terminal dashboard.

## Features

- **Core Domain & Thread-Safe Registry:** `Machine`, `SensorData`, `HealthState` (`Normal`, `Warning`, `Critical`, `Offline`), and `MachineRegistry` protected by `std::shared_mutex`.
- **Fault Detection & Trend Analysis:** Static multi-sensor thresholds (`FaultDetector`), sliding-window slope/trend detection (`TrendAnalyzer`), deduplicated `AlertManager`, and `FaultInjector` (`Overheat`, `HighVibration`, `PressureSurge`, `MotorStall`).
- **Concurrent Pipeline:** `BoundedQueue<T>` with backpressure and `ProcessingEngine` worker thread pool tracking atomic throughput and latency metrics.
- **POSIX Networking:** Non-blocking `poll()`-based `TcpServer` (4-byte length-prefixed JSON framing) and `UdpReceiver` for high-frequency datagrams, plus standalone `forgewatch_sim`.
- **SQLite Persistence:** WAL-mode `Database` and dedicated async `PersistenceManager` batching writes inside transactions.
- **FTXUI Terminal Dashboard & CLI:** 5-section interactive TUI (System Overview, Machine Monitor, Alerts, Machine Details + SQLite history, System Performance) and CLI query flags.

## Tech Stack

- **Language & Build:** C++17, GCC/G++, CMake
- **Networking & Concurrency:** Linux POSIX Sockets (`poll`), `std::thread`, `std::mutex`, `std::shared_mutex`, `std::condition_variable`, `std::atomic`
- **Libraries (Free & Open Source):** `nlohmann/json`, `SQLite3`, `spdlog`, `FTXUI`, `GoogleTest`

## Build & Run (Ubuntu / WSL2)

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config sqlite3 libsqlite3-dev gdb

cmake -S . -B ~/forgewatch-build -DCMAKE_BUILD_TYPE=Release
cmake --build ~/forgewatch-build -j4
```

### Quick Single-Command Demo (Built-in Simulator + TUI)

```bash
~/forgewatch-build/forgewatch --simulate 6 --fault M-3:overheat
```

**TUI Controls:** `1`–`4` or `Tab` (switch view) · `Up`/`Down` (select) · `a` (acknowledge alert) · `f` (cycle fault injection) · `q` (quit)

### Separate Server + Simulator Processes (TCP + UDP)

Terminal 1:
```bash
~/forgewatch-build/forgewatch
```
Terminal 2:
```bash
~/forgewatch-build/forgewatch_sim --machines 5 --interval-ms 250 --fault M-3:overheat
```

### CLI Query Commands

```bash
~/forgewatch-build/forgewatch --list-machines
~/forgewatch-build/forgewatch --status M-3
~/forgewatch-build/forgewatch --list-alerts --active
~/forgewatch-build/forgewatch --history M-3 --limit 10
~/forgewatch-build/forgewatch --ack 1
```

## Testing & Sanitizers

```bash
ctest --test-dir ~/forgewatch-build --output-on-failure
~/forgewatch-build/forgewatch_bench

# ASan + UBSan
cmake -S . -B ~/forgewatch-asan -DFORGEWATCH_ENABLE_ASAN=ON
cmake --build ~/forgewatch-asan -j4 --target forgewatch_tests
ctest --test-dir ~/forgewatch-asan --output-on-failure
```

## Architecture & Benchmarks

- [Architecture & Schema](docs/architecture.md)
- [Benchmark Guide](docs/benchmarks.md)

---

## Resume-Ready Project Description

> **ForgeWatch — Industrial Equipment Monitoring & Fault Detection System (C++17, POSIX Sockets, SQLite, FTXUI)**
> - Architected a modular C++17 telemetry ingestion and fault-detection platform using non-blocking `poll()` POSIX TCP/UDP servers, a thread-safe `BoundedQueue` with backpressure, and a multi-threaded worker pool.
> - Implemented threshold and sliding-window trend analysis (`FaultDetector`, `TrendAnalyzer`) with deduplicated alert lifecycle management (`AlertManager`) and offline heartbeat watchdogs.
> - Built an async batched SQLite persistence layer (WAL mode) and a 5-panel interactive FTXUI terminal dashboard rendering immutable state snapshots without blocking network or worker threads.
> - Verified correctness and concurrency safety with GoogleTest unit/integration suites, AddressSanitizer/UBSan, GitHub Actions CI, and a 50,000-event multi-producer benchmark.
