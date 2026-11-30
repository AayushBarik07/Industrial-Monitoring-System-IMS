#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/monitoring/health_monitor.hpp"
#include "forgewatch/processing/processing_engine.hpp"
#include "forgewatch/simulation/sensor_generator.hpp"
#include "forgewatch/storage/database.hpp"
#include "forgewatch/storage/persistence_manager.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>
#include <vector>

int main() {
    using namespace forgewatch;

    const auto db_path = std::filesystem::temp_directory_path() / "forgewatch_bench.db";
    std::filesystem::remove(db_path);

    storage::Database db(db_path.string());
    if (!db.open() || !db.init_schema()) {
        std::cerr << "Failed to open benchmark DB\n";
        return 1;
    }

    storage::PersistenceManager persistence(db);
    core::MachineRegistry registry;
    monitoring::AlertManager alerts;
    monitoring::HealthMonitor monitor(registry, alerts);
    processing::ProcessingEngine engine(monitor, /*queue_capacity=*/16384, /*workers=*/4);

    engine.set_on_processed([&persistence](const std::string& id,
                                           const core::SensorData& reading,
                                           const monitoring::DetectionResult&) {
        persistence.enqueue_reading(id, reading);
    });

    constexpr int kMachines = 8;
    constexpr int kEventsPerMachine = 6250; // 50,000 total events
    constexpr int kTotalEvents = kMachines * kEventsPerMachine;

    for (int i = 1; i <= kMachines; ++i) {
        core::Machine m{"M-" + std::to_string(i), "Bench " + std::to_string(i), "CNC", "Bay 1",
                        core::HealthState::Normal, {}, {}, 0};
        registry.register_machine(m);
        persistence.enqueue_machine_upsert(m);
    }

    persistence.start();
    engine.start();

    const auto t_start = std::chrono::steady_clock::now();

    std::vector<std::thread> producers;
    for (int i = 1; i <= kMachines; ++i) {
        producers.emplace_back([i, &engine]() {
            simulation::SensorGenerator gen({}, static_cast<std::uint32_t>(500 + i));
            const std::string id = "M-" + std::to_string(i);
            for (int n = 0; n < kEventsPerMachine; ++n) {
                engine.submit({id, gen.next_reading(), 0});
            }
        });
    }
    for (auto& t : producers) {
        t.join();
    }

    engine.stop();
    const auto t_proc_end = std::chrono::steady_clock::now();

    persistence.stop();
    const auto t_db_end = std::chrono::steady_clock::now();

    const double proc_sec = std::chrono::duration<double>(t_proc_end - t_start).count();
    const double total_sec = std::chrono::duration<double>(t_db_end - t_start).count();
    const auto stats = engine.metrics();

    std::cout << "=== ForgeWatch Benchmark (50,000 Events, 8 Producers, 4 Workers) ===\n"
              << "Processed Events:  " << stats.processed_count << " / " << kTotalEvents << "\n"
              << "Dropped Events:    " << stats.dropped_count << "\n"
              << "Processing Time:   " << proc_sec << " s\n"
              << "Pipeline Rate:     " << static_cast<std::uint64_t>(stats.processed_count / proc_sec) << " events/sec\n"
              << "Avg Latency:       " << stats.avg_latency_us << " us\n"
              << "Max Latency:       " << stats.max_latency_us << " us\n"
              << "Persisted Rows:    " << persistence.persisted_readings_count() << "\n"
              << "End-to-End Time:   " << total_sec << " s (with SQLite flush)\n"
              << "SQLite Throughput: " << static_cast<std::uint64_t>(persistence.persisted_readings_count() / total_sec) << " rows/sec\n";

    std::filesystem::remove(db_path);
    return 0;
}
