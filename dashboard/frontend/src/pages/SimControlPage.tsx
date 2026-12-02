import React, { useState } from 'react';
import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { Play, RotateCw, Square } from 'lucide-react';
import { apiClient } from '../api/client';
import type { FaultType } from '../types/orvex';
import { ErrorState, LoadingSkeleton } from '../components/States';

const FAULT_OPTIONS: Array<'' | FaultType> = [
  '',
  'overheat',
  'vibration',
  'pressure',
  'stall',
];

export const SimControlPage: React.FC = () => {
  const qc = useQueryClient();
  const statusQuery = useQuery({
    queryKey: ['sim-status'],
    queryFn: apiClient.getSimStatus,
    refetchInterval: 3000,
  });

  const [machines, setMachines] = useState(6);
  const [intervalMs, setIntervalMs] = useState(500);
  const [faults, setFaults] = useState<Record<string, FaultType>>({
    'M-3': 'overheat',
  });

  const startMutation = useMutation({
    mutationFn: () => apiClient.startSim({ machines, interval_ms: intervalMs, faults }),
    onSuccess: () => qc.invalidateQueries({ queryKey: ['sim-status'] }),
  });

  const restartMutation = useMutation({
    mutationFn: () => apiClient.restartSim({ machines, interval_ms: intervalMs, faults }),
    onSuccess: () => qc.invalidateQueries({ queryKey: ['sim-status'] }),
  });

  const stopMutation = useMutation({
    mutationFn: () => apiClient.stopSim(),
    onSuccess: () => qc.invalidateQueries({ queryKey: ['sim-status'] }),
  });

  if (statusQuery.isLoading) return <LoadingSkeleton rows={2} />;
  if (statusQuery.isError) {
    return (
      <ErrorState
        message={(statusQuery.error as Error).message}
        onRetry={() => statusQuery.refetch()}
      />
    );
  }

  const sim = statusQuery.data;

  return (
    <div className="space-y-6">
      <div className="rounded-xl border border-slate-800 bg-slate-900/70 p-5">
        <div className="flex flex-wrap items-center justify-between gap-4">
          <div>
            <h2 className="text-base font-semibold text-slate-100">
              Simulator Control (`orvex_sim`)
            </h2>
            <p className="mt-1 text-xs text-slate-400">
              Status:{' '}
              <span
                className={
                  sim?.running ? 'text-emerald-400 font-semibold' : 'text-slate-400'
                }
              >
                {sim?.running ? `Running (PID ${sim.pid})` : 'Stopped'}
              </span>
            </p>
          </div>

          <div className="flex items-center gap-2">
            <button
              type="button"
              onClick={() => startMutation.mutate()}
              className="inline-flex items-center gap-1.5 rounded-lg bg-emerald-600 px-3 py-1.5 text-xs font-semibold text-white hover:bg-emerald-500"
            >
              <Play className="h-3.5 w-3.5" /> Start
            </button>
            <button
              type="button"
              onClick={() => restartMutation.mutate()}
              className="inline-flex items-center gap-1.5 rounded-lg bg-sky-600 px-3 py-1.5 text-xs font-semibold text-white hover:bg-sky-500"
            >
              <RotateCw className="h-3.5 w-3.5" /> Restart
            </button>
            <button
              type="button"
              onClick={() => stopMutation.mutate()}
              className="inline-flex items-center gap-1.5 rounded-lg bg-rose-600 px-3 py-1.5 text-xs font-semibold text-white hover:bg-rose-500"
            >
              <Square className="h-3.5 w-3.5" /> Stop
            </button>
          </div>
        </div>

        <div className="mt-5 grid grid-cols-1 gap-4 sm:grid-cols-2">
          <label className="block text-xs">
            <span className="text-slate-400">Simulated Machines (1–100)</span>
            <input
              type="number"
              min={1}
              max={100}
              value={machines}
              onChange={(e) => setMachines(Number(e.target.value))}
              className="mt-1 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-slate-100"
            />
          </label>
          <label className="block text-xs">
            <span className="text-slate-400">Tick Interval (ms)</span>
            <input
              type="number"
              min={50}
              max={10000}
              value={intervalMs}
              onChange={(e) => setIntervalMs(Number(e.target.value))}
              className="mt-1 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-slate-100"
            />
          </label>
        </div>

        <div className="mt-5">
          <h3 className="text-xs font-semibold uppercase tracking-wider text-slate-400">
            Per-Machine Fault Injection (Applied on Start/Restart)
          </h3>
          <div className="mt-2 grid grid-cols-2 gap-2 sm:grid-cols-3 md:grid-cols-6">
            {Array.from({ length: Math.min(machines, 24) }).map((_, idx) => {
              const mid = `M-${idx + 1}`;
              return (
                <label
                  key={mid}
                  className="rounded-lg border border-slate-800 bg-slate-950 p-2 text-xs"
                >
                  <span className="font-mono font-bold text-slate-200">{mid}</span>
                  <select
                    value={faults[mid] ?? ''}
                    onChange={(e) => {
                      const val = e.target.value as '' | FaultType;
                      setFaults((prev) => {
                        const next = { ...prev };
                        if (!val) delete next[mid];
                        else next[mid] = val;
                        return next;
                      });
                    }}
                    className="mt-1 w-full rounded border border-slate-700 bg-slate-900 px-1.5 py-1 text-xs text-slate-100"
                  >
                    {FAULT_OPTIONS.map((opt) => (
                      <option key={opt} value={opt}>
                        {opt || 'normal'}
                      </option>
                    ))}
                  </select>
                </label>
              );
            })}
          </div>
        </div>
      </div>
    </div>
  );
};
