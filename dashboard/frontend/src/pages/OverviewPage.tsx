import React from 'react';
import { useNavigate } from 'react-router-dom';
import { Cell, Pie, PieChart, ResponsiveContainer, Tooltip } from 'recharts';
import { Activity, AlertTriangle, Cpu, Database } from 'lucide-react';
import { useOrvexStream } from '../hooks/useOrvexStream';
import { HealthBadge } from '../components/HealthBadge';
import { EmptyState } from '../components/States';
import { formatAbsoluteTime, formatRelativeTime } from '../utils/format';

const DONUT_COLORS: Record<string, string> = {
  Normal: '#10b981',
  Warning: '#f59e0b',
  Critical: '#f43f5e',
  Offline: '#64748b',
};

export const OverviewPage: React.FC = () => {
  const { stats, machines, alerts } = useOrvexStream();
  const navigate = useNavigate();

  const normal = stats.machines_by_health.Normal ?? 0;
  const warning = stats.machines_by_health.Warning ?? 0;
  const critical = stats.machines_by_health.Critical ?? 0;
  const offline = stats.machines_by_health.Offline ?? 0;

  const donutData = [
    { name: 'Normal', value: normal },
    { name: 'Warning', value: warning },
    { name: 'Critical', value: critical },
    { name: 'Offline', value: offline },
  ].filter((d) => d.value > 0);

  const activeAlerts = alerts.filter((a) => a.resolved_at === 0).slice(0, 6);

  return (
    <div className="space-y-6">
      <div className="grid grid-cols-2 gap-4 sm:grid-cols-4 lg:grid-cols-7">
        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Total Machines</span>
            <Cpu className="h-4 w-4 text-sky-400" />
          </div>
          <div className="mt-2 font-mono text-2xl font-bold text-slate-100">
            {stats.total_machines}
          </div>
        </div>

        <div className="rounded-xl border border-emerald-500/30 bg-emerald-950/20 p-4">
          <div className="text-xs text-emerald-300">Normal</div>
          <div className="mt-2 font-mono text-2xl font-bold text-emerald-400">
            {normal}
          </div>
        </div>

        <div className="rounded-xl border border-amber-500/30 bg-amber-950/20 p-4">
          <div className="text-xs text-amber-300">Warning</div>
          <div className="mt-2 font-mono text-2xl font-bold text-amber-400">
            {warning}
          </div>
        </div>

        <div className="rounded-xl border border-rose-500/40 bg-rose-950/25 p-4">
          <div className="text-xs text-rose-300">Critical</div>
          <div className="mt-2 font-mono text-2xl font-bold text-rose-400">
            {critical}
          </div>
        </div>

        <div className="rounded-xl border border-slate-700 bg-slate-900/50 p-4">
          <div className="text-xs text-slate-400">Offline</div>
          <div className="mt-2 font-mono text-2xl font-bold text-slate-300">
            {offline}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Active Alerts</span>
            <AlertTriangle className="h-4 w-4 text-rose-400" />
          </div>
          <div className="mt-2 font-mono text-2xl font-bold text-slate-100">
            {stats.active_alerts_total}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-4 col-span-2 sm:col-span-1">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Ingestion</span>
            <Activity className="h-4 w-4 text-sky-400" />
          </div>
          <div className="mt-2 font-mono text-xl font-bold text-sky-300">
            {stats.readings_per_sec.toFixed(1)}/s
          </div>
          <div className="mt-0.5 flex items-center gap-1 text-[11px] text-slate-400">
            <Database className="h-3 w-3" />
            <span>{stats.total_readings.toLocaleString()} rows</span>
          </div>
        </div>
      </div>

      <div className="grid grid-cols-1 gap-6 lg:grid-cols-3">
        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-5">
          <h2 className="text-sm font-semibold text-slate-200">
            Fleet Health Distribution
          </h2>
          {donutData.length === 0 ? (
            <div className="mt-6">
              <EmptyState
                title="No machines registered"
                description="Start the ORVEX C++ server and simulator to see live fleet health."
              />
            </div>
          ) : (
            <div className="mt-4 h-64">
              <ResponsiveContainer width="100%" height="100%">
                <PieChart>
                  <Pie
                    data={donutData}
                    dataKey="value"
                    nameKey="name"
                    innerRadius={58}
                    outerRadius={88}
                    paddingAngle={3}
                    isAnimationActive={false}
                  >
                    {donutData.map((entry) => (
                      <Cell
                        key={entry.name}
                        fill={DONUT_COLORS[entry.name] ?? '#64748b'}
                      />
                    ))}
                  </Pie>
                  <Tooltip
                    contentStyle={{
                      backgroundColor: '#0f172a',
                      borderColor: '#334155',
                      borderRadius: '0.5rem',
                      color: '#f1f5f9',
                      fontSize: '12px',
                    }}
                  />
                </PieChart>
              </ResponsiveContainer>
            </div>
          )}
        </div>

        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-5 lg:col-span-2">
          <div className="flex items-center justify-between">
            <h2 className="text-sm font-semibold text-slate-200">
              Active Alerts ({stats.active_alerts_total})
            </h2>
            <button
              type="button"
              onClick={() => navigate('/alerts')}
              className="text-xs font-medium text-sky-400 hover:text-sky-300"
            >
              View all alerts &rarr;
            </button>
          </div>

          {activeAlerts.length === 0 ? (
            <div className="mt-6">
              <EmptyState
                title="All systems nominal"
                description="No active faults or warnings detected across registered machines."
              />
            </div>
          ) : (
            <div className="mt-4 divide-y divide-slate-800">
              {activeAlerts.map((a) => (
                <button
                  key={a.id}
                  type="button"
                  onClick={() => navigate(`/machines/${a.machine_id}`)}
                  className="flex w-full items-center justify-between gap-4 py-3 text-left hover:bg-slate-800/40 px-2 rounded-lg transition-colors"
                >
                  <div className="min-w-0 flex-1">
                    <div className="flex items-center gap-2">
                      <HealthBadge state={a.severity} />
                      <span className="font-mono text-xs font-bold text-slate-200">
                        {a.machine_id}
                      </span>
                      <span className="text-xs text-slate-400">{a.metric}</span>
                    </div>
                    <p className="mt-1 truncate text-xs text-slate-300">
                      {a.message}
                    </p>
                  </div>
                  <span
                    className="shrink-0 text-xs text-slate-400"
                    title={formatAbsoluteTime(a.triggered_at)}
                  >
                    {formatRelativeTime(a.triggered_at)}
                  </span>
                </button>
              ))}
            </div>
          )}
        </div>
      </div>

      {machines.length > 0 && (
        <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-5">
          <div className="flex items-center justify-between">
            <h2 className="text-sm font-semibold text-slate-200">
              Quick Machine Status
            </h2>
            <button
              type="button"
              onClick={() => navigate('/machines')}
              className="text-xs font-medium text-sky-400 hover:text-sky-300"
            >
              Open Machine Monitor &rarr;
            </button>
          </div>
          <div className="mt-3 flex flex-wrap gap-2">
            {machines.map((m) => (
              <button
                key={m.id}
                type="button"
                onClick={() => navigate(`/machines/${m.id}`)}
                className="flex items-center gap-2 rounded-lg border border-slate-800 bg-slate-950/70 px-3 py-2 text-xs hover:border-slate-600"
              >
                <span className="font-mono font-bold text-slate-200">
                  {m.id}
                </span>
                <HealthBadge state={m.health_state} />
              </button>
            ))}
          </div>
        </div>
      )}
    </div>
  );
};
