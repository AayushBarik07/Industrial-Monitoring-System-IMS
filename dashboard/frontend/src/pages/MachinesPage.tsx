import React, { useEffect, useMemo, useState } from 'react';
import { useNavigate } from 'react-router-dom';
import { Search } from 'lucide-react';
import { useOrvexStream } from '../hooks/useOrvexStream';
import type { HealthState } from '../types/orvex';
import { healthRank } from '../utils/format';
import { MachineCard } from '../components/MachineCard';
import { EmptyState } from '../components/States';

const FILTER_OPTIONS: Array<'All' | HealthState> = [
  'All',
  'Critical',
  'Warning',
  'Normal',
  'Offline',
];

export const MachinesPage: React.FC = () => {
  const { machines, machineHistory } = useOrvexStream();
  const navigate = useNavigate();

  const [filter, setFilter] = useState<'All' | HealthState>('All');
  const [search, setSearch] = useState('');
  const [sortBySeverity, setSortBySeverity] = useState(true);
  const [nowMs, setNowMs] = useState(() => Date.now());

  useEffect(() => {
    const timer = window.setInterval(() => setNowMs(Date.now()), 1000);
    return () => window.clearInterval(timer);
  }, []);

  const filtered = useMemo(() => {
    const q = search.trim().toLowerCase();
    const list = machines.filter((m) => {
      if (filter !== 'All' && m.health_state !== filter) return false;
      if (
        q &&
        !m.id.toLowerCase().includes(q) &&
        !m.name.toLowerCase().includes(q)
      ) {
        return false;
      }
      return true;
    });

    if (sortBySeverity) {
      return [...list].sort(
        (a, b) =>
          healthRank(a.health_state) - healthRank(b.health_state) ||
          a.id.localeCompare(b.id),
      );
    }
    return list;
  }, [machines, filter, search, sortBySeverity]);

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-center justify-between gap-3 rounded-xl border border-slate-800 bg-slate-900/70 p-4">
        <div className="flex flex-wrap items-center gap-1.5">
          {FILTER_OPTIONS.map((opt) => (
            <button
              key={opt}
              type="button"
              onClick={() => setFilter(opt)}
              className={`rounded-lg px-3 py-1.5 text-xs font-semibold transition-colors ${
                filter === opt
                  ? 'bg-sky-500/20 text-sky-300 border border-sky-500/40'
                  : 'bg-slate-950/60 text-slate-400 border border-slate-800 hover:text-slate-200'
              }`}
            >
              {opt}
            </button>
          ))}
        </div>

        <div className="flex flex-wrap items-center gap-3">
          <div className="relative">
            <Search className="pointer-events-none absolute left-2.5 top-2 h-4 w-4 text-slate-500" />
            <input
              type="search"
              value={search}
              onChange={(e) => setSearch(e.target.value)}
              placeholder="Search ID or name..."
              aria-label="Search machines by ID or name"
              className="rounded-lg border border-slate-800 bg-slate-950 pl-8 pr-3 py-1.5 text-xs text-slate-100 placeholder-slate-500 focus:border-sky-500 focus:outline-none"
            />
          </div>

          <label className="inline-flex items-center gap-2 text-xs text-slate-300 cursor-pointer">
            <input
              type="checkbox"
              checked={sortBySeverity}
              onChange={(e) => setSortBySeverity(e.target.checked)}
              className="rounded border-slate-700 bg-slate-900 text-sky-500 focus:ring-sky-500"
            />
            <span>Sort by severity</span>
          </label>
        </div>
      </div>

      {filtered.length === 0 ? (
        <EmptyState
          title="No matching machines"
          description={
            machines.length === 0
              ? 'No machines found in the ORVEX database yet. Start the C++ server and simulator.'
              : 'Adjust your health filter or search query.'
          }
        />
      ) : (
        <div className="grid grid-cols-1 gap-4 sm:grid-cols-2 lg:grid-cols-3 xl:grid-cols-4">
          {filtered.map((m) => (
            <MachineCard
              key={m.id}
              machine={m}
              history={machineHistory[m.id] ?? []}
              nowMs={nowMs}
              onSelect={(id) => navigate(`/machines/${id}`)}
            />
          ))}
        </div>
      )}
    </div>
  );
};
