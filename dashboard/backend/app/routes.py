from __future__ import annotations

from typing import List, Optional

from fastapi import APIRouter, HTTPException, Query

from . import db
from .models import (
    AckResponse,
    Alert,
    HealthResponse,
    Machine,
    SensorReading,
    SimStartRequest,
    SimStatusResponse,
    Stats,
)
from .sim_control import is_sim_control_enabled, sim_manager
from .ws import hub

router = APIRouter(prefix="/api")


@router.get("/health", response_model=HealthResponse)
def get_health() -> HealthResponse:
    db_path = db.get_db_path()
    exists, connected = db.check_db_health(db_path)
    return HealthResponse(
        status="ok" if connected else "degraded",
        db_exists=exists,
        db_connected=connected,
        db_path=db_path,
        sim_control_enabled=is_sim_control_enabled(),
    )


@router.get("/machines", response_model=List[Machine])
def list_machines() -> List[Machine]:
    return db.fetch_machines(db.get_db_path())


@router.get("/machines/{machine_id}", response_model=Machine)
def get_machine(machine_id: str) -> Machine:
    machine = db.fetch_machine_by_id(db.get_db_path(), machine_id)
    if machine is None:
        raise HTTPException(status_code=404, detail=f"Machine '{machine_id}' not found")
    return machine


@router.get("/machines/{machine_id}/history", response_model=List[SensorReading])
def get_machine_history(
    machine_id: str,
    limit: int = Query(default=200, ge=1, le=2000),
    since_ms: Optional[int] = Query(default=None, ge=0),
) -> List[SensorReading]:
    return db.fetch_machine_history(
        db.get_db_path(),
        machine_id=machine_id,
        limit=limit,
        since_ms=since_ms,
    )


@router.get("/alerts", response_model=List[Alert])
def list_alerts(
    active: bool = Query(default=False),
    limit: int = Query(default=100, ge=1, le=1000),
) -> List[Alert]:
    return db.fetch_alerts(db.get_db_path(), active_only=active, limit=limit)


@router.post("/alerts/{alert_id}/ack", response_model=AckResponse)
def ack_alert(alert_id: int) -> AckResponse:
    ack_ts = db.acknowledge_alert(db.get_db_path(), alert_id)
    if ack_ts is None:
        raise HTTPException(status_code=404, detail=f"Alert #{alert_id} not found")
    return AckResponse(ok=True, alert_id=alert_id, acknowledged_at=ack_ts)


@router.get("/stats", response_model=Stats)
def get_stats() -> Stats:
    return db.fetch_stats(db.get_db_path(), readings_per_sec=hub.latest_readings_per_sec)


@router.get("/sim/status", response_model=SimStatusResponse)
def sim_status() -> SimStatusResponse:
    if not is_sim_control_enabled():
        raise HTTPException(status_code=404, detail="Simulator control is disabled")
    return sim_manager.status()


@router.post("/sim/start", response_model=SimStatusResponse)
def sim_start(req: SimStartRequest) -> SimStatusResponse:
    if not is_sim_control_enabled():
        raise HTTPException(status_code=404, detail="Simulator control is disabled")
    try:
        return sim_manager.start(req)
    except ValueError as exc:
        raise HTTPException(status_code=400, detail=str(exc)) from exc
    except OSError as exc:
        raise HTTPException(status_code=500, detail=f"Failed to start orvex_sim: {exc}") from exc


@router.post("/sim/stop", response_model=SimStatusResponse)
def sim_stop() -> SimStatusResponse:
    if not is_sim_control_enabled():
        raise HTTPException(status_code=404, detail="Simulator control is disabled")
    return sim_manager.stop()


@router.post("/sim/restart", response_model=SimStatusResponse)
def sim_restart(req: SimStartRequest) -> SimStatusResponse:
    if not is_sim_control_enabled():
        raise HTTPException(status_code=404, detail="Simulator control is disabled")
    try:
        return sim_manager.start(req)
    except ValueError as exc:
        raise HTTPException(status_code=400, detail=str(exc)) from exc
    except OSError as exc:
        raise HTTPException(status_code=500, detail=f"Failed to restart orvex_sim: {exc}") from exc
