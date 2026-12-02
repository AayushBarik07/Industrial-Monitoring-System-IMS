import React from 'react';
import { BrowserRouter, Route, Routes } from 'react-router-dom';
import { QueryClient, QueryClientProvider, useQuery } from '@tanstack/react-query';
import { apiClient } from './api/client';
import { OrvexStreamProvider } from './hooks/useOrvexStream';
import { Header } from './components/Header';
import { ToastContainer } from './components/ToastContainer';
import { OverviewPage } from './pages/OverviewPage';
import { MachinesPage } from './pages/MachinesPage';
import { MachineDetailPage } from './pages/MachineDetailPage';
import { AlertsPage } from './pages/AlertsPage';
import { PerformancePage } from './pages/PerformancePage';
import { SimControlPage } from './pages/SimControlPage';

const queryClient = new QueryClient({
  defaultOptions: {
    queries: {
      retry: 1,
      refetchOnWindowFocus: false,
    },
  },
});

const AppShell: React.FC = () => {
  const healthQuery = useQuery({
    queryKey: ['bridge-health-init'],
    queryFn: apiClient.getHealth,
    staleTime: 30_000,
  });

  const simEnabled = Boolean(healthQuery.data?.sim_control_enabled);

  return (
    <div className="min-h-screen bg-slate-950 text-slate-100">
      <Header simControlEnabled={simEnabled} />
      <main className="mx-auto max-w-7xl px-4 py-6">
        <Routes>
          <Route path="/" element={<OverviewPage />} />
          <Route path="/machines" element={<MachinesPage />} />
          <Route path="/machines/:id" element={<MachineDetailPage />} />
          <Route path="/alerts" element={<AlertsPage />} />
          <Route path="/performance" element={<PerformancePage />} />
          {simEnabled && (
            <Route path="/simulator" element={<SimControlPage />} />
          )}
        </Routes>
      </main>
      <ToastContainer />
    </div>
  );
};

export function App() {
  return (
    <QueryClientProvider client={queryClient}>
      <OrvexStreamProvider>
        <BrowserRouter>
          <AppShell />
        </BrowserRouter>
      </OrvexStreamProvider>
    </QueryClientProvider>
  );
}

export default App;
