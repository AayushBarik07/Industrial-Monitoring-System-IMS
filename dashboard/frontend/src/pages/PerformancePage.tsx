import React from 'react';
import { useQuery } from '@tanstack/react-query';
import {
  Area,
  AreaChart,
  CartesianGrid,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from 'recharts';
import { apiClient } from '../api/client';
import { useOrvexStream } from '../hooks/useOrvexStream';
import { formatShortClock } from '../utils/format';

export const PerformancePage: React.FC = () => {
  const { stats, statsHistory, alerts } = useOrvexStream();
  const healthQuery = useQuery({
    queryKey: ['bridge-health'],
    queryFn: apiClient.getHealth,
    refetchInterval: 5000,
  });

  const chartData = statsHistory.map((p) => ({
    time: formatShortClock(p.timestamp_ms),
    rps: p.readings_per_sec,
  }));

  const health = healthQuery.data;

  return (
    <div className="space-y-6">
      <div className="grid grid-cols-1 gap-4 sm:grid-cols-2 lg:grid-cols-4">
        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="text-xs text-slate-400">Current Ingestion Rate</div>
          <div className="mt-2 font-mono text-2xl font-bold text-sky-400">
            {stats.readings_per_sec.toFixed(1)} readings/sec
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="text-xs text-slate-400">Stored Sensor Readings</div>
          <div className="mt-2 font-mono text-2xl font-bold text-slate-100">
            {stats.total_readings.toLocaleString()}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="text-xs text-slate-400">Stored Alerts (Recent)</div>
          <div className="mt-2 font-mono text-2xl font-bold text-slate-100">
            {alerts.length}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="text-xs text-slate-400">SQLite Bridge Status</div>
          <div className="mt-2 font-mono text-lg font-bold text-emerald-400">
            {health ? `${health.status.toUpperCase()} (RO)` : 'Checking...'}
          </div>
          {health && (
            <p className="mt-1 truncate text-[11px] text-slate-500" title={health.db_path}>
              {health.db_path}
            </p>
          )}
        </div>
      </div>

      <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-5">
        <h2 className="text-sm font-semibold text-slate-200">
          Readings / Second (Rolling 5-Minute Window)
        </h2>
        <div className="mt-4 h-72">
          <ResponsiveContainer width="100%" height="100%">
            <AreaChart data={chartData}>
              <CartesianGrid strokeDasharray="3 3" stroke="#1e293b" />
              <XAxis
                dataKey="time"
                tick={{ fontSize: 11, fill: '#94a3b8' }}
                minTickGap={30}
              />
              <YAxis tick={{ fontSize: 11, fill: '#94a3b8' }} width={48} />
              <Tooltip
                contentStyle={{
                  backgroundColor: '#0f172a',
                  borderColor: '#334155',
                  borderRadius: '0.5rem',
                  fontSize: '12px',
                  color: '#f1f5f9',
                }}
              />
              <Area
                type="monotone"
                dataKey="rps"
                stroke="#38bdf8"
                fill="#0284c7"
                fillOpacity={0.2}
                strokeWidth={2}
                isAnimationActive={false}
              />
            </AreaChart>
          </ResponsiveContainer>
        </div>
      </div>
    </div>
  );
};
