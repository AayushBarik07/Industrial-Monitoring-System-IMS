# ORVEX Architecture

## 1. System Architecture

```mermaid
flowchart LR
    SIM["forgewatch_sim (TCP + UDP Clients)"] -->|"TCP :9000 (Register / Control)"| TCP["TcpServer (poll)"]
    SIM -->|"UDP :9001 (Telemetry JSON)"| UDP["UdpReceiver (poll)"]

    TCP -->|"Register"| REG["Core::MachineRegistry"]
    TCP -->|"TelemetryEvent"| QUEUE["Processing::BoundedQueue"]
    UDP -->|"try_submit (Backpressure)"| QUEUE

    QUEUE -->|"Pop"| WORKERS["Worker ThreadPool (N threads)"]
    WORKERS -->|"evaluate + trends"| MON["Monitoring::HealthMonitor"]
    MON -->|"Update State"| REG
    MON -->|"Deduplicated Alerts"| ALERTS["Monitoring::AlertManager"]

    WORKERS -->|"Async Enqueue"| DBQ["Storage::PersistenceManager (1 Writer Thread)"]
    ALERTS -->|"on_change"| DBQ
    DBQ -->|"Batched Transactions (WAL)"| SQLITE[("SQLite: forgewatch.db")]

    REG -.->|"Immutable Snapshots"| TUI["UI::Dashboard (FTXUI)"]
    ALERTS -.->|"Immutable Snapshots"| TUI
    WORKERS -.->|"Atomic Metrics"| TUI
    SQLITE -.->|"Recent History Queries"| TUI
```

## 2. Thread Model

| Thread | Count | Responsibility | Synchronization |
|---|---|---|---|
| **Main / TUI** | 1 | CLI dispatch, FTXUI event loop, signal handling | Reads immutable `DashboardSnapshot` |
| **TUI Refresher** | 1 | Posts `ftxui::Event::Custom` every 500ms | Atomic stop flag |
| **TCP I/O** | 1 | Non-blocking `poll()` accept & 4-byte framed reads | `MachineRegistry` `shared_mutex` |
| **UDP Receiver** | 1 | Non-blocking `poll()` + `recvfrom()` datagrams | `BoundedQueue::try_push()` |
| **Processing Workers** | `N` (default 4) | Runs `FaultDetector`, `TrendAnalyzer`, `AlertManager` | `BoundedQueue` + `shared_mutex` |
| **Watchdog** | 1 | Marks stale machines `Offline` after 5s timeout | `MachineRegistry::mark_offline_if_stale` |
| **Storage Writer** | 1 | Batches machine, reading, and alert writes in SQLite TXs | `queue_mutex_` + `db_.mutex()` |

## 3. SQLite Schema (`forgewatch.db`)

- **`machines`**: `id (PK)`, `name`, `type`, `location`, `health_state`, `config_json`, `registered_at`, `last_seen_at`
- **`sensor_readings`**: `id (PK)`, `machine_id (FK)`, `timestamp_ms`, `temperature`, `vibration`, `pressure`, `rpm` + index `(machine_id, timestamp_ms DESC)`
- **`alerts`**: `id (PK)`, `machine_id (FK)`, `severity`, `metric`, `message`, `triggered_at`, `acknowledged`, `acknowledged_at`, `resolved_at` + index `(resolved_at, triggered_at DESC)`
