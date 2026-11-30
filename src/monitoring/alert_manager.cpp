#include "forgewatch/monitoring/alert_manager.hpp"

#include <mutex>

namespace forgewatch::monitoring {

void AlertManager::set_next_id(std::uint64_t next_id) {
    std::unique_lock lock(mutex_);
    if (next_id > next_id_) {
        next_id_ = next_id;
    }
}

void AlertManager::set_on_change(AlertCallback callback) {
    std::unique_lock lock(mutex_);
    on_change_ = std::move(callback);
}

std::uint64_t AlertManager::raise_alert(const std::string& machine_id,
                                        core::HealthState severity,
                                        const std::string& metric,
                                        const std::string& message,
                                        std::int64_t timestamp_ms) {
    Alert snapshot;
    AlertCallback cb;
    {
        std::unique_lock lock(mutex_);
        cb = on_change_;

        for (auto& alert : alerts_) {
            if (alert.resolved_at_ms == 0 &&
                alert.machine_id == machine_id &&
                alert.metric == metric) {
                if (severity == core::HealthState::Critical ||
                    alert.severity == core::HealthState::Normal) {
                    alert.severity = severity;
                }
                alert.message = message;
                snapshot = alert;
                lock.unlock();
                if (cb) cb(snapshot);
                return snapshot.id;
            }
        }

        Alert created;
        created.id = next_id_++;
        created.machine_id = machine_id;
        created.severity = severity;
        created.metric = metric;
        created.message = message;
        created.triggered_at_ms = timestamp_ms;
        alerts_.push_back(created);
        snapshot = created;
    }
    if (cb) cb(snapshot);
    return snapshot.id;
}

bool AlertManager::acknowledge(std::uint64_t alert_id, std::int64_t timestamp_ms) {
    Alert snapshot;
    AlertCallback cb;
    bool updated = false;
    {
        std::unique_lock lock(mutex_);
        cb = on_change_;
        for (auto& alert : alerts_) {
            if (alert.id == alert_id && !alert.acknowledged) {
                alert.acknowledged = true;
                alert.acknowledged_at_ms = timestamp_ms;
                snapshot = alert;
                updated = true;
                break;
            }
        }
    }
    if (updated && cb) cb(snapshot);
    return updated;
}

bool AlertManager::resolve(const std::string& machine_id,
                           const std::string& metric,
                           std::int64_t timestamp_ms) {
    std::vector<Alert> changed;
    AlertCallback cb;
    {
        std::unique_lock lock(mutex_);
        cb = on_change_;
        for (auto& alert : alerts_) {
            if (alert.resolved_at_ms == 0 &&
                alert.machine_id == machine_id &&
                alert.metric == metric) {
                alert.resolved_at_ms = timestamp_ms;
                changed.push_back(alert);
            }
        }
    }
    if (cb) {
        for (const auto& a : changed) cb(a);
    }
    return !changed.empty();
}

void AlertManager::resolve_all_for_machine(const std::string& machine_id,
                                           std::int64_t timestamp_ms) {
    std::vector<Alert> changed;
    AlertCallback cb;
    {
        std::unique_lock lock(mutex_);
        cb = on_change_;
        for (auto& alert : alerts_) {
            if (alert.resolved_at_ms == 0 && alert.machine_id == machine_id) {
                alert.resolved_at_ms = timestamp_ms;
                changed.push_back(alert);
            }
        }
    }
    if (cb) {
        for (const auto& a : changed) cb(a);
    }
}

std::vector<Alert> AlertManager::list_active_alerts() const {
    std::shared_lock lock(mutex_);
    std::vector<Alert> active;
    for (const auto& alert : alerts_) {
        if (alert.resolved_at_ms == 0) {
            active.push_back(alert);
        }
    }
    return active;
}

std::vector<Alert> AlertManager::list_all_alerts() const {
    std::shared_lock lock(mutex_);
    return alerts_;
}

} // namespace forgewatch::monitoring
