#pragma once

#include "orvex/core/machine_registry.hpp"
#include "orvex/monitoring/alert_manager.hpp"
#include "orvex/monitoring/fault_detector.hpp"
#include "orvex/monitoring/trend_analyzer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace orvex::monitoring {

class HealthMonitor {
public:
    HealthMonitor(core::MachineRegistry& registry,
                  AlertManager& alerts,
                  TrendConfig trend_config = {});

    DetectionResult process_reading(const std::string& machine_id,
                                    const core::SensorData& reading);

    std::vector<std::string> check_offline_machines(std::int64_t now_ms,
                                                      std::int64_t timeout_ms);

private:
    core::MachineRegistry& registry_;
    AlertManager& alerts_;
    FaultDetector detector_;
    TrendAnalyzer trend_analyzer_;
};

} // namespace orvex::monitoring
