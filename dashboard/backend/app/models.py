from __future__ import annotations

from typing import Dict, List, Literal, Optional
from pydantic import BaseModel, Field

HealthState = Literal["Normal", "Warning", "Critical", "Offline"]
FaultType = Literal["overheat", "vibration", "pressure", "stall"]


class MachineThresholds(BaseModel):
    temp_warning: float = 75.0
    temp_critical: float = 90.0
    vibration_warning: float = 4.5
    vibration_critical: float = 7.0
    pressure_warning: float = 120.0
    pressure_critical: float = 150.0
    rpm_min_warning: float = 500.0
    rpm_max_warning: float = 3000.0
    rpm_max_critical: float = 3500.0


class SensorReading(BaseModel):
    id: int
    machine_id: str
    timestamp_ms: int
    temperature: float
    vibration: float
    pressure: float
    rpm: float


class Machine(BaseModel):
    id: str
    name: str
    type: str
    location: str
    health_state: HealthState
    thresholds: MachineThresholds
    registered_at: int
    last_seen_at: int
    latest_reading: Optional[SensorReading] = None


class Alert(BaseModel):
    id: int
    machine_id: str
    severity: str
    metric: str
    message: str
    triggered_at: int
    acknowledged: bool
    acknowledged_at: int
    resolved_at: int


class Stats(BaseModel):
    total_machines: int = 0
    machines_by_health: Dict[str, int] = Field(
        default_factory=lambda: {"Normal": 0, "Warning": 0, "Critical": 0, "Offline": 0}
    )
    active_alerts_total: int = 0
    active_alerts_by_severity: Dict[str, int] = Field(
        default_factory=lambda: {"Warning": 0, "Critical": 0}
    )
    total_readings: int = 0
    readings_per_sec: float = 0.0
    timestamp_ms: int = 0


class HealthResponse(BaseModel):
    status: Literal["ok", "degraded"]
    db_exists: bool
    db_connected: bool
    db_path: str
    sim_control_enabled: bool = False


class AckResponse(BaseModel):
    ok: bool
    alert_id: int
    acknowledged_at: int


class SimStartRequest(BaseModel):
    machines: int = Field(default=6, ge=1, le=100)
    interval_ms: int = Field(default=500, ge=50, le=10000)
    faults: Dict[str, FaultType] = Field(default_factory=dict)


class SimStatusResponse(BaseModel):
    enabled: bool
    running: bool
    pid: Optional[int] = None
    machines: int = 6
    interval_ms: int = 500
    faults: Dict[str, str] = Field(default_factory=dict)
    bin_path: str = ""
