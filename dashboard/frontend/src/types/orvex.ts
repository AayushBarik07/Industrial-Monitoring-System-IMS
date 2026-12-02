export type HealthState = 'Normal' | 'Warning' | 'Critical' | 'Offline';
export type ConnectionStatus = 'Live' | 'Reconnecting' | 'Offline';
export type FaultType = 'overheat' | 'vibration' | 'pressure' | 'stall';

export interface MachineThresholds {
  temp_warning: number;
  temp_critical: number;
  vibration_warning: number;
  vibration_critical: number;
  pressure_warning: number;
  pressure_critical: number;
  rpm_min_warning: number;
  rpm_max_warning: number;
  rpm_max_critical: number;
}

export interface SensorReading {
  id: number;
  machine_id: string;
  timestamp_ms: number;
  temperature: number;
  vibration: number;
  pressure: number;
  rpm: number;
}

export interface Machine {
  id: string;
  name: string;
  type: string;
  location: string;
  health_state: HealthState;
  thresholds: MachineThresholds;
  registered_at: number;
  last_seen_at: number;
  latest_reading: SensorReading | null;
}

export interface Alert {
  id: number;
  machine_id: string;
  severity: string;
  metric: string;
  message: string;
  triggered_at: number;
  acknowledged: boolean;
  acknowledged_at: number;
  resolved_at: number;
}

export interface Stats {
  total_machines: number;
  machines_by_health: Record<string, number>;
  active_alerts_total: number;
  active_alerts_by_severity: Record<string, number>;
  total_readings: number;
  readings_per_sec: number;
  timestamp_ms: number;
}

export interface HealthResponse {
  status: 'ok' | 'degraded';
  db_exists: boolean;
  db_connected: boolean;
  db_path: string;
  sim_control_enabled: boolean;
}

export interface SimStatusResponse {
  enabled: boolean;
  running: boolean;
  pid: number | null;
  machines: number;
  interval_ms: number;
  faults: Record<string, string>;
  bin_path: string;
}

export type WsMessage =
  | {
      type: 'snapshot';
      machines: Machine[];
      alerts: Alert[];
      stats: Stats;
      last_reading_id: number;
    }
  | {
      type: 'readings';
      data: SensorReading[];
    }
  | {
      type: 'machines';
      data: Machine[];
    }
  | {
      type: 'alerts';
      data: Alert[];
    }
  | {
      type: 'stats';
      data: Stats;
    };
