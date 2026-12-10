# ORVEX — Industrial Equipment Monitoring & Fault Detection System

**ORVEX** is a Modern C++17 concurrent industrial telemetry simulator, fault-detection engine, and dual-interface monitoring platform featuring both an **FTXUI Terminal Dashboard** and a **Real-Time Web Control Room** (`FastAPI` + `WebSocket` + `React`).

It simulates industrial equipment (`temperature`, `vibration`, `pressure`, `RPM`), ingests telemetry over non-blocking POSIX TCP/UDP sockets, processes readings through a bounded worker thread pool, detects threshold breaches and gradual sensor drift, persists history to SQLite (WAL mode), and streams live updates to operators.

---

## Key Features

- **Concurrent C++17 Engine:** Modular architecture (`core`, `simulation`, `networking`, `processing`, `monitoring`, `storage`, `ui`) with RAII resource management and `std::shared_mutex` / `std::atomic` synchronization.
- **Real-Time Fault & Trend Detection:** Static multi-sensor thresholds, sliding-window trend analysis, severity escalation, alert deduplication, and offline heartbeat watchdogs.
- **POSIX TCP/UDP Ingestion & Simulator:** Non-blocking `poll()` TCP server (4-byte length-prefixed JSON framing), UDP datagram receiver, and standalone `orvex_sim` client.
- **SQLite WAL Persistence:** Dedicated async writer thread batching inserts inside transactions (`forgewatch` / `orvex.db`).
- **Dual Operator Interfaces:**
  - **FTXUI Terminal Dashboard & CLI:** 5-section interactive TUI + CLI query flags (`--list-machines`, `--status`, `--list-alerts`, `--history`, `--ack`).
  - **Real-Time Web Dashboard (`dashboard/`):** Read-only FastAPI + WebSocket bridge streaming live updates to a React + TypeScript + Tailwind + Recharts control room.

---

## Algorithms & Engineering Techniques

| Component | Algorithm / Technique | How It Works |
|---|---|---|
| **Telemetry Generation** (`SensorGenerator`) | **Gaussian Normal Sampling (`std::mt19937` + `std::normal_distribution`)** | Samples each sensor every tick around realistic baselines (`55.0 °C ± 1.5`, `1.8 mm/s ± 0.25`, `95.0 bar ± 2.0`, `1800 RPM ± 30`) and applies `std::clamp` physical guardrails. |
| **Fault Injection** (`FaultInjector`) | **Deterministic Offset / Override Injection** | Applies per-machine fault profiles (`Overheat: +45 °C`, `HighVibration: +6.5 mm/s`, `PressureSurge: +65 bar`, `MotorStall: 120 RPM`) on top of baseline readings. |
| **Threshold Detection** (`FaultDetector`) | **Multi-Metric Classification & Monotonic Escalation** | Evaluates upper limits (`temp`, `vibration`, `pressure`) and two-sided limits (`rpm` high/low stall) in $O(1)$ per reading; escalates overall health via `Critical > Warning > Normal`. |
| **Trend Analysis** (`TrendAnalyzer`) | **Sliding-Window Two-Half Mean Delta** | Maintains a bounded `std::deque` window ($N = 6$) per machine and compares the second-half mean against the first-half mean ($\Delta = \bar{x}_{3..5} - \bar{x}_{0..2}$) to flag gradual temperature (`+5.0 °C`) or vibration (`+1.0 mm/s`) drift before static thresholds breach. |
| **Alert Lifecycle** (`AlertManager`) | **Keyed Deduplication & Auto-Resolution** | Deduplicates active alerts by `(machine_id, metric)`, updates severity/message in place, tracks operator acknowledgement, and resolves automatically when readings return to normal. |
| **Offline Detection** (`HealthMonitor`) | **Periodic Heartbeat Watchdog** | Scans `last_seen_ms` every 1 s; marks machines `Offline` and raises a `Critical` `connectivity` alert if `(now_ms - last_seen_ms) > 5000 ms`. |
| **Pipeline Buffering** (`BoundedQueue<T>`) | **Bounded Producer-Consumer Queue with Backpressure** | Uses `std::mutex` + dual `std::condition_variable`s (`not_empty_`, `not_full_`), supporting blocking `push()` for TCP and non-blocking drop-with-counter `try_push()` for UDP bursts. |
| **Network Framing** (`TcpServer`, `UdpReceiver`) | **Non-Blocking `poll()` Multiplexing + Length-Prefixed Framing** | Handles partial/coalesced TCP reads using per-client buffers and 4-byte big-endian (`htonl`/`ntohl`) length prefixes (64 KB frame cap), draining `POLLIN` before `POLLHUP`. |
| **Storage Batching** (`PersistenceManager`) | **Single-Writer Batched Transactions (SQLite WAL)** | Commits queued machines, readings, and alerts in `BEGIN ... COMMIT` batches (up to 250 rows or 200 ms) using `PRAGMA journal_mode=WAL` and `PRAGMA synchronous=NORMAL`. |
| **Web Streaming** (`dashboard/backend`) | **Shared Cursor-Based Delta Polling** | Single 500 ms read-only SQLite poller (`file:...?mode=ro`) pushes initial `snapshot` then only `id > last_reading_id` readings and changed machine/alert diffs over WebSocket (`/ws`). |

---

## Tech Stack

