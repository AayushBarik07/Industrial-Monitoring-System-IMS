#pragma once

#include "forgewatch/core/types.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/storage/database.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace forgewatch::storage {

class PersistenceManager {
public:
    explicit PersistenceManager(Database& db);
    ~PersistenceManager();

    PersistenceManager(const PersistenceManager&) = delete;
    PersistenceManager& operator=(const PersistenceManager&) = delete;

    void start();
    void stop();

    void enqueue_machine_upsert(const core::Machine& machine);
    void enqueue_reading(const std::string& machine_id, const core::SensorData& reading);
    void enqueue_alert_upsert(const monitoring::Alert& alert);

    std::vector<core::Machine> load_machines();
    std::vector<core::SensorData> query_recent_readings(const std::string& machine_id,
                                                        std::size_t limit = 50);
    std::vector<monitoring::Alert> query_alerts(bool active_only,
                                                std::size_t limit = 100);
    std::uint64_t max_alert_id();

    std::uint64_t persisted_readings_count() const noexcept;

private:
    struct ReadingRow {
        std::string machine_id;
        core::SensorData reading;
    };

    void writer_loop();
    void flush_batch(std::vector<core::Machine>& machines,
                     std::vector<ReadingRow>& readings,
                     std::vector<monitoring::Alert>& alerts);

    Database& db_;
    std::mutex queue_mutex_;
    std::condition_variable cv_;
    bool running_ = false;
    std::thread writer_thread_;

    std::vector<core::Machine> pending_machines_;
    std::vector<ReadingRow> pending_readings_;
    std::vector<monitoring::Alert> pending_alerts_;

    std::atomic<std::uint64_t> persisted_readings_{0};
};

} // namespace forgewatch::storage
