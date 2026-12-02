from __future__ import annotations

import json
import os
import sqlite3
import time
from pathlib import Path
from typing import Dict, List, Optional, Tuple

from .models import (
    Alert,
    HealthState,
    Machine,
    MachineThresholds,
    SensorReading,
    Stats,
)

VALID_HEALTH_STATES = {"Normal", "Warning", "Critical", "Offline"}


def get_db_path() -> str:
    env_path = os.environ.get("ORVEX_DB")
    if env_path:
        return os.path.abspath(env_path)
    default_path = Path(__file__).resolve().parents[3] / "orvex.db"
    return str(default_path)


def _connect_ro(db_path: str) -> Optional[sqlite3.Connection]:
    if not os.path.exists(db_path):
        return None
    uri = f"file:{db_path}?mode=ro"
    conn = sqlite3.connect(uri, uri=True, timeout=2.0, check_same_thread=False)
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA busy_timeout = 2000;")
    return conn


def _parse_thresholds(config_json: Optional[str]) -> MachineThresholds:
    defaults = MachineThresholds()
    if not config_json:
        return defaults
    try:
        raw = json.loads(config_json)
        if not isinstance(raw, dict):
            return defaults
        return MachineThresholds(
            temp_warning=float(raw.get("temp_warning", defaults.temp_warning)),
            temp_critical=float(raw.get("temp_critical", defaults.temp_critical)),
            vibration_warning=float(raw.get("vibration_warning", defaults.vibration_warning)),
            vibration_critical=float(raw.get("vibration_critical", defaults.vibration_critical)),
            pressure_warning=float(raw.get("pressure_warning", defaults.pressure_warning)),
            pressure_critical=float(raw.get("pressure_critical", defaults.pressure_critical)),
            rpm_min_warning=float(raw.get("rpm_min_warning", defaults.rpm_min_warning)),
            rpm_max_warning=float(raw.get("rpm_max_warning", defaults.rpm_max_warning)),
            rpm_max_critical=float(raw.get("rpm_max_critical", defaults.rpm_max_critical)),
        )
    except (ValueError, TypeError):
        return defaults


def _normalize_health(value: str) -> HealthState:
    if value in VALID_HEALTH_STATES:
        return value  # type: ignore[return-value]
    return "Offline"


def _row_to_reading(row: sqlite3.Row) -> SensorReading:
    return SensorReading(
        id=int(row["id"]),
        machine_id=str(row["machine_id"]),
        timestamp_ms=int(row["timestamp_ms"]),
        temperature=float(row["temperature"]),
        vibration=float(row["vibration"]),
        pressure=float(row["pressure"]),
        rpm=float(row["rpm"]),
    )


def _row_to_alert(row: sqlite3.Row) -> Alert:
    return Alert(
        id=int(row["id"]),
        machine_id=str(row["machine_id"]),
        severity=str(row["severity"]),
        metric=str(row["metric"]),
        message=str(row["message"]),
        triggered_at=int(row["triggered_at"]),
        acknowledged=bool(row["acknowledged"]),
        acknowledged_at=int(row["acknowledged_at"]),
        resolved_at=int(row["resolved_at"]),
    )


def check_db_health(db_path: str) -> Tuple[bool, bool]:
    exists = os.path.exists(db_path)
    if not exists:
        return False, False
    conn = None
    try:
        conn = _connect_ro(db_path)
        if conn is None:
            return False, False
        conn.execute("SELECT 1 FROM sqlite_master LIMIT 1;").fetchone()
        return True, True
    except sqlite3.Error:
        return True, False
    finally:
        if conn is not None:
            conn.close()


