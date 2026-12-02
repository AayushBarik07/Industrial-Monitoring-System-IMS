from __future__ import annotations

import asyncio
import time
from dataclasses import dataclass
from typing import Any, Dict, List, Optional, Tuple

from fastapi import WebSocket

from . import db
from .models import Alert, Machine, SensorReading, Stats


@dataclass
class ClientSubscription:
    websocket: WebSocket
    last_reading_id: int
    last_push_ts: float = 0.0


class TelemetryHub:
    def __init__(self, poll_interval_s: float = 0.5) -> None:
        self.poll_interval_s = poll_interval_s
        self._clients: Dict[WebSocket, ClientSubscription] = {}
        self._task: Optional[asyncio.Task[None]] = None
        self._running = False

        self._last_total_readings: Optional[int] = None
        self._last_poll_ts: Optional[float] = None
        self._latest_rps: float = 0.0

        self._prev_machines: Dict[str, Tuple[str, int]] = {}
        self._prev_alerts: Dict[int, Tuple[str, str, bool, int]] = {}

    @property
    def latest_readings_per_sec(self) -> float:
        return self._latest_rps

    def start(self) -> None:
        if self._task is None or self._task.done():
            self._running = True
            self._task = asyncio.create_task(self._poll_loop())

    async def stop(self) -> None:
        self._running = False
        if self._task is not None:
            self._task.cancel()
            try:
                await self._task
            except asyncio.CancelledError:
                pass
            self._task = None

    async def connect(self, websocket: WebSocket) -> None:
        await websocket.accept()
        db_path = db.get_db_path()
        machines = db.fetch_machines(db_path)
        alerts = db.fetch_alerts(db_path, active_only=False, limit=100)
        max_id = db.fetch_max_reading_id(db_path)
        stats = db.fetch_stats(db_path, self._latest_rps)

        self._clients[websocket] = ClientSubscription(
            websocket=websocket,
            last_reading_id=max_id,
            last_push_ts=time.monotonic(),
        )

        # Seed baseline diff state on first connect
        if not self._prev_machines:
            self._prev_machines = {m.id: (m.health_state, m.last_seen_at) for m in machines}
        if not self._prev_alerts:
            self._prev_alerts = {
                a.id: (a.severity, a.message, a.acknowledged, a.resolved_at)
                for a in alerts
            }

        await websocket.send_json(
            {
                "type": "snapshot",
                "machines": [m.model_dump() for m in machines],
                "alerts": [a.model_dump() for a in alerts],
                "stats": stats.model_dump(),
                "last_reading_id": max_id,
            }
        )

    def disconnect(self, websocket: WebSocket) -> None:
        self._clients.pop(websocket, None)

    def compute_client_readings(
        self,
        new_readings: List[SensorReading],
        client_cursor: int,
    ) -> Tuple[List[SensorReading], int]:
        filtered = [r for r in new_readings if r.id > client_cursor]
        if not filtered:
            return [], client_cursor
        return filtered, filtered[-1].id

    async def _poll_loop(self) -> None:
        while self._running:
            try:
                await self.poll_once()
            except Exception:
                pass
            await asyncio.sleep(self.poll_interval_s)

    async def poll_once(self) -> None:
        db_path = db.get_db_path()
        now = time.monotonic()

        stats_raw = db.fetch_stats(db_path, self._latest_rps)
        if self._last_total_readings is not None and self._last_poll_ts is not None:
            dt = max(0.05, now - self._last_poll_ts)
            delta = max(0, stats_raw.total_readings - self._last_total_readings)
            self._latest_rps = round(delta / dt, 2)
        self._last_total_readings = stats_raw.total_readings
        self._last_poll_ts = now

        if not self._clients:
            return

        min_cursor = min(c.last_reading_id for c in self._clients.values())
        new_readings = db.fetch_readings_since(db_path, min_cursor, limit=2000)

        machines = db.fetch_machines(db_path)
        changed_machines: List[Machine] = []
        next_machines: Dict[str, Tuple[str, int]] = {}
        for m in machines:
            sig = (m.health_state, m.last_seen_at)
            next_machines[m.id] = sig
            if self._prev_machines.get(m.id) != sig:
                changed_machines.append(m)
        self._prev_machines = next_machines

        alerts = db.fetch_alerts(db_path, active_only=False, limit=100)
        changed_alerts: List[Alert] = []
        next_alerts: Dict[int, Tuple[str, str, bool, int]] = {}
        for a in alerts:
            sig_a = (a.severity, a.message, a.acknowledged, a.resolved_at)
            next_alerts[a.id] = sig_a
            if self._prev_alerts.get(a.id) != sig_a:
                changed_alerts.append(a)
        self._prev_alerts = next_alerts

        stats = Stats(
            total_machines=stats_raw.total_machines,
            machines_by_health=stats_raw.machines_by_health,
            active_alerts_total=stats_raw.active_alerts_total,
            active_alerts_by_severity=stats_raw.active_alerts_by_severity,
            total_readings=stats_raw.total_readings,
            readings_per_sec=self._latest_rps,
            timestamp_ms=stats_raw.timestamp_ms,
        )

        dead_clients: List[WebSocket] = []
        for ws, sub in list(self._clients.items()):
            # Throttle to max ~2 pushes/sec per client
            if now - sub.last_push_ts < 0.45:
                continue
            try:
                client_readings, new_cursor = self.compute_client_readings(
                    new_readings, sub.last_reading_id
                )
                if client_readings:
                    await ws.send_json(
                        {
                            "type": "readings",
                            "data": [r.model_dump() for r in client_readings],
                        }
                    )
                    sub.last_reading_id = new_cursor

                if changed_machines:
                    await ws.send_json(
                        {
                            "type": "machines",
                            "data": [m.model_dump() for m in changed_machines],
                        }
                    )

                if changed_alerts:
                    await ws.send_json(
                        {
                            "type": "alerts",
                            "data": [a.model_dump() for a in changed_alerts],
                        }
                    )

                await ws.send_json({"type": "stats", "data": stats.model_dump()})
                sub.last_push_ts = now
            except Exception:
                dead_clients.append(ws)

        for ws in dead_clients:
            self.disconnect(ws)


hub = TelemetryHub()
