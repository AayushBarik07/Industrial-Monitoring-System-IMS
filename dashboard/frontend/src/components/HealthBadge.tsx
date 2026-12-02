import React from 'react';
import {
  AlertTriangle,
  CheckCircle2,
  OctagonAlert,
  WifiOff,
} from 'lucide-react';
import type { HealthState } from '../types/orvex';
import { HEALTH_STYLE } from '../utils/format';

interface HealthBadgeProps {
  state: HealthState | string;
  size?: 'sm' | 'md';
}

export const HealthBadge: React.FC<HealthBadgeProps> = ({
  state,
  size = 'sm',
}) => {
  const normalized: HealthState =
    state === 'Normal' ||
    state === 'Warning' ||
    state === 'Critical' ||
    state === 'Offline'
      ? state
      : 'Offline';

  const style = HEALTH_STYLE[normalized];
  const iconSize = size === 'sm' ? 'h-3.5 w-3.5' : 'h-4 w-4';
  const padding = size === 'sm' ? 'px-2 py-0.5 text-xs' : 'px-2.5 py-1 text-sm';

  return (
    <span
      className={`inline-flex items-center gap-1.5 rounded-full border font-medium ${padding} ${style.badge}`}
    >
      {normalized === 'Normal' && <CheckCircle2 className={iconSize} aria-hidden="true" />}
      {normalized === 'Warning' && <AlertTriangle className={iconSize} aria-hidden="true" />}
      {normalized === 'Critical' && (
        <OctagonAlert className={`${iconSize} animate-pulse`} aria-hidden="true" />
      )}
      {normalized === 'Offline' && <WifiOff className={iconSize} aria-hidden="true" />}
      <span>{normalized}</span>
    </span>
  );
};
