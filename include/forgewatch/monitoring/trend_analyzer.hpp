#pragma once

#include "forgewatch/core/types.hpp"
#include "forgewatch/monitoring/fault_detector.hpp"

#include <cstddef>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace forgewatch::monitoring {

struct TrendConfig {
    std::size_t window_size = 6;
    double temp_rise_warning = 5.0;
    double vibration_rise_warning = 1.0;
};

class TrendAnalyzer {
public:
    explicit TrendAnalyzer(TrendConfig config = {});

    std::vector<FaultFinding> record_and_check(const std::string& machine_id,
                                               const core::SensorData& reading);
    void clear(const std::string& machine_id);

private:
    TrendConfig config_;
    std::mutex mutex_;
    std::unordered_map<std::string, std::deque<core::SensorData>> history_;
};

} // namespace forgewatch::monitoring