def fetch_machines(db_path: str) -> List[Machine]:
    conn = _connect_ro(db_path)
    if conn is None:
        return []
    try:
        machine_rows = conn.execute(
            """
            SELECT id, name, type, location, health_state, config_json,
                   registered_at, last_seen_at
            FROM machines
            ORDER BY id ASC;
            """
        ).fetchall()

        latest_rows = conn.execute(
            """
            SELECT r.id, r.machine_id, r.timestamp_ms, r.temperature,
                   r.vibration, r.pressure, r.rpm
            FROM sensor_readings r
            INNER JOIN (
                SELECT machine_id, MAX(id) AS max_id
                FROM sensor_readings
                GROUP BY machine_id
            ) latest ON r.id = latest.max_id;
            """
        ).fetchall()

        latest_by_machine: Dict[str, SensorReading] = {
            str(row["machine_id"]): _row_to_reading(row) for row in latest_rows
        }

        machines: List[Machine] = []
        for row in machine_rows:
            mid = str(row["id"])
            machines.append(
                Machine(
                    id=mid,
                    name=str(row["name"]),
                    type=str(row["type"]),
                    location=str(row["location"]),
                    health_state=_normalize_health(str(row["health_state"])),
                    thresholds=_parse_thresholds(row["config_json"]),
                    registered_at=int(row["registered_at"]),
                    last_seen_at=int(row["last_seen_at"]),
                    latest_reading=latest_by_machine.get(mid),
                )
            )
        return machines
    except sqlite3.Error:
        return []
    finally:
        conn.close()


def fetch_machine_by_id(db_path: str, machine_id: str) -> Optional[Machine]:
    conn = _connect_ro(db_path)
    if conn is None:
        return None
    try:
        row = conn.execute(
            """
            SELECT id, name, type, location, health_state, config_json,
                   registered_at, last_seen_at
            FROM machines
            WHERE id = ?;
            """,
            (machine_id,),
        ).fetchone()
        if row is None:
            return None

        latest_row = conn.execute(
            """
            SELECT id, machine_id, timestamp_ms, temperature, vibration, pressure, rpm
            FROM sensor_readings
            WHERE machine_id = ?
            ORDER BY id DESC
            LIMIT 1;
            """,
            (machine_id,),
        ).fetchone()

        return Machine(
            id=str(row["id"]),
            name=str(row["name"]),
            type=str(row["type"]),
            location=str(row["location"]),
            health_state=_normalize_health(str(row["health_state"])),
            thresholds=_parse_thresholds(row["config_json"]),
            registered_at=int(row["registered_at"]),
            last_seen_at=int(row["last_seen_at"]),
            latest_reading=_row_to_reading(latest_row) if latest_row else None,
        )
    except sqlite3.Error:
        return None
    finally:
        conn.close()


def fetch_machine_history(
    db_path: str,
    machine_id: str,
    limit: int = 200,
    since_ms: Optional[int] = None,
) -> List[SensorReading]:
    conn = _connect_ro(db_path)
    if conn is None:
        return []
    try:
        safe_limit = max(1, min(limit, 2000))
        if since_ms is not None:
            rows = conn.execute(
                """
                SELECT id, machine_id, timestamp_ms, temperature, vibration, pressure, rpm
                FROM sensor_readings
                WHERE machine_id = ? AND timestamp_ms >= ?
                ORDER BY timestamp_ms DESC, id DESC
                LIMIT ?;
                """,
                (machine_id, since_ms, safe_limit),
            ).fetchall()
        else:
            rows = conn.execute(
                """
                SELECT id, machine_id, timestamp_ms, temperature, vibration, pressure, rpm
                FROM sensor_readings
                WHERE machine_id = ?
                ORDER BY timestamp_ms DESC, id DESC
                LIMIT ?;
                """,
                (machine_id, safe_limit),
            ).fetchall()
        readings = [_row_to_reading(r) for r in rows]
        readings.reverse()  # Oldest-first
        return readings
    except sqlite3.Error:
        return []
    finally:
        conn.close()


def fetch_alerts(
    db_path: str,
    active_only: bool = False,
    limit: int = 100,
) -> List[Alert]:
    conn = _connect_ro(db_path)
    if conn is None:
        return []
    try:
        safe_limit = max(1, min(limit, 1000))
        if active_only:
            rows = conn.execute(
                """
                SELECT id, machine_id, severity, metric, message, triggered_at,
                       acknowledged, acknowledged_at, resolved_at
                FROM alerts
                WHERE resolved_at = 0
                ORDER BY triggered_at DESC, id DESC
                LIMIT ?;
                """,
                (safe_limit,),
            ).fetchall()
        else:
            rows = conn.execute(
                """
                SELECT id, machine_id, severity, metric, message, triggered_at,
                       acknowledged, acknowledged_at, resolved_at
                FROM alerts
                ORDER BY triggered_at DESC, id DESC
                LIMIT ?;
                """,
                (safe_limit,),
            ).fetchall()
        return [_row_to_alert(r) for r in rows]
    except sqlite3.Error:
        return []
    finally:
        conn.close()


