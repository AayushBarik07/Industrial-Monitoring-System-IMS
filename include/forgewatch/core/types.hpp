#pragma once

#include <cstdint>
#include <string>

namespace forgewatch::core {

enum class HealthState {
    Normal,
    Warning,
    Critical,
    Offline
};

inline std::string to_string(HealthState state) {
    switch (state) {
        case HealthState::Normal:   return "Normal";
        case HealthState::Warning:  return "Warning";
        case HealthState::Critical: return "Critical";
        case HealthState::Offline:  return "Offline";
    }
    return "Unknown";
}

struct SensorData {
    double temperature = 0.0;   // Celsius
    double vibration = 0.0;     // mm/s
    double pressure = 0.0;      // bar
    double rpm = 0.0;           // revolutions per minute
    std::int64_t timestamp_ms = 0;
};

struct MachineThresholds {
    double temp_warning = 75.0;
    double temp_critical = 90.0;
    double vibration_warning = 4.5;
    double vibration_critical = 7.0;
    double pressure_warning = 120.0;
    double pressure_critical = 150.0;
    double rpm_min_warning = 500.0;
    double rpm_max_warning = 3000.0;
    double rpm_max_critical = 3500.0;
};

struct Machine {
    std::string id;
    std::string name;
    std::string type;
    std::string location;
    HealthState health = HealthState::Offline;
    MachineThresholds thresholds;
    SensorData latest_reading;
    std::int64_t last_seen_ms = 0;
};

} // namespace forgewatch::core