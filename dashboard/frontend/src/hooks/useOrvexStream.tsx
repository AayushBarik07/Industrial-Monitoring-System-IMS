import React, {
  createContext,
  useCallback,
  useContext,
  useEffect,
  useMemo,
  useRef,
  useState,
} from 'react';
import type {
  Alert,
  ConnectionStatus,
  Machine,
  SensorReading,
  Stats,
  WsMessage,
} from '../types/orvex';

const MAX_HISTORY_POINTS = 500;
const MAX_STATS_HISTORY = 600; // 5 minutes at 2Hz

export interface StatsPoint {
  timestamp_ms: number;
  readings_per_sec: number;
  total_readings: number;
}

export interface AlertToast {
  id: number;
  machine_id: string;
  severity: string;
  message: string;
}

interface OrvexStreamContextValue {
  connectionStatus: ConnectionStatus;
  machines: Machine[];
  alerts: Alert[];
  stats: Stats;
  statsHistory: StatsPoint[];
  machineHistory: Record<string, SensorReading[]>;
  toasts: AlertToast[];
  dismissToast: (id: number) => void;
  seedMachineHistory: (machineId: string, rows: SensorReading[]) => void;
  markAlertAcknowledged: (alertId: number, acknowledgedAt: number) => void;
}

const DEFAULT_STATS: Stats = {
  total_machines: 0,
  machines_by_health: { Normal: 0, Warning: 0, Critical: 0, Offline: 0 },
  active_alerts_total: 0,
  active_alerts_by_severity: { Warning: 0, Critical: 0 },
  total_readings: 0,
  readings_per_sec: 0,
  timestamp_ms: 0,
};

const OrvexStreamContext = createContext<OrvexStreamContextValue | null>(null);

function resolveWsUrl(): string {
  const custom = import.meta.env.VITE_WS_URL as string | undefined;
  if (custom) return custom;
  const proto = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
  return `${proto}//${window.location.host}/ws`;
}

