from __future__ import annotations

import sqlite3
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from app.main import app
from app.models import SensorReading
from app.ws import TelemetryHub


def test_health_ok(client: TestClient) -> None:
    res = client.get("/api/health")
    assert res.status_code == 200
    body = res.json()
    assert body["status"] == "ok"
    assert body["db_exists"] is True
    assert body["db_connected"] is True


def test_missing_db_graceful(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("ORVEX_DB", str(tmp_path / "does_not_exist.db"))
    with TestClient(app) as tc:
        assert tc.get("/api/machines").json() == []
        assert tc.get("/api/alerts").json() == []
        stats = tc.get("/api/stats").json()
        assert stats["total_machines"] == 0
        assert stats["total_readings"] == 0
        health = tc.get("/api/health").json()
        assert health["status"] == "degraded"
        assert health["db_exists"] is False


def test_list_machines_and_detail(client: TestClient) -> None:
    res = client.get("/api/machines")
    assert res.status_code == 200
    machines = res.json()
    assert len(machines) == 2

    m1 = next(m for m in machines if m["id"] == "M-1")
    assert m1["health_state"] == "Normal"
    assert m1["latest_reading"]["temperature"] == pytest.approx(57.2)
    assert m1["thresholds"]["temp_critical"] == pytest.approx(90.0)

    detail = client.get("/api/machines/M-3")
    assert detail.status_code == 200
    assert detail.json()["health_state"] == "Critical"

    missing = client.get("/api/machines/M-999")
    assert missing.status_code == 404


def test_machine_history_oldest_first_and_since(client: TestClient) -> None:
    res = client.get("/api/machines/M-1/history?limit=10")
    assert res.status_code == 200
    rows = res.json()
    assert [r["timestamp_ms"] for r in rows] == [1000, 2000, 3000]

    since_res = client.get("/api/machines/M-1/history?limit=10&since_ms=2000")
    assert since_res.status_code == 200
    assert [r["timestamp_ms"] for r in since_res.json()] == [2000, 3000]


def test_alerts_and_acknowledge(client: TestClient) -> None:
    active = client.get("/api/alerts?active=true").json()
    assert len(active) == 1
    assert active[0]["id"] == 1
    assert active[0]["acknowledged"] is False

    all_alerts = client.get("/api/alerts?active=false").json()
    assert len(all_alerts) == 2

    ack = client.post("/api/alerts/1/ack")
    assert ack.status_code == 200
    assert ack.json()["ok"] is True

    active_after = client.get("/api/alerts?active=true").json()
    assert active_after[0]["acknowledged"] is True
    assert active_after[0]["acknowledged_at"] > 0

    assert client.post("/api/alerts/999/ack").status_code == 404


def test_stats_endpoint(client: TestClient) -> None:
    res = client.get("/api/stats")
    assert res.status_code == 200
    stats = res.json()
    assert stats["total_machines"] == 2
    assert stats["machines_by_health"]["Normal"] == 1
    assert stats["machines_by_health"]["Critical"] == 1
    assert stats["active_alerts_total"] == 1
    assert stats["active_alerts_by_severity"]["Critical"] == 1
    assert stats["total_readings"] == 5


def test_ws_snapshot_and_cursor_delta(client: TestClient, sample_db: Path) -> None:
    hub = TelemetryHub()
    batch = [
        SensorReading(id=4, machine_id="M-3", timestamp_ms=2500, temperature=82.0, vibration=2.1, pressure=95.0, rpm=1800.0),
        SensorReading(id=5, machine_id="M-3", timestamp_ms=3500, temperature=98.4, vibration=2.3, pressure=97.0, rpm=1790.0),
        SensorReading(id=6, machine_id="M-3", timestamp_ms=4500, temperature=101.0, vibration=2.5, pressure=98.0, rpm=1785.0),
    ]
    out, new_cursor = hub.compute_client_readings(batch, client_cursor=5)
    assert [r.id for r in out] == [6]
    assert new_cursor == 6

    out_empty, same_cursor = hub.compute_client_readings(batch, client_cursor=6)
    assert out_empty == []
    assert same_cursor == 6

    with client.websocket_connect("/ws") as ws:
        msg = ws.receive_json()
        assert msg["type"] == "snapshot"
        assert len(msg["machines"]) == 2
        assert msg["last_reading_id"] == 5

        conn = sqlite3.connect(str(sample_db))
        conn.execute(
            "INSERT INTO sensor_readings (machine_id, timestamp_ms, temperature, vibration, pressure, rpm) VALUES (?, ?, ?, ?, ?, ?);",
            ("M-1", 4000, 58.1, 1.7, 94.0, 1820.0),
        )
        conn.commit()
        conn.close()


def test_sim_control_disabled_by_default(client: TestClient) -> None:
    assert client.get("/api/sim/status").status_code == 404
    assert client.post("/api/sim/start", json={"machines": 5}).status_code == 404
