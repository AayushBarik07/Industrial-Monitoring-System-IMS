import React from 'react';
import { Line, LineChart, ResponsiveContainer } from 'recharts';
import type { Machine, SensorReading } from '../types/orvex';
import {
  HEALTH_STYLE,
  formatAbsoluteTime,
  formatRelativeTime,
} from '../utils/format';
import { HealthBadge } from './HealthBadge';

interface MachineCardProps {
  machine: Machine;
  history: SensorReading[];
  nowMs: number;
  onSelect: (id: string) => void;
}

export const MachineCard: React.FC<MachineCardProps> = React.memo(
  ({ machine, history, nowMs, onSelect }) => {
    const style = HEALTH_STYLE[machine.health_state] ?? HEALTH_STYLE.Offline;
    const latest = machine.latest_reading;

    const sparkData =
      history.length > 0
        ? history.slice(-24).map((r) => ({ temp: r.temperature }))
        : latest
          ? [{ temp: latest.temperature }]
          : [];

    return (
      <button
        type="button"
        onClick={() => onSelect(machine.id)}
        className={`group flex flex-col justify-between rounded-xl border bg-slate-900/70 p-4 text-left transition-all focus:outline-none focus:ring-2 focus:ring-sky-500 ${style.border}`}
      >
        <div>
          <div className="flex items-start justify-between gap-2">
            <div>
              <div className="flex items-center gap-2">
                <span className="font-mono text-sm font-bold text-slate-100">
                  {machine.id}
                </span>
                <span className="text-xs text-slate-400">
                  {machine.location || 'Unassigned'}
                </span>
              </div>
              <h3 className="mt-0.5 text-sm font-semibold text-slate-200 group-hover:text-sky-300">
                {machine.name}
              </h3>
              <p className="text-xs text-slate-500">{machine.type}</p>
            </div>
            <HealthBadge state={machine.health_state} />
          </div>

          <div className="mt-3 grid grid-cols-2 gap-2 text-xs">
            <div className="rounded-lg bg-slate-950/70 px-2.5 py-2 border border-slate-800/80">
              <div className="text-slate-400">Temperature</div>
              <div className="mt-0.5 font-mono text-sm font-semibold text-slate-100">
                {latest ? `${latest.temperature.toFixed(1)} °C` : '—'}
              </div>
            </div>
            <div className="rounded-lg bg-slate-950/70 px-2.5 py-2 border border-slate-800/80">
              <div className="text-slate-400">Vibration</div>
              <div className="mt-0.5 font-mono text-sm font-semibold text-slate-100">
                {latest ? `${latest.vibration.toFixed(2)} mm/s` : '—'}
              </div>
            </div>
            <div className="rounded-lg bg-slate-950/70 px-2.5 py-2 border border-slate-800/80">
              <div className="text-slate-400">Pressure</div>
              <div className="mt-0.5 font-mono text-sm font-semibold text-slate-100">
                {latest ? `${latest.pressure.toFixed(1)} bar` : '—'}
              </div>
            </div>
            <div className="rounded-lg bg-slate-950/70 px-2.5 py-2 border border-slate-800/80">
              <div className="text-slate-400">RPM</div>
              <div className="mt-0.5 font-mono text-sm font-semibold text-slate-100">
                {latest ? `${Math.round(latest.rpm)} RPM` : '—'}
              </div>
            </div>
          </div>
        </div>

        <div className="mt-3 flex items-center justify-between gap-2 pt-2 border-t border-slate-800/80">
          <div className="h-8 w-28">
            {sparkData.length > 1 ? (
              <ResponsiveContainer width="100%" height="100%">
                <LineChart data={sparkData}>
                  <Line
                    type="monotone"
                    dataKey="temp"
                    stroke={style.chart}
                    strokeWidth={1.75}
                    dot={false}
                    isAnimationActive={false}
                  />
                </LineChart>
              </ResponsiveContainer>
            ) : (
              <span className="text-[11px] text-slate-600">No trend yet</span>
            )}
          </div>
          <span
            className="text-xs text-slate-400"
            title={formatAbsoluteTime(machine.last_seen_at)}
          >
            {formatRelativeTime(machine.last_seen_at, nowMs)}
          </span>
        </div>
      </button>
    );
  },
);

MachineCard.displayName = 'MachineCard';
