#include "forgewatch/simulation/fault_injector.hpp"

namespace forgewatch::simulation {

void FaultInjector::set_fault(const std::string& machine_id, FaultType fault) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fault == FaultType::None) {
        active_faults_.erase(machine_id);
    } else {
        active_faults_[machine_id] = fault;
    }
}

void FaultInjector::clear_fault(const std::string& machine_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_faults_.erase(machine_id);
}

FaultType FaultInjector::get_fault(const std::string& machine_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = active_faults_.find(machine_id);
    return (it == active_faults_.end()) ? FaultType::None : it->second;
}

void FaultInjector::apply(const std::string& machine_id, core::SensorData& reading) const {
    FaultType fault = get_fault(machine_id);
    switch (fault) {
        case FaultType::None:
            break;
        case FaultType::Overheat:
            reading.temperature += 45.0;
            break;
        case FaultType::HighVibration:
            reading.vibration += 6.5;
            break;
        case FaultType::PressureSurge:
            reading.pressure += 65.0;
            break;
        case FaultType::MotorStall:
            reading.rpm = 120.0;
            break;
    }
}

} // namespace forgewatch::simulation