def acknowledge_alert(db_path: str, alert_id: int) -> Optional[int]:
    if not os.path.exists(db_path):
        return None
    now_ms = int(time.time() * 1000)
    conn = None
    try:
        conn = sqlite3.connect(db_path, timeout=2.0, check_same_thread=False)
        conn.execute("PRAGMA busy_timeout = 2000;")
        cur = conn.execute(
            """
            UPDATE alerts
            SET acknowledged = 1, acknowledged_at = ?
            WHERE id = ?;
            """,
            (now_ms, alert_id),
        )
        conn.commit()
        if cur.rowcount == 0:
            return None
        return now_ms
    finally:
        if conn is not None:
            conn.close()


def fetch_readings_since(
    db_path: str,
    last_id: int,
    limit: int = 2000,
) -> List[SensorReading]:
    conn = _connect_ro(db_path)
    if conn is None:
        return []
    try:
        rows = conn.execute(
            """
            SELECT id, machine_id, timestamp_ms, temperature, vibration, pressure, rpm
            FROM sensor_readings
            WHERE id > ?
            ORDER BY id ASC
            LIMIT ?;
            """,
            (last_id, limit),
        ).fetchall()
        return [_row_to_reading(r) for r in rows]
    except sqlite3.Error:
        return []
    finally:
        conn.close()


def fetch_max_reading_id(db_path: str) -> int:
    conn = _connect_ro(db_path)
    if conn is None:
        return 0
    try:
        row = conn.execute("SELECT COALESCE(MAX(id), 0) AS max_id FROM sensor_readings;").fetchone()
        return int(row["max_id"]) if row else 0
    except sqlite3.Error:
        return 0
    finally:
        conn.close()


def fetch_stats(db_path: str, readings_per_sec: float = 0.0) -> Stats:
    now_ms = int(time.time() * 1000)
    counts = {"Normal": 0, "Warning": 0, "Critical": 0, "Offline": 0}
    sev_counts = {"Warning": 0, "Critical": 0}

    conn = _connect_ro(db_path)
    if conn is None:
        return Stats(
            total_machines=0,
            machines_by_health=counts,
            active_alerts_total=0,
            active_alerts_by_severity=sev_counts,
            total_readings=0,
            readings_per_sec=round(readings_per_sec, 2),
            timestamp_ms=now_ms,
        )
    try:
        m_rows = conn.execute(
            "SELECT health_state, COUNT(*) AS cnt FROM machines GROUP BY health_state;"
        ).fetchall()
        total_machines = 0
        for row in m_rows:
            state = _normalize_health(str(row["health_state"]))
            cnt = int(row["cnt"])
            counts[state] = counts.get(state, 0) + cnt
            total_machines += cnt

        a_rows = conn.execute(
            "SELECT severity, COUNT(*) AS cnt FROM alerts WHERE resolved_at = 0 GROUP BY severity;"
        ).fetchall()
        active_total = 0
        for row in a_rows:
            sev = str(row["severity"])
            cnt = int(row["cnt"])
            sev_counts[sev] = sev_counts.get(sev, 0) + cnt
            active_total += cnt

        r_row = conn.execute("SELECT COUNT(*) AS cnt FROM sensor_readings;").fetchone()
        total_readings = int(r_row["cnt"]) if r_row else 0

        return Stats(
            total_machines=total_machines,
            machines_by_health=counts,
            active_alerts_total=active_total,
            active_alerts_by_severity=sev_counts,
            total_readings=total_readings,
            readings_per_sec=round(readings_per_sec, 2),
            timestamp_ms=now_ms,
        )
    except sqlite3.Error:
        return Stats(timestamp_ms=now_ms)
    finally:
        conn.close()
