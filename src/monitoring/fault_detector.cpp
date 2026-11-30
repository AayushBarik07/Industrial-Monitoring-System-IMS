#include "forgewatch/monitoring/fault_detector.hpp"

#include <sstream>

namespace forgewatch::monitoring {

namespace {

void escalate(core::HealthState& current, core::HealthState incoming) {
    if (incoming == core::HealthState::Critical) {
        current = core::HealthState::Critical;
    } else if (incoming == core::HealthState::Warning &&
               current == core::HealthState::Normal) {
        current = core::HealthState::Warning;
    }
}

std::string format_msg(const std::string& label, double value,
                       const std::string& level, double limit) {
    std::ostringstream oss;
    oss << label << " (" << value << ") exceeded " << level << " limit (" << limit << ")";
    return oss.str();
}

} // namespace

DetectionResult FaultDetector::evaluate(const core::SensorData& reading,
                                        const core::MachineThresholds& thresholds) const {
    DetectionResult result;

    // 1. Check Temperature
    if (reading.temperature >= thresholds.temp_critical) {
        escalate(result.overall_state, core::HealthState::Critical);
        result.findings.push_back({
            core::HealthState::Critical, "temperature",
            format_msg("Temperature", reading.temperature, "critical", thresholds.temp_critical)
        });
    } else if (reading.temperature >= thresholds.temp_warning) {
        escalate(result.overall_state, core::HealthState::Warning);
        result.findings.push_back({
            core::HealthState::Warning, "temperature",
            format_msg("Temperature", reading.temperature, "warning", thresholds.temp_warning)
        });
    }

    // 2. Check Vibration
    if (reading.vibration >= thresholds.vibration_critical) {
        escalate(result.overall_state, core::HealthState::Critical);
        result.findings.push_back({
            core::HealthState::Critical, "vibration",
            format_msg("Vibration", reading.vibration, "critical", thresholds.vibration_critical)
        });
    } else if (reading.vibration >= thresholds.vibration_warning) {
        escalate(result.overall_state, core::HealthState::Warning);
        result.findings.push_back({
            core::HealthState::Warning, "vibration",
            format_msg("Vibration", reading.vibration, "warning", thresholds.vibration_warning)
        });
    }

    // 3. Check Pressure
    if (reading.pressure >= thresholds.pressure_critical) {
        escalate(result.overall_state, core::HealthState::Critical);
        result.findings.push_back({
            core::HealthState::Critical, "pressure",
            format_msg("Pressure", reading.pressure, "critical", thresholds.pressure_critical)
        });
    } else if (reading.pressure >= thresholds.pressure_warning) {
        escalate(result.overall_state, core::HealthState::Warning);
        result.findings.push_back({
            core::HealthState::Warning, "pressure",
            format_msg("Pressure", reading.pressure, "warning", thresholds.pressure_warning)
        });
    }

    // 4. Check RPM (both too high and too low)
    if (reading.rpm >= thresholds.rpm_max_critical) {
        escalate(result.overall_state, core::HealthState::Critical);
        result.findings.push_back({
            core::HealthState::Critical, "rpm",
            format_msg("RPM", reading.rpm, "critical", thresholds.rpm_max_critical)
        });
    } else if (reading.rpm >= thresholds.rpm_max_warning) {
        escalate(result.overall_state, core::HealthState::Warning);
        result.findings.push_back({
            core::HealthState::Warning, "rpm",
            format_msg("RPM", reading.rpm, "warning", thresholds.rpm_max_warning)
        });
    } else if (reading.rpm < thresholds.rpm_min_warning) {
        escalate(result.overall_state, core::HealthState::Warning);
        std::ostringstream oss;
        oss << "RPM (" << reading.rpm << ") dropped below minimum warning limit ("
            << thresholds.rpm_min_warning << ")";
        result.findings.push_back({
            core::HealthState::Warning, "rpm", oss.str()
        });
    }

    return result;
}

} // namespace forgewatch::monitoring
