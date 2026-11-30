#pragma once

#include "forgewatch/core/types.hpp"

#include <mutex>
#include <string>
#include <unordered_map>

namespace forgewatch::simulation {

enum class FaultType {
    None,
    Overheat,
    HighVibration,
    PressureSurge,
    MotorStall
};

class FaultInjector {
public:
    void set_fault(const std::string& machine_id, FaultType fault);
    void clear_fault(const std::string& machine_id);
    FaultType get_fault(const std::string& machine_id) const;

    void apply(const std::string& machine_id, core::SensorData& reading) const;

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, FaultType> active_faults_;
};

} // namespace forgewatch::simulation
