#pragma once

#include "forgewatch/core/types.hpp"

#include <string>
#include <vector>

namespace forgewatch::monitoring {

struct FaultFinding {
    core::HealthState severity = core::HealthState::Normal;
    std::string metric;
    std::string message;
};

struct DetectionResult {
    core::HealthState overall_state = core::HealthState::Normal;
    std::vector<FaultFinding> findings;
};

class FaultDetector {
public:
    DetectionResult evaluate(const core::SensorData& reading,
                             const core::MachineThresholds& thresholds) const;
};

} // namespace forgewatch::monitoring
