#pragma once

#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/networking/tcp_server.hpp"
#include "forgewatch/networking/udp_receiver.hpp"
#include "forgewatch/processing/processing_engine.hpp"
#include "forgewatch/simulation/fault_injector.hpp"
#include "forgewatch/storage/persistence_manager.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace forgewatch::ui {

struct DashboardSnapshot {
    std::vector<core::Machine> machines;
    std::vector<monitoring::Alert> active_alerts;
    std::vector<core::SensorData> selected_history;
    processing::ProcessingMetrics perf;
    std::uint64_t persisted_count = 0;
    std::uint64_t tcp_rx = 0;
    std::uint64_t udp_rx = 0;
    std::size_t normal_count = 0;
    std::size_t warning_count = 0;
    std::size_t critical_count = 0;
    std::size_t offline_count = 0;
};

class Dashboard {
public:
    Dashboard(core::MachineRegistry& registry,
              monitoring::AlertManager& alerts,
              processing::ProcessingEngine& engine,
              storage::PersistenceManager& persistence,
              networking::TcpServer& tcp_server,
              networking::UdpReceiver& udp_receiver,
              simulation::FaultInjector* fault_injector = nullptr);

    void run(std::atomic<bool>& external_running);

private:
    DashboardSnapshot capture_snapshot(const std::string& selected_machine_id) const;

    core::MachineRegistry& registry_;
    monitoring::AlertManager& alerts_;
    processing::ProcessingEngine& engine_;
    storage::PersistenceManager& persistence_;
    networking::TcpServer& tcp_server_;
    networking::UdpReceiver& udp_receiver_;
    simulation::FaultInjector* fault_injector_;
};

} // namespace forgewatch::ui
