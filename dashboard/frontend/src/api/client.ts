import type {
  Alert,
  FaultType,
  HealthResponse,
  Machine,
  SensorReading,
  SimStatusResponse,
  Stats,
} from '../types/orvex';

const API_BASE = import.meta.env.VITE_API_BASE ?? '';

async function requestJson<T>(path: string, init?: RequestInit): Promise<T> {
  const res = await fetch(`${API_BASE}${path}`, {
    headers: { 'Content-Type': 'application/json', ...(init?.headers ?? {}) },
    ...init,
  });
  if (!res.ok) {
    const text = await res.text();
    throw new Error(`API ${res.status}: ${text || res.statusText}`);
  }
  return (await res.json()) as T;
}

export const apiClient = {
  getHealth: () => requestJson<HealthResponse>('/api/health'),
  getMachines: () => requestJson<Machine[]>('/api/machines'),
  getMachine: (id: string) =>
    requestJson<Machine>(`/api/machines/${encodeURIComponent(id)}`),
  getMachineHistory: (id: string, limit = 200, sinceMs?: number) => {
    const params = new URLSearchParams({ limit: String(limit) });
    if (sinceMs !== undefined) {
      params.set('since_ms', String(sinceMs));
    }
    return requestJson<SensorReading[]>(
      `/api/machines/${encodeURIComponent(id)}/history?${params.toString()}`,
    );
  },
  getAlerts: (activeOnly = false, limit = 100) =>
    requestJson<Alert[]>(
      `/api/alerts?active=${activeOnly ? 'true' : 'false'}&limit=${limit}`,
    ),
  ackAlert: (alertId: number) =>
    requestJson<{ ok: boolean; alert_id: number; acknowledged_at: number }>(
      `/api/alerts/${alertId}/ack`,
      { method: 'POST' },
    ),
  getStats: () => requestJson<Stats>('/api/stats'),
  getSimStatus: () => requestJson<SimStatusResponse>('/api/sim/status'),
  startSim: (payload: {
    machines: number;
    interval_ms: number;
    faults: Record<string, FaultType>;
  }) =>
    requestJson<SimStatusResponse>('/api/sim/start', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
  stopSim: () =>
    requestJson<SimStatusResponse>('/api/sim/stop', { method: 'POST' }),
  restartSim: (payload: {
    machines: number;
    interval_ms: number;
    faults: Record<string, FaultType>;
  }) =>
    requestJson<SimStatusResponse>('/api/sim/restart', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
};
