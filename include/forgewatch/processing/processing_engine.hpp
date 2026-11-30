#pragma once

#include "forgewatch/core/types.hpp"
#include "forgewatch/monitoring/health_monitor.hpp"
#include "forgewatch/processing/bounded_queue.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace forgewatch::processing {

struct TelemetryEvent {
    std::string machine_id;
    core::SensorData reading;
    std::int64_t enqueued_at_ns = 0;
};

struct ProcessingMetrics {
    std::size_t queue_size = 0;
    std::size_t queue_capacity = 0;
    std::size_t worker_count = 0;
    std::size_t active_workers = 0;
    std::uint64_t processed_count = 0;
    std::uint64_t dropped_count = 0;
    double avg_latency_us = 0.0;
    std::uint64_t max_latency_us = 0;
};

class ProcessingEngine {
public:
    using ProcessedCallback = std::function<void(const std::string&,
                                                 const core::SensorData&,
                                                 const monitoring::DetectionResult&)>;

    ProcessingEngine(monitoring::HealthMonitor& monitor,
                     std::size_t queue_capacity = 4096,
                     std::size_t worker_count = 0);
    ~ProcessingEngine();

    ProcessingEngine(const ProcessingEngine&) = delete;
    ProcessingEngine& operator=(const ProcessingEngine&) = delete;

    void set_on_processed(ProcessedCallback callback);

    void start();
    void stop();

    bool submit(TelemetryEvent event);
    bool try_submit(TelemetryEvent event);

    ProcessingMetrics metrics() const;

    static std::int64_t steady_now_ns();

private:
    void worker_loop();

    monitoring::HealthMonitor& monitor_;
    BoundedQueue<TelemetryEvent> queue_;
    std::size_t worker_count_;
    std::vector<std::thread> workers_;
    ProcessedCallback on_processed_;

    std::atomic<bool> running_{false};
    std::atomic<std::size_t> active_workers_{0};
    std::atomic<std::uint64_t> processed_count_{0};
    std::atomic<std::uint64_t> total_latency_us_{0};
    std::atomic<std::uint64_t> max_latency_us_{0};
};

} // namespace forgewatch::processing
