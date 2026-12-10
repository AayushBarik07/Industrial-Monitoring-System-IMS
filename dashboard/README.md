# ORVEX Real-Time Web Dashboard

A real-time web control room for **ORVEX**, built around the existing C++17 engine without modifying any C++ code.

## Architecture

```mermaid
flowchart LR
    CPP["ORVEX C++ Engine (orvex --headless)"] -->|"WAL writes"| DB[("orvex.db (SQLite WAL)")]
    DB -->|"Read-only poll (500ms)"| API["FastAPI Bridge (:8000)"]
    API -->|"POST /api/alerts/{id}/ack"| DB
    API -->|"REST + WebSocket /ws"| UI["React + Vite + Tailwind (:5173)"]
```

## Prerequisites

- **ORVEX C++ binaries** built at `~/orvex-build/orvex` (and optionally `~/orvex-build/orvex_sim`)
- **Python 3.11+** (`pip install -r dashboard/backend/requirements.txt`)
- **Node.js 20+** and **npm** (`npm install` in `dashboard/frontend`)

## Quick Start (Ubuntu / WSL2)

1. **Install dependencies (once):**
   ```bash
   cd dashboard/backend && pip install -r requirements.txt
   cd ../frontend && npm install
   ```

2. **Run the full demo (C++ engine + FastAPI bridge + React UI):**
   ```bash
   chmod +x dashboard/scripts/demo.sh
   ./dashboard/scripts/demo.sh
   ```
   Open **http://localhost:5173** in your browser.

3. **Or run each piece manually:**
   - Terminal 1 (C++ Engine):
     ```bash
     ~/orvex-build/orvex --simulate 6 --headless --fault M-3:overheat --db orvex.db
     ```
   - Terminal 2 (FastAPI Bridge):
     ```bash
     cd dashboard/backend
     ORVEX_DB=../../orvex.db uvicorn app.main:app --host 0.0.0.0 --port 8000
     ```
   - Terminal 3 (React Frontend):
     ```bash
     cd dashboard/frontend
     npm run dev
     ```

## Environment Variables

| Variable | Default | Description |
|---|---|---|
| `ORVEX_DB` | `../../orvex.db` | Path to the SQLite database written by `orvex`. |
| `ENABLE_SIM_CONTROL` | `0` | Set to `1` to enable `/api/sim/*` subprocess controls. |
| `ORVEX_SIM_BIN` | `orvex_sim` | Path to `orvex_sim` binary (used when `ENABLE_SIM_CONTROL=1`). |

## REST & WebSocket API

- `GET /api/health` — Bridge & SQLite connectivity status
- `GET /api/machines` — All machines with latest reading & thresholds
- `GET /api/machines/{id}` — Single machine detail
- `GET /api/machines/{id}/history?limit=200&since_ms=` — Historical readings (oldest-first)
- `GET /api/alerts?active=true|false&limit=100` — Alerts list
- `POST /api/alerts/{id}/ack` — Acknowledge an alert in SQLite
- `GET /api/stats` — Fleet counts, active alerts by severity, total readings, readings/sec
- `WS /ws` — Sends initial `snapshot`, then incremental `readings`, `machines`, `alerts`, and `stats` updates every 500 ms

## Known Limitations

1. **Alert Acknowledgement:** `POST /api/alerts/{id}/ack` writes `acknowledged=1` directly to SQLite. Because the running C++ `AlertManager` maintains its own in-memory `alerts_` vector, a subsequent upsert of that same active alert from C++ may overwrite the DB-side `acknowledged` flag. *(Candidate for a future C++ enhancement: reading ack state back from SQLite or exposing a control command.)*
2. **Fault Injection:** When `ENABLE_SIM_CONTROL=1`, changing faults restarts the `orvex_sim` subprocess because `orvex` does not support runtime fault-injection commands over TCP/UDP.
3. **Polling Latency:** The bridge polls SQLite every 500 ms (2 Hz), so UI updates have ~0.5 s latency behind C++ SQLite commits.

## Screenshots

![ORVEX Web Overview](../docs/screenshots/web_overview.png)
![ORVEX Machine Monitor](../docs/screenshots/web_machines.png)
![ORVEX Machine Details](../docs/screenshots/web_machine_details.jpg)
