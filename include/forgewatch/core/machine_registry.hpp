#pragma once

#include "forgewatch/core/types.hpp"

#include <cstddef>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace forgewatch::core {

class MachineRegistry {
public:
    bool register_machine(const Machine& machine);
    bool remove_machine(const std::string& id);
    std::optional<Machine> get_machine(const std::string& id) const;
    bool update_reading(const std::string& id, const SensorData& reading);
    bool update_health(const std::string& id, HealthState state);
    std::vector<std::string> mark_offline_if_stale(std::int64_t now_ms,
                                                   std::int64_t timeout_ms);
    std::vector<Machine> list_machines() const;
    std::size_t size() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, Machine> machines_;
};

} // namespace forgewatch::core