import React from 'react';
import { AlertCircle, Database } from 'lucide-react';

export const LoadingSkeleton: React.FC<{ rows?: number }> = ({ rows = 3 }) => (
  <div className="space-y-3 animate-pulse" aria-busy="true">
    {Array.from({ length: rows }).map((_, i) => (
      <div
        key={i}
        className="h-20 rounded-xl border border-slate-800 bg-slate-900/60"
      />
    ))}
  </div>
);

export const EmptyState: React.FC<{
  title: string;
  description: string;
}> = ({ title, description }) => (
  <div className="flex flex-col items-center justify-center rounded-xl border border-dashed border-slate-800 bg-slate-900/40 px-6 py-12 text-center">
    <Database className="h-8 w-8 text-slate-500" aria-hidden="true" />
    <h3 className="mt-3 text-sm font-semibold text-slate-200">{title}</h3>
    <p className="mt-1 max-w-md text-xs text-slate-400">{description}</p>
  </div>
);

export const ErrorState: React.FC<{
  message: string;
  onRetry?: () => void;
}> = ({ message, onRetry }) => (
  <div
    className="flex flex-col items-center justify-center rounded-xl border border-rose-500/40 bg-rose-950/30 px-6 py-10 text-center"
    role="alert"
  >
    <AlertCircle className="h-8 w-8 text-rose-400" aria-hidden="true" />
    <h3 className="mt-3 text-sm font-semibold text-rose-200">
      Unable to load data
    </h3>
    <p className="mt-1 max-w-md text-xs text-rose-300/80">{message}</p>
    {onRetry && (
      <button
        type="button"
        onClick={onRetry}
        className="mt-4 rounded-lg border border-rose-500/50 bg-rose-500/20 px-3 py-1.5 text-xs font-semibold text-rose-200 hover:bg-rose-500/30"
      >
        Retry
      </button>
    )}
  </div>
);
