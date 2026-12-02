import type { HealthState } from '../types/orvex';

export function formatRelativeTime(timestampMs: number, nowMs: number = Date.now()): string {
  if (!timestampMs || timestampMs <= 0) {
    return 'Never';
  }
  const diffSec = Math.max(0, Math.floor((nowMs - timestampMs) / 1000));
  if (diffSec < 2) return 'Just now';
  if (diffSec < 60) return `${diffSec}s ago`;
  const diffMin = Math.floor(diffSec / 60);
  if (diffMin < 60) return `${diffMin}m ago`;
  const diffHr = Math.floor(diffMin / 60);
  if (diffHr < 24) return `${diffHr}h ago`;
  const diffDays = Math.floor(diffHr / 24);
  return `${diffDays}d ago`;
}

export function formatAbsoluteTime(timestampMs: number): string {
  if (!timestampMs || timestampMs <= 0) {
    return 'N/A';
  }
  return new Date(timestampMs).toLocaleString();
}

export function formatShortClock(timestampMs: number): string {
  if (!timestampMs || timestampMs <= 0) return '';
  return new Date(timestampMs).toLocaleTimeString([], {
    hour12: false,
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit',
  });
}

export function healthRank(state: HealthState): number {
  switch (state) {
    case 'Critical':
      return 0;
    case 'Warning':
      return 1;
    case 'Offline':
      return 2;
    case 'Normal':
      return 3;
  }
}

export const HEALTH_STYLE: Record<
  HealthState,
  { badge: string; border: string; text: string; dot: string; chart: string }
> = {
  Normal: {
    badge: 'bg-emerald-500/15 text-emerald-300 border-emerald-500/40',
    border: 'border-emerald-500/30 hover:border-emerald-400/60',
    text: 'text-emerald-400',
    dot: 'bg-emerald-400',
    chart: '#10b981',
  },
  Warning: {
    badge: 'bg-amber-500/15 text-amber-300 border-amber-500/40',
    border: 'border-amber-500/40 hover:border-amber-400/70',
    text: 'text-amber-400',
    dot: 'bg-amber-400',
    chart: '#f59e0b',
  },
  Critical: {
    badge: 'bg-rose-500/20 text-rose-200 border-rose-500/60',
    border: 'border-rose-500/60 hover:border-rose-400',
    text: 'text-rose-400',
    dot: 'bg-rose-500',
    chart: '#f43f5e',
  },
  Offline: {
    badge: 'bg-slate-700/40 text-slate-300 border-slate-600/60',
    border: 'border-slate-700/80 hover:border-slate-500',
    text: 'text-slate-400',
    dot: 'bg-slate-500',
    chart: '#64748b',
  },
};
