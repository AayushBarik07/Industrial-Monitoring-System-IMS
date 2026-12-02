import React from 'react';
import { NavLink } from 'react-router-dom';
import {
  Activity,
  Bell,
  Cpu,
  Gauge,
  LayoutDashboard,
  Sliders,
} from 'lucide-react';
import { useOrvexStream } from '../hooks/useOrvexStream';

interface HeaderProps {
  simControlEnabled: boolean;
}

export const Header: React.FC<HeaderProps> = ({ simControlEnabled }) => {
  const { connectionStatus, stats } = useOrvexStream();

  const connClasses =
    connectionStatus === 'Live'
      ? 'bg-emerald-500/15 text-emerald-300 border-emerald-500/40'
      : connectionStatus === 'Reconnecting'
        ? 'bg-amber-500/15 text-amber-300 border-amber-500/40'
        : 'bg-rose-500/15 text-rose-300 border-rose-500/40';

  const dotClasses =
    connectionStatus === 'Live'
      ? 'bg-emerald-400 animate-pulse'
      : connectionStatus === 'Reconnecting'
        ? 'bg-amber-400 animate-ping'
        : 'bg-rose-500';

  const navItems = [
    { to: '/', label: 'Overview', icon: LayoutDashboard },
    { to: '/machines', label: 'Machines', icon: Cpu },
    {
      to: '/alerts',
      label: 'Alerts',
      icon: Bell,
      badge: stats.active_alerts_total,
    },
    { to: '/performance', label: 'Performance', icon: Gauge },
    ...(simControlEnabled
      ? [{ to: '/simulator', label: 'Simulator', icon: Sliders }]
      : []),
  ];

  return (
    <header className="sticky top-0 z-30 border-b border-slate-800 bg-slate-950/90 backdrop-blur">
      <div className="mx-auto flex max-w-7xl flex-wrap items-center justify-between gap-3 px-4 py-3">
        <div className="flex items-center gap-3">
          <div className="flex h-9 w-9 items-center justify-center rounded-lg bg-sky-500/15 border border-sky-500/30 text-sky-400">
            <Activity className="h-5 w-5" aria-hidden="true" />
          </div>
          <div>
            <div className="flex items-center gap-2">
              <span className="text-base font-bold tracking-wider text-slate-100">
                ORVEX
              </span>
              <span className="hidden rounded bg-slate-800 px-1.5 py-0.5 text-[10px] font-semibold uppercase tracking-wider text-slate-400 sm:inline">
                Control Room
              </span>
            </div>
            <p className="text-xs text-slate-400">
              Industrial Equipment Monitoring &amp; Fault Detection
            </p>
          </div>
        </div>

        <nav className="flex flex-wrap items-center gap-1" aria-label="Primary">
          {navItems.map(({ to, label, icon: Icon, badge }) => (
            <NavLink
              key={to}
              to={to}
              end={to === '/'}
              className={({ isActive }) =>
                `inline-flex items-center gap-1.5 rounded-lg px-3 py-1.5 text-sm font-medium transition-colors ${
                  isActive
                    ? 'bg-slate-800 text-sky-300 border border-slate-700'
                    : 'text-slate-400 hover:bg-slate-900 hover:text-slate-200 border border-transparent'
                }`
              }
            >
              <Icon className="h-4 w-4" aria-hidden="true" />
              <span>{label}</span>
              {badge !== undefined && badge > 0 && (
                <span className="ml-0.5 rounded-full bg-rose-500/25 px-1.5 py-0.5 text-[11px] font-semibold text-rose-300">
                  {badge}
                </span>
              )}
            </NavLink>
          ))}
        </nav>

        <div
          className={`inline-flex items-center gap-2 rounded-full border px-3 py-1 text-xs font-semibold ${connClasses}`}
          role="status"
          aria-live="polite"
        >
          <span className={`h-2 w-2 rounded-full ${dotClasses}`} />
          <span>{connectionStatus}</span>
        </div>
      </div>
    </header>
  );
};
