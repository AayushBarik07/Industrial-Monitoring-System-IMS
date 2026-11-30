#include "forgewatch/core/machine_registry.hpp"

#include <mutex>

namespace forgewatch::core {

bool MachineRegistry::register_machine(const Machine& machine) {
    if (machine.id.empty()) {
        return false;
    }

    std::unique_lock lock(mutex_);
    auto [it, inserted] = machines_.emplace(machine.id, machine);
    return inserted;
}

// TODO 1: Remove a machine by ID
bool MachineRegistry::remove_machine(const std::string& id) {
    std::unique_lock lock(mutex_);      // Lock for writing
    return machines_.erase(id) > 0;     // erase() returns 1 if removed, 0 if not found
}

std::optional<Machine> MachineRegistry::get_machine(const std::string& id) const {
    std::shared_lock lock(mutex_);      // Lock for reading
    auto it = machines_.find(id);
    if (it == machines_.end()) {
        return std::nullopt;            // Not found
    }
    return it->second;                  // Return a copy of the Machine
}

// TODO 2: Update a machine's latest sensor reading
bool MachineRegistry::update_reading(const std::string& id, const SensorData& reading) {
    std::unique_lock lock(mutex_);      // Lock for writing
    auto it = machines_.find(id);
    if (it == machines_.end()) {
        return false;                   // Machine doesn't exist
    }
    it->second.latest_reading = reading;
    it->second.last_seen_ms = reading.timestamp_ms;
    return true;
}

bool MachineRegistry::update_health(const std::string& id, HealthState state) {
    std::unique_lock lock(mutex_);
    auto it = machines_.find(id);
    if (it == machines_.end()) {
        return false;
    }
    it->second.health = state;
    return true;
}

std::vector<std::string> MachineRegistry::mark_offline_if_stale(std::int64_t now_ms,
                                                                std::int64_t timeout_ms) {
    std::unique_lock lock(mutex_);
    std::vector<std::string> newly_offline;
    for (auto& [id, machine] : machines_) {
        if (machine.health != HealthState::Offline &&
            machine.last_seen_ms > 0 &&
            (now_ms - machine.last_seen_ms) > timeout_ms) {
            machine.health = HealthState::Offline;
            newly_offline.push_back(id);
        }
    }
    return newly_offline;
}

// TODO 3: Return a copy of all machines in a list
std::vector<Machine> MachineRegistry::list_machines() const {
    std::shared_lock lock(mutex_);      // Lock for reading
    std::vector<Machine> result;
    result.reserve(machines_.size());   // Pre-size the list so it's fast
    for (const auto& [id, machine] : machines_) {
        result.push_back(machine);      // Copy each machine into the list
    }
    return result;
}

// TODO 4: Return how many machines are registered
std::size_t MachineRegistry::size() const {
    std::shared_lock lock(mutex_);      // Lock for reading
    return machines_.size();
}

} // namespace forgewatch::core