export const OrvexStreamProvider: React.FC<{ children: React.ReactNode }> = ({
  children,
}) => {
  const [connectionStatus, setConnectionStatus] =
    useState<ConnectionStatus>('Reconnecting');
  const [machinesMap, setMachinesMap] = useState<Record<string, Machine>>({});
  const [alertsMap, setAlertsMap] = useState<Record<number, Alert>>({});
  const [stats, setStats] = useState<Stats>(DEFAULT_STATS);
  const [statsHistory, setStatsHistory] = useState<StatsPoint[]>([]);
  const [machineHistory, setMachineHistory] = useState<
    Record<string, SensorReading[]>
  >({});
  const [toasts, setToasts] = useState<AlertToast[]>([]);

  const seenAlertIdsRef = useRef<Set<number>>(new Set());
  const retryAttemptRef = useRef<number>(0);

  const dismissToast = useCallback((id: number) => {
    setToasts((prev) => prev.filter((t) => t.id !== id));
  }, []);

  const seedMachineHistory = useCallback(
    (machineId: string, rows: SensorReading[]) => {
      setMachineHistory((prev) => {
        const existing = prev[machineId] ?? [];
        const mergedMap = new Map<number, SensorReading>();
        for (const r of rows) mergedMap.set(r.id, r);
        for (const r of existing) mergedMap.set(r.id, r);
        const merged = Array.from(mergedMap.values()).sort(
          (a, b) => a.timestamp_ms - b.timestamp_ms || a.id - b.id,
        );
        return {
          ...prev,
          [machineId]: merged.slice(-MAX_HISTORY_POINTS),
        };
      });
    },
    [],
  );

  const markAlertAcknowledged = useCallback(
    (alertId: number, acknowledgedAt: number) => {
      setAlertsMap((prev) => {
        const existing = prev[alertId];
        if (!existing) return prev;
        return {
          ...prev,
          [alertId]: {
            ...existing,
            acknowledged: true,
            acknowledged_at: acknowledgedAt,
          },
        };
      });
    },
    [],
  );

  useEffect(() => {
    let active = true;
    let ws: WebSocket | null = null;
    let reconnectTimer: number | null = null;

    const connect = () => {
      if (!active) return;
      setConnectionStatus((prev) =>
        retryAttemptRef.current === 0 && prev === 'Offline'
          ? 'Reconnecting'
          : 'Reconnecting',
      );

      ws = new WebSocket(resolveWsUrl());

      ws.onopen = () => {
        if (!active) return;
        retryAttemptRef.current = 0;
        setConnectionStatus('Live');
      };

      ws.onmessage = (event) => {
        if (!active) return;
        let msg: WsMessage;
        try {
          msg = JSON.parse(event.data as string) as WsMessage;
        } catch {
          return;
        }

        if (msg.type === 'snapshot') {
          const nextMachines: Record<string, Machine> = {};
          for (const m of msg.machines) {
            nextMachines[m.id] = m;
          }
          setMachinesMap(nextMachines);

          const nextAlerts: Record<number, Alert> = {};
          for (const a of msg.alerts) {
            nextAlerts[a.id] = a;
            seenAlertIdsRef.current.add(a.id);
          }
          setAlertsMap(nextAlerts);
          setStats(msg.stats);
          setStatsHistory((prev) => {
            const next = [
              ...prev,
              {
                timestamp_ms: msg.stats.timestamp_ms || Date.now(),
                readings_per_sec: msg.stats.readings_per_sec,
                total_readings: msg.stats.total_readings,
              },
            ];
            return next.slice(-MAX_STATS_HISTORY);
          });
        } else if (msg.type === 'readings') {
          const readings = msg.data;
          if (readings.length === 0) return;

          setMachineHistory((prev) => {
            const next = { ...prev };
            for (const r of readings) {
              const list = next[r.machine_id] ?? [];
              if (list.length > 0 && list[list.length - 1].id >= r.id) {
                continue;
              }
              const updated = [...list, r];
              next[r.machine_id] =
                updated.length > MAX_HISTORY_POINTS
                  ? updated.slice(-MAX_HISTORY_POINTS)
                  : updated;
            }
            return next;
          });

          setMachinesMap((prev) => {
            const next = { ...prev };
            for (const r of readings) {
              const m = next[r.machine_id];
              if (m) {
                next[r.machine_id] = {
                  ...m,
                  latest_reading: r,
                  last_seen_at: Math.max(m.last_seen_at, r.timestamp_ms),
                };
              }
            }
            return next;
          });
        } else if (msg.type === 'machines') {
          setMachinesMap((prev) => {
            const next = { ...prev };
            for (const m of msg.data) {
              const existing = next[m.id];
              next[m.id] = {
                ...m,
                latest_reading: m.latest_reading ?? existing?.latest_reading ?? null,
              };
            }
            return next;
          });
        } else if (msg.type === 'alerts') {
          const freshToasts: AlertToast[] = [];
          setAlertsMap((prev) => {
            const next = { ...prev };
            for (const a of msg.data) {
              const isNew = !seenAlertIdsRef.current.has(a.id);
              seenAlertIdsRef.current.add(a.id);
              next[a.id] = a;
              if (isNew && a.resolved_at === 0) {
                freshToasts.push({
                  id: a.id,
                  machine_id: a.machine_id,
                  severity: a.severity,
                  message: a.message,
                });
              }
            }
            return next;
          });
          if (freshToasts.length > 0) {
            setToasts((prev) => [...freshToasts, ...prev].slice(0, 4));
            for (const t of freshToasts) {
              window.setTimeout(() => {
                dismissToast(t.id);
              }, 6000);
            }
          }
        } else if (msg.type === 'stats') {
          setStats(msg.data);
          setStatsHistory((prev) => {
            const cutoff = Date.now() - 5 * 60 * 1000;
            const filtered = prev.filter((p) => p.timestamp_ms >= cutoff);
            return [
              ...filtered,
              {
                timestamp_ms: msg.data.timestamp_ms || Date.now(),
                readings_per_sec: msg.data.readings_per_sec,
                total_readings: msg.data.total_readings,
              },
            ].slice(-MAX_STATS_HISTORY);
          });
        }
      };

      ws.onclose = () => {
        if (!active) return;
        const attempt = retryAttemptRef.current;
        retryAttemptRef.current = Math.min(attempt + 1, 6);
        setConnectionStatus(attempt >= 3 ? 'Offline' : 'Reconnecting');
        const delayMs = Math.min(1000 * 2 ** attempt, 15000);
        reconnectTimer = window.setTimeout(connect, delayMs);
      };

      ws.onerror = () => {
        ws?.close();
      };
    };

    connect();

    return () => {
      active = false;
      if (reconnectTimer !== null) {
        window.clearTimeout(reconnectTimer);
      }
      ws?.close();
    };
  }, [dismissToast]);

  const machines = useMemo(
    () =>
      Object.values(machinesMap).sort((a, b) => a.id.localeCompare(b.id)),
    [machinesMap],
  );

  const alerts = useMemo(
    () =>
      Object.values(alertsMap).sort(
        (a, b) => b.triggered_at - a.triggered_at || b.id - a.id,
      ),
    [alertsMap],
  );

  const value = useMemo<OrvexStreamContextValue>(
    () => ({
      connectionStatus,
      machines,
      alerts,
      stats,
      statsHistory,
      machineHistory,
      toasts,
      dismissToast,
      seedMachineHistory,
      markAlertAcknowledged,
    }),
    [
      connectionStatus,
      machines,
      alerts,
      stats,
      statsHistory,
      machineHistory,
      toasts,
      dismissToast,
      seedMachineHistory,
      markAlertAcknowledged,
    ],
  );

  return (
    <OrvexStreamContext.Provider value={value}>
      {children}
    </OrvexStreamContext.Provider>
  );
};

// eslint-disable-next-line react-refresh/only-export-components
export function useOrvexStream(): OrvexStreamContextValue {
  const ctx = useContext(OrvexStreamContext);
  if (!ctx) {
    throw new Error('useOrvexStream must be used inside OrvexStreamProvider');
  }
  return ctx;
}