- **Core Engine:** C++17, GCC/G++, CMake, Linux POSIX Sockets (`poll`), STL Concurrency (`thread`, `mutex`, `shared_mutex`, `condition_variable`, `atomic`)
- **C++ Libraries (Free & Open Source):** `nlohmann/json`, `SQLite3`, `spdlog`, `FTXUI`, `GoogleTest`
- **Web Dashboard (`dashboard/`):** Python, FastAPI, Uvicorn, Pydantic, pytest, React 18, TypeScript, Vite, Tailwind CSS, Recharts, TanStack Query
- **Diagnostics & CI:** AddressSanitizer + UndefinedBehaviorSanitizer (`ORVEX_ENABLE_ASAN`), ThreadSanitizer (`ORVEX_ENABLE_TSAN`), GitHub Actions

---

## System Architecture

```mermaid
flowchart LR
    SIM["orvex_sim (TCP + UDP Clients)"] -->|"TCP :9000 (Register / Control)"| TCP["TcpServer (poll)"]
    SIM -->|"UDP :9001 (Telemetry JSON)"| UDP["UdpReceiver (poll)"]

    TCP -->|"Register"| REG["Core::MachineRegistry"]
    TCP -->|"TelemetryEvent"| QUEUE["Processing::BoundedQueue"]
    UDP -->|"try_submit (Backpressure)"| QUEUE

    QUEUE -->|"Pop"| WORKERS["ProcessingEngine (Worker Pool)"]
    WORKERS -->|"evaluate + trends"| MON["Monitoring::HealthMonitor"]
    MON -->|"FaultDetector + TrendAnalyzer"| ALERTS["Monitoring::AlertManager"]
    MON -->|"Update Health"| REG

    WORKERS -->|"Async Enqueue"| DBQ["Storage::PersistenceManager"]
    ALERTS -->|"on_change"| DBQ
    DBQ -->|"Batched TX (WAL)"| SQLITE[("orvex.db (SQLite)")]

    REG -.->|"Immutable Snapshots"| TUI["FTXUI Terminal Dashboard"]
    ALERTS -.->|"Immutable Snapshots"| TUI
    SQLITE -->|"Read-Only Poll (500ms)"| API["FastAPI + WebSocket (:8000)"]
    API -->|"REST + /ws"| WEB["React Web Control Room (:5173)"]
```

---

## Build & Run (Ubuntu / WSL2)

### 1. Build the C++ Engine
```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config sqlite3 libsqlite3-dev gdb

cmake -S . -B ~/orvex-build -DCMAKE_BUILD_TYPE=Release
cmake --build ~/orvex-build -j4
```

### 2. Run the Terminal Dashboard (Built-in Simulator + FTXUI)
```bash
~/orvex-build/orvex --simulate 6 --fault M-3:overheat
```
**TUI Controls:** `1`–`4` or `Tab` (switch view) · `Up`/`Down` (select) · `a` (acknowledge alert) · `f` (cycle fault injection) · `q` (quit)

### 3. Run Separate Server + Simulator Processes (TCP + UDP)
Terminal 1:
```bash
~/orvex-build/orvex
```
Terminal 2:
```bash
~/orvex-build/orvex_sim --machines 5 --interval-ms 250 --fault M-3:overheat
```

### 4. Run the Real-Time Web Dashboard (`dashboard/`)
See [dashboard/README.md](dashboard/README.md) for full setup, API reference, and Docker instructions.
```bash
./dashboard/scripts/demo.sh
```
Then open **http://localhost:5173** in your browser.

### 5. CLI Query Commands
```bash
~/orvex-build/orvex --list-machines
~/orvex-build/orvex --status M-3
~/orvex-build/orvex --list-alerts --active
~/orvex-build/orvex --history M-3 --limit 10
~/orvex-build/orvex --ack 1
```

---

## Testing, Sanitizers & Benchmarks

```bash
# C++ Unit & Integration Tests (16/16)
ctest --test-dir ~/orvex-build --output-on-failure

# 50,000-Event Multi-Producer Benchmark
~/orvex-build/orvex_bench

# ASan + UBSan
cmake -S . -B ~/orvex-asan -DORVEX_ENABLE_ASAN=ON
cmake --build ~/orvex-asan -j4 --target orvex_tests
ctest --test-dir ~/orvex-asan --output-on-failure

# Web Dashboard Tests & Build
cd dashboard/backend && python -m pytest -v
cd ../frontend && npm run lint && npm run build
```

**Measured Release Benchmark (5-run median, 8 producers, 4 workers, AMD Ryzen 5 3500U / Ubuntu 26.04 WSL2):**
- **Pipeline Throughput:** `104,910 events/sec` (0 dropped out of 50,000)
- **SQLite Persistence Throughput:** `98,199 rows/sec`

---

## Documentation

- [Architecture, Thread Model & SQLite Schema](docs/architecture.md)
- [Benchmark Methodology & Results](docs/benchmarks.md)
- [Web Dashboard Guide & API Reference](dashboard/README.md)

---

## Screenshots

### Real-Time Web Control Room (`dashboard/`)
| Overview | Machine Monitor |
|---|---|
| ![ORVEX Web Overview](docs/screenshots/web_overview.png) | ![ORVEX Machine Monitor](docs/screenshots/web_machines.png) |

![ORVEX Machine Details](docs/screenshots/web_machine_details.jpg)

### C++17 FTXUI Terminal Dashboard & Verification
| TUI Machine Monitor | TUI System Performance |
|---|---|
| ![ORVEX TUI Monitor](docs/screenshots/tui_monitor.png) | ![ORVEX TUI Performance](docs/screenshots/tui_performance.png) |

![ORVEX Benchmark and ASan Tests](docs/screenshots/benchmarks_and_tests.jpg)

