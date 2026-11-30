#pragma once

#include "forgewatch/core/types.hpp"

#include <cstdint>
#include <functional>
#include <shared_mutex>
#include <string>
#include <vector>

namespace forgewatch::monitoring {

struct Alert {
    std::uint64_t id = 0;
    std::string machine_id;
    core::HealthState severity = core::HealthState::Warning;
    std::string metric;
    std::string message;
    std::int64_t triggered_at_ms = 0;
    bool acknowledged = false;
    std::int64_t acknowledged_at_ms = 0;
    std::int64_t resolved_at_ms = 0;
};

class AlertManager {
public:
    using AlertCallback = std::function<void(const Alert&)>;

    void set_next_id(std::uint64_t next_id);
    void set_on_change(AlertCallback callback);

    std::uint64_t raise_alert(const std::string& machine_id,
                              core::HealthState severity,
                              const std::string& metric,
                              const std::string& message,
                              std::int64_t timestamp_ms);

    bool acknowledge(std::uint64_t alert_id, std::int64_t timestamp_ms);
    bool resolve(const std::string& machine_id,
                 const std::string& metric,
                 std::int64_t timestamp_ms);
    void resolve_all_for_machine(const std::string& machine_id,
                                 std::int64_t timestamp_ms);

    std::vector<Alert> list_active_alerts() const;
    std::vector<Alert> list_all_alerts() const;

private:
    mutable std::shared_mutex mutex_;
    std::uint64_t next_id_ = 1;
    std::vector<Alert> alerts_;
    AlertCallback on_change_;
};

} // namespace forgewatch::monitoring
