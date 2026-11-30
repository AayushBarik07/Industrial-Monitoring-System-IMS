#include "forgewatch/monitoring/health_monitor.hpp"

#include <array>
#include <unordered_set>

namespace forgewatch::monitoring {

HealthMonitor::HealthMonitor(core::MachineRegistry& registry,
                             AlertManager& alerts,
                             TrendConfig trend_config)
    : registry_(registry), alerts_(alerts), trend_analyzer_(trend_config) {}

DetectionResult HealthMonitor::process_reading(const std::string& machine_id,
                                               const core::SensorData& reading) {
    auto machine = registry_.get_machine(machine_id);
    if (!machine.has_value()) {
        return {};
    }

    registry_.update_reading(machine_id, reading);

    DetectionResult result = detector_.evaluate(reading, machine->thresholds);
    auto trend_findings = trend_analyzer_.record_and_check(machine_id, reading);

    for (auto& tf : trend_findings) {
        if (tf.severity == core::HealthState::Warning &&
            result.overall_state == core::HealthState::Normal) {
            result.overall_state = core::HealthState::Warning;
        }
        result.findings.push_back(std::move(tf));
    }

    std::unordered_set<std::string> active_metrics;
    for (const auto& finding : result.findings) {
        active_metrics.insert(finding.metric);
        alerts_.raise_alert(machine_id, finding.severity, finding.metric,
                            finding.message, reading.timestamp_ms);
    }

    static constexpr std::array<const char*, 7> kAllMetrics = {
        "temperature", "vibration", "pressure", "rpm",
        "temperature_trend", "vibration_trend", "connectivity"
    };
    for (const char* metric : kAllMetrics) {
        if (active_metrics.find(metric) == active_metrics.end()) {
            alerts_.resolve(machine_id, metric, reading.timestamp_ms);
        }
    }

    registry_.update_health(machine_id, result.overall_state);
    return result;
}

std::vector<std::string> HealthMonitor::check_offline_machines(std::int64_t now_ms,
                                                               std::int64_t timeout_ms) {
    auto newly_offline = registry_.mark_offline_if_stale(now_ms, timeout_ms);
    for (const auto& id : newly_offline) {
        trend_analyzer_.clear(id);
        alerts_.raise_alert(id, core::HealthState::Critical, "connectivity",
                            "Machine heartbeat timed out (Offline)", now_ms);
    }
    return newly_offline;
}

} // namespace forgewatch::monitoring
