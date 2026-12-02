import React, { useEffect, useMemo } from 'react';
import { useNavigate, useParams } from 'react-router-dom';
import { useQuery } from '@tanstack/react-query';
import { ArrowLeft } from 'lucide-react';
import {
  CartesianGrid,
  Line,
  LineChart,
  ReferenceLine,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from 'recharts';
import { apiClient } from '../api/client';
import { useOrvexStream } from '../hooks/useOrvexStream';
import { HealthBadge } from '../components/HealthBadge';
import { EmptyState, ErrorState, LoadingSkeleton } from '../components/States';
import {
  formatAbsoluteTime,
  formatRelativeTime,
  formatShortClock,
} from '../utils/format';

interface MetricChartProps {
  title: string;
  unit: string;
  dataKey: 'temperature' | 'vibration' | 'pressure' | 'rpm';
  color: string;
  warnLine?: number;
  critLine?: number;
  minWarnLine?: number;
  data: Array<{
    timeLabel: string;
    temperature: number;
    vibration: number;
    pressure: number;
    rpm: number;
  }>;
}

const MetricChart: React.FC<MetricChartProps> = ({
  title,
  unit,
  dataKey,
  color,
  warnLine,
  critLine,
  minWarnLine,
  data,
}) => (
  <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
    <div className="mb-2 flex items-center justify-between">
      <h3 className="text-xs font-semibold uppercase tracking-wider text-slate-300">
        {title} ({unit})
      </h3>
      <div className="flex items-center gap-3 text-[11px] text-slate-400">
        {warnLine !== undefined && (
          <span className="text-amber-400">Warn: {warnLine}</span>
        )}
        {critLine !== undefined && (
          <span className="text-rose-400">Crit: {critLine}</span>
        )}
      </div>
    </div>
    <div className="h-52">
      <ResponsiveContainer width="100%" height="100%">
        <LineChart data={data}>
          <CartesianGrid strokeDasharray="3 3" stroke="#1e293b" />
          <XAxis
            dataKey="timeLabel"
            tick={{ fontSize: 10, fill: '#94a3b8' }}
            minTickGap={24}
          />
          <YAxis tick={{ fontSize: 10, fill: '#94a3b8' }} width={46} />
          <Tooltip
            contentStyle={{
              backgroundColor: '#0f172a',
              borderColor: '#334155',
              borderRadius: '0.5rem',
              fontSize: '12px',
              color: '#f1f5f9',
            }}
          />
          {warnLine !== undefined && (
            <ReferenceLine
              y={warnLine}
              stroke="#f59e0b"
              strokeDasharray="4 4"
            />
          )}
          {minWarnLine !== undefined && (
            <ReferenceLine
              y={minWarnLine}
              stroke="#f59e0b"
              strokeDasharray="4 4"
            />
          )}
          {critLine !== undefined && (
            <ReferenceLine
              y={critLine}
              stroke="#f43f5e"
              strokeDasharray="4 4"
            />
          )}
          <Line
            type="monotone"
            dataKey={dataKey}
            stroke={color}
            strokeWidth={2}
            dot={false}
            isAnimationActive={false}
          />
        </LineChart>
      </ResponsiveContainer>
    </div>
  </div>
);

export const MachineDetailPage: React.FC = () => {
  const { id = '' } = useParams<{ id: string }>();
  const navigate = useNavigate();
  const { machines, alerts, machineHistory, seedMachineHistory } =
    useOrvexStream();

  const streamMachine = machines.find((m) => m.id === id);

  const detailQuery = useQuery({
    queryKey: ['machine', id],
    queryFn: () => apiClient.getMachine(id),
    enabled: Boolean(id) && !streamMachine,
  });

  const historyQuery = useQuery({
    queryKey: ['machine-history', id],
    queryFn: () => apiClient.getMachineHistory(id, 200),
    enabled: Boolean(id),
    staleTime: Infinity,
  });

  useEffect(() => {
    if (id && historyQuery.data && historyQuery.data.length > 0) {
      seedMachineHistory(id, historyQuery.data);
    }
  }, [id, historyQuery.data, seedMachineHistory]);

  const machine = streamMachine ?? detailQuery.data;
  const readings = useMemo(
    () => machineHistory[id] ?? historyQuery.data ?? [],
    [machineHistory, id, historyQuery.data],
  );

  const chartData = useMemo(
    () =>
      readings.slice(-200).map((r) => ({
        timeLabel: formatShortClock(r.timestamp_ms),
        temperature: Number(r.temperature.toFixed(2)),
        vibration: Number(r.vibration.toFixed(2)),
        pressure: Number(r.pressure.toFixed(2)),
        rpm: Math.round(r.rpm),
      })),
    [readings],
  );

  const machineAlerts = useMemo(
    () => alerts.filter((a) => a.machine_id === id).slice(0, 15),
    [alerts, id],
  );

  if (!machine && detailQuery.isLoading) {
    return <LoadingSkeleton rows={4} />;
  }

  if (!machine && detailQuery.isError) {
    return (
      <ErrorState
        message={(detailQuery.error as Error).message}
        onRetry={() => detailQuery.refetch()}
      />
    );
  }

  if (!machine) {
    return (
      <EmptyState
        title={`Machine "${id}" not found`}
        description="It may not be registered in the SQLite database yet."
      />
    );
  }

  const latest = machine.latest_reading;
  const t = machine.thresholds;

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-center justify-between gap-4 rounded-xl border border-slate-800 bg-slate-900/70 p-5">
        <div className="flex items-center gap-4">
          <button
            type="button"
            onClick={() => navigate('/machines')}
            className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-slate-950 px-3 py-1.5 text-xs font-semibold text-slate-200 hover:bg-slate-800"
          >
            <ArrowLeft className="h-3.5 w-3.5" />
            <span>Back</span>
          </button>
          <div>
            <div className="flex items-center gap-2.5">
              <h1 className="font-mono text-lg font-bold text-slate-100">
                {machine.id}
              </h1>
              <span className="text-base font-semibold text-slate-200">
                {machine.name}
              </span>
              <HealthBadge state={machine.health_state} size="md" />
            </div>
            <p className="mt-1 text-xs text-slate-400">
              {machine.type} &middot; {machine.location || 'Unassigned'} &middot;
              Last seen{' '}
              <span title={formatAbsoluteTime(machine.last_seen_at)}>
                {formatRelativeTime(machine.last_seen_at)}
              </span>
            </p>
          </div>
        </div>

        <div className="grid grid-cols-2 gap-3 sm:grid-cols-4 text-xs">
          <div className="rounded-lg border border-slate-800 bg-slate-950 px-3 py-2">
            <div className="text-slate-400">Temperature</div>
            <div className="font-mono text-base font-bold text-slate-100">
              {latest ? `${latest.temperature.toFixed(1)} °C` : '—'}
            </div>
          </div>
          <div className="rounded-lg border border-slate-800 bg-slate-950 px-3 py-2">
            <div className="text-slate-400">Vibration</div>
            <div className="font-mono text-base font-bold text-slate-100">
              {latest ? `${latest.vibration.toFixed(2)} mm/s` : '—'}
            </div>
          </div>
          <div className="rounded-lg border border-slate-800 bg-slate-950 px-3 py-2">
            <div className="text-slate-400">Pressure</div>
            <div className="font-mono text-base font-bold text-slate-100">
              {latest ? `${latest.pressure.toFixed(1)} bar` : '—'}
            </div>
          </div>
          <div className="rounded-lg border border-slate-800 bg-slate-950 px-3 py-2">
            <div className="text-slate-400">RPM</div>
            <div className="font-mono text-base font-bold text-slate-100">
              {latest ? `${Math.round(latest.rpm)} RPM` : '—'}
            </div>
          </div>
        </div>
      </div>

      {historyQuery.isLoading && chartData.length === 0 ? (
        <LoadingSkeleton rows={2} />
      ) : (
        <div className="grid grid-cols-1 gap-4 lg:grid-cols-2">
          <MetricChart
            title="Temperature"
            unit="°C"
            dataKey="temperature"
            color="#38bdf8"
            warnLine={t.temp_warning}
            critLine={t.temp_critical}
            data={chartData}
          />
          <MetricChart
            title="Vibration"
            unit="mm/s"
            dataKey="vibration"
            color="#a78bfa"
            warnLine={t.vibration_warning}
            critLine={t.vibration_critical}
            data={chartData}
          />
          <MetricChart
            title="Pressure"
            unit="bar"
            dataKey="pressure"
            color="#34d399"
            warnLine={t.pressure_warning}
            critLine={t.pressure_critical}
            data={chartData}
          />
          <MetricChart
            title="Spindle / Motor Speed"
            unit="RPM"
            dataKey="rpm"
            color="#fbbf24"
            minWarnLine={t.rpm_min_warning}
            warnLine={t.rpm_max_warning}
            critLine={t.rpm_max_critical}
            data={chartData}
          />
        </div>
      )}

      <div className="grid grid-cols-1 gap-6 lg:grid-cols-2">
        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <h2 className="text-sm font-semibold text-slate-200">
            Recent Machine Alerts
          </h2>
          {machineAlerts.length === 0 ? (
            <p className="mt-4 text-xs text-slate-400">
              No alerts recorded for {machine.id}.
            </p>
          ) : (
            <div className="mt-3 divide-y divide-slate-800 text-xs">
              {machineAlerts.map((a) => (
                <div key={a.id} className="py-2.5 flex items-center justify-between gap-2">
                  <div>
                    <div className="flex items-center gap-2">
                      <HealthBadge state={a.severity} />
                      <span className="font-mono text-slate-300">{a.metric}</span>
                    </div>
                    <p className="mt-1 text-slate-300">{a.message}</p>
                  </div>
                  <span
                    className="shrink-0 text-slate-400"
                    title={formatAbsoluteTime(a.triggered_at)}
                  >
                    {formatRelativeTime(a.triggered_at)}
                  </span>
                </div>
              ))}
            </div>
          )}
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <h2 className="text-sm font-semibold text-slate-200">
            Recent Readings (Latest 15)
          </h2>
          <div className="mt-3 overflow-x-auto">
            <table className="w-full text-left text-xs">
              <thead className="border-b border-slate-800 text-slate-400">
                <tr>
                  <th className="py-2 pr-3">Time</th>
                  <th className="py-2 pr-3">Temp (°C)</th>
                  <th className="py-2 pr-3">Vib (mm/s)</th>
                  <th className="py-2 pr-3">Press (bar)</th>
                  <th className="py-2">RPM</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800/70 font-mono">
                {[...readings]
                  .slice(-15)
                  .reverse()
                  .map((r) => (
                    <tr key={r.id}>
                      <td
                        className="py-1.5 pr-3 text-slate-400"
                        title={formatAbsoluteTime(r.timestamp_ms)}
                      >
                        {formatShortClock(r.timestamp_ms)}
                      </td>
                      <td className="py-1.5 pr-3">{r.temperature.toFixed(1)}</td>
                      <td className="py-1.5 pr-3">{r.vibration.toFixed(2)}</td>
                      <td className="py-1.5 pr-3">{r.pressure.toFixed(1)}</td>
                      <td className="py-1.5">{Math.round(r.rpm)}</td>
                    </tr>
                  ))}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  );
};
