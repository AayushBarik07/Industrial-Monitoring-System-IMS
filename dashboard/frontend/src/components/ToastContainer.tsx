import React from 'react';
import { OctagonAlert, AlertTriangle, X } from 'lucide-react';
import { useOrvexStream } from '../hooks/useOrvexStream';

export const ToastContainer: React.FC = () => {
  const { toasts, dismissToast } = useOrvexStream();
  if (toasts.length === 0) return null;

  return (
    <div
      className="fixed bottom-4 right-4 z-50 flex w-80 flex-col gap-2"
      aria-live="assertive"
    >
      {toasts.map((t) => {
        const isCrit = t.severity === 'Critical';
        return (
          <div
            key={t.id}
            className={`flex items-start gap-2.5 rounded-xl border p-3 shadow-lg backdrop-blur transition-all ${
              isCrit
                ? 'border-rose-500/60 bg-rose-950/90 text-rose-100'
                : 'border-amber-500/60 bg-amber-950/90 text-amber-100'
            }`}
          >
            {isCrit ? (
              <OctagonAlert className="mt-0.5 h-4 w-4 shrink-0 text-rose-400" />
            ) : (
              <AlertTriangle className="mt-0.5 h-4 w-4 shrink-0 text-amber-400" />
            )}
            <div className="min-w-0 flex-1 text-xs">
              <div className="font-semibold">
                {t.severity} Alert — {t.machine_id}
              </div>
              <div className="mt-0.5 text-slate-200">{t.message}</div>
            </div>
            <button
              type="button"
              onClick={() => dismissToast(t.id)}
              aria-label="Dismiss notification"
              className="rounded p-0.5 text-slate-300 hover:bg-white/10"
            >
              <X className="h-3.5 w-3.5" />
            </button>
          </div>
        );
      })}
    </div>
  );
};
