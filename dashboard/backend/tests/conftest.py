from __future__ import annotations

import json
import sqlite3
from pathlib import Path
from typing import Iterator

import pytest
from fastapi.testclient import TestClient

from app.main import app


SCHEMA_SQL = """
PRAGMA journal_mode=WAL;
PRAGMA foreign_keys=ON;

CREATE TABLE IF NOT EXISTS machines (
    id              TEXT PRIMARY KEY,
    name            TEXT NOT NULL,
    type            TEXT NOT NULL,
    location        TEXT NOT NULL DEFAULT '',
    health_state    TEXT NOT NULL DEFAULT 'Offline',
    config_json     TEXT NOT NULL DEFAULT '{}',
    registered_at   INTEGER NOT NULL,
    last_seen_at    INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS sensor_readings (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    machine_id      TEXT NOT NULL,
    timestamp_ms    INTEGER NOT NULL,
    temperature     REAL NOT NULL,
    vibration       REAL NOT NULL,
    pressure        REAL NOT NULL,
    rpm             REAL NOT NULL,
    FOREIGN KEY (machine_id) REFERENCES machines(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_readings_machine_time
    ON sensor_readings(machine_id, timestamp_ms DESC);

CREATE TABLE IF NOT EXISTS alerts (
    id              INTEGER PRIMARY KEY,
    machine_id      TEXT NOT NULL,
    severity        TEXT NOT NULL,
    metric          TEXT NOT NULL,
    message         TEXT NOT NULL,
    triggered_at    INTEGER NOT NULL,
    acknowledged    INTEGER NOT NULL DEFAULT 0,
    acknowledged_at INTEGER NOT NULL DEFAULT 0,
    resolved_at     INTEGER NOT NULL DEFAULT 0,
    FOREIGN KEY (machine_id) REFERENCES machines(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_alerts_active
    ON alerts(resolved_at, triggered_at DESC);
"""


@pytest.fixture()
def sample_db(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    db_file = tmp_path / "orvex_test.db"
    conn = sqlite3.connect(str(db_file))
    conn.executescript(SCHEMA_SQL)

    thresholds = json.dumps(
        {
            "temp_warning": 75.0,
            "temp_critical": 90.0,
            "vibration_warning": 4.5,
            "vibration_critical": 7.0,
            "pressure_warning": 120.0,
            "pressure_critical": 150.0,
            "rpm_min_warning": 500.0,
            "rpm_max_warning": 3000.0,
            "rpm_max_critical": 3500.0,
        }
    )

    conn.execute(
        """
        INSERT INTO machines (id, name, type, location, health_state, config_json, registered_at, last_seen_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?);
        """,
        ("M-1", "Machine 1", "CNC Lathe", "Bay 1", "Normal", thresholds, 1000, 3000),
    )
    conn.execute(
        """
        INSERT INTO machines (id, name, type, location, health_state, config_json, registered_at, last_seen_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?);
        """,
        ("M-3", "Machine 3", "CNC Lathe", "Bay 1", "Critical", "{}", 1000, 3500),
    )

    readings = [
        ("M-1", 1000, 55.0, 1.8, 95.0, 1800.0),
        ("M-1", 2000, 56.5, 1.9, 96.0, 1810.0),
        ("M-1", 3000, 57.2, 2.0, 94.5, 1805.0),
        ("M-3", 2500, 82.0, 2.1, 95.0, 1800.0),
        ("M-3", 3500, 98.4, 2.3, 97.0, 1790.0),
    ]
    conn.executemany(
        """
        INSERT INTO sensor_readings (machine_id, timestamp_ms, temperature, vibration, pressure, rpm)
        VALUES (?, ?, ?, ?, ?, ?);
        """,
        readings,
    )

    conn.execute(
        """
        INSERT INTO alerts (id, machine_id, severity, metric, message, triggered_at, acknowledged, acknowledged_at, resolved_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);
        """,
        (1, "M-3", "Critical", "temperature", "Temperature (98.4) exceeded critical limit (90)", 3500, 0, 0, 0),
    )
    conn.execute(
        """
        INSERT INTO alerts (id, machine_id, severity, metric, message, triggered_at, acknowledged, acknowledged_at, resolved_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);
        """,
        (2, "M-1", "Warning", "temperature", "Resolved warning", 1500, 1, 1600, 2000),
    )
    conn.commit()
    conn.close()

    monkeypatch.setenv("ORVEX_DB", str(db_file))
    return db_file


@pytest.fixture()
def client(sample_db: Path) -> Iterator[TestClient]:
    with TestClient(app) as tc:
        yield tc
