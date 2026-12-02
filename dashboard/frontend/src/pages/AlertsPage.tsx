import React, { useMemo, useState } from 'react';
import { useMutation } from '@tanstack/react-query';
import { Check } from 'lucide-react';
import { apiClient } from '../api/client';
import { useOrvexStream } from '../hooks/useOrvexStream';
import { HealthBadge } from '../components/HealthBadge';
import { EmptyState } from '../components/States';
import { formatAbsoluteTime, formatRelativeTime } from '../utils/format';

export const AlertsPage: React.FC = () => {
  const { alerts, markAlertAcknowledged } = useOrvexStream();
  const [showActiveOnly, setShowActiveOnly] = useState(true);
  const [severityFilter, setSeverityFilter] = useState<'All' | 'Critical' | 'Warning'>('All');

  const ackMutation = useMutation({
    mutationFn: (alertId: number) => apiClient.ackAlert(alertId),
    onSuccess: (data) => {
      markAlertAcknowledged(data.alert_id, data.acknowledged_at);
    },
  });

  const filtered = useMemo(
    () =>
      alerts.filter((a) => {
        if (showActiveOnly && a.resolved_at > 0) return false;
        if (severityFilter !== 'All' && a.severity !== severityFilter) {
          return false;
        }
        return true;
      }),
    [alerts, showActiveOnly, severityFilter],
  );

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-center justify-between gap-3 rounded-xl border border-slate-800 bg-slate-900/70 p-4">
        <div className="flex items-center gap-2">
          <button
            type="button"
            onClick={() => setShowActiveOnly(true)}
            className={`rounded-lg px-3 py-1.5 text-xs font-semibold ${
              showActiveOnly
                ? 'bg-sky-500/20 text-sky-300 border border-sky-500/40'
                : 'bg-slate-950/60 text-slate-400 border border-slate-800'
            }`}
          >
            Active Only
          </button>
          <button
            type="button"
            onClick={() => setShowActiveOnly(false)}
            className={`rounded-lg px-3 py-1.5 text-xs font-semibold ${
              !showActiveOnly
                ? 'bg-sky-500/20 text-sky-300 border border-sky-500/40'
                : 'bg-slate-950/60 text-slate-400 border border-slate-800'
            }`}
          >
            All Alerts
          </button>
        </div>

        <div className="flex items-center gap-1.5">
          {(['All', 'Critical', 'Warning'] as const).map((sev) => (
            <button
              key={sev}
              type="button"
              onClick={() => setSeverityFilter(sev)}
              className={`rounded-lg px-3 py-1.5 text-xs font-semibold ${
                severityFilter === sev
                  ? 'bg-slate-800 text-slate-100 border border-slate-600'
                  : 'bg-slate-950/60 text-slate-400 border border-slate-800'
              }`}
            >
              {sev}
            </button>
          ))}
        </div>
      </div>

      {filtered.length === 0 ? (
        <EmptyState
          title="No alerts match the current filter"
          description="When thresholds or rising trends are breached, alerts will appear here in real time."
        />
      ) : (
        <div className="overflow-x-auto rounded-xl border border-slate-800 bg-slate-900/70">
          <table className="w-full text-left text-xs">
            <thead className="border-b border-slate-800 bg-slate-950/60 text-slate-400 uppercase tracking-wider">
              <tr>
                <th className="px-4 py-3">ID</th>
                <th className="px-4 py-3">Severity</th>
                <th className="px-4 py-3">Machine</th>
                <th className="px-4 py-3">Metric</th>
                <th className="px-4 py-3">Message</th>
                <th className="px-4 py-3">Triggered</th>
                <th className="px-4 py-3">Status</th>
                <th className="px-4 py-3 text-right">Action</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-800/80">
              {filtered.map((a) => {
                const statusLabel =
                  a.resolved_at > 0
                    ? 'Resolved'
                    : a.acknowledged
                      ? 'Acknowledged'
                      : 'Active';
                const statusClass =
                  a.resolved_at > 0
                    ? 'text-slate-400'
                    : a.acknowledged
                      ? 'text-emerald-400'
                      : 'text-amber-300 font-semibold';

                return (
                  <tr key={a.id} className="hover:bg-slate-800/30">
                    <td className="px-4 py-3 font-mono text-slate-400">
                      #{a.id}
                    </td>
                    <td className="px-4 py-3">
                      <HealthBadge state={a.severity} />
                    </td>
                    <td className="px-4 py-3 font-mono font-bold text-slate-200">
                      {a.machine_id}
                    </td>
                    <td className="px-4 py-3 font-mono text-slate-300">
                      {a.metric}
                    </td>
                    <td className="px-4 py-3 text-slate-200">{a.message}</td>
                    <td
                      className="px-4 py-3 text-slate-400 whitespace-nowrap"
                      title={formatAbsoluteTime(a.triggered_at)}
                    >
                      {formatRelativeTime(a.triggered_at)}
                    </td>
                    <td className={`px-4 py-3 ${statusClass}`}>{statusLabel}</td>
                    <td className="px-4 py-3 text-right">
                      {!a.acknowledged && a.resolved_at === 0 ? (
                        <button
                          type="button"
                          disabled={ackMutation.isPending}
                          onClick={() => ackMutation.mutate(a.id)}
                          className="inline-flex items-center gap-1 rounded-lg border border-sky-500/40 bg-sky-500/15 px-2.5 py-1 text-xs font-semibold text-sky-300 hover:bg-sky-500/25 disabled:opacity-50"
                        >
                          <Check className="h-3.5 w-3.5" />
                          <span>Acknowledge</span>
                        </button>
                      ) : (
                        <span className="text-slate-500">—</span>
                      )}
                    </td>
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>
      )}
    </div>
  );
};
