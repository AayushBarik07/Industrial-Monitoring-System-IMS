from __future__ import annotations

import os
import re
import subprocess
from typing import Dict, Optional

from .models import SimStartRequest, SimStatusResponse

ALLOWED_FAULTS = {"overheat", "vibration", "pressure", "stall"}
MACHINE_ID_RE = re.compile(r"^[A-Za-z0-9_-]{1,32}$")


def is_sim_control_enabled() -> bool:
    return os.environ.get("ENABLE_SIM_CONTROL", "0") == "1"


def get_sim_bin() -> str:
    return os.environ.get("ORVEX_SIM_BIN", "orvex_sim")


class SimManager:
    def __init__(self) -> None:
        self._proc: Optional[subprocess.Popen[bytes]] = None
        self._machines: int = 6
        self._interval_ms: int = 500
        self._faults: Dict[str, str] = {}

    def _refresh_proc(self) -> None:
        if self._proc is not None and self._proc.poll() is not None:
            self._proc = None

    def status(self) -> SimStatusResponse:
        self._refresh_proc()
        return SimStatusResponse(
            enabled=is_sim_control_enabled(),
            running=self._proc is not None,
            pid=self._proc.pid if self._proc is not None else None,
            machines=self._machines,
            interval_ms=self._interval_ms,
            faults=dict(self._faults),
            bin_path=get_sim_bin(),
        )

    def start(self, req: SimStartRequest) -> SimStatusResponse:
        self.stop()
        cmd = [
            get_sim_bin(),
            "--machines",
            str(req.machines),
            "--interval-ms",
            str(req.interval_ms),
        ]
        clean_faults: Dict[str, str] = {}
        for mid, fault in req.faults.items():
            if not MACHINE_ID_RE.match(mid):
                raise ValueError(f"Invalid machine_id: {mid}")
            if fault not in ALLOWED_FAULTS:
                raise ValueError(f"Unsupported fault type: {fault}")
            cmd.extend(["--fault", f"{mid}:{fault}"])
            clean_faults[mid] = fault

        self._proc = subprocess.Popen(
            cmd,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        self._machines = req.machines
        self._interval_ms = req.interval_ms
        self._faults = clean_faults
        return self.status()

    def stop(self) -> SimStatusResponse:
        self._refresh_proc()
        if self._proc is not None:
            self._proc.terminate()
            try:
                self._proc.wait(timeout=3.0)
            except subprocess.TimeoutExpired:
                self._proc.kill()
                self._proc.wait(timeout=2.0)
            self._proc = None
        return self.status()


sim_manager = SimManager()
