#include "forgewatch/processing/processing_engine.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace forgewatch::processing {

ProcessingEngine::ProcessingEngine(monitoring::HealthMonitor& monitor,
                                   std::size_t queue_capacity,
                                   std::size_t worker_count)
    : monitor_(monitor),
      queue_(queue_capacity),
      worker_count_(worker_count > 0
                        ? worker_count
                        : std::max<std::size_t>(2, std::thread::hardware_concurrency())) {}

ProcessingEngine::~ProcessingEngine() {
    stop();
}

void ProcessingEngine::set_on_processed(ProcessedCallback callback) {
    on_processed_ = std::move(callback);
}

void ProcessingEngine::start() {
    bool expected = false;
    if (!running_.compare_exchange_strong(expected, true)) {
        return;
    }

    workers_.reserve(worker_count_);
    for (std::size_t i = 0; i < worker_count_; ++i) {
        workers_.emplace_back(&ProcessingEngine::worker_loop, this);
    }
}

void ProcessingEngine::stop() {
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false)) {
        return;
    }

    queue_.close();
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    workers_.clear();
}

bool ProcessingEngine::submit(TelemetryEvent event) {
    if (event.enqueued_at_ns == 0) {
        event.enqueued_at_ns = steady_now_ns();
    }
    return queue_.push(std::move(event));
}

bool ProcessingEngine::try_submit(TelemetryEvent event) {
    if (event.enqueued_at_ns == 0) {
        event.enqueued_at_ns = steady_now_ns();
    }
    return queue_.try_push(std::move(event));
}

std::int64_t ProcessingEngine::steady_now_ns() {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

void ProcessingEngine::worker_loop() {
    TelemetryEvent event;
    while (queue_.pop(event)) {
        active_workers_.fetch_add(1, std::memory_order_relaxed);

        auto result = monitor_.process_reading(event.machine_id, event.reading);
        if (on_processed_) {
            on_processed_(event.machine_id, event.reading, result);
        }

        const std::int64_t now_ns = steady_now_ns();
        const std::uint64_t latency_us =
            (now_ns > event.enqueued_at_ns)
                ? static_cast<std::uint64_t>((now_ns - event.enqueued_at_ns) / 1000)
                : 0;

        processed_count_.fetch_add(1, std::memory_order_relaxed);
        total_latency_us_.fetch_add(latency_us, std::memory_order_relaxed);

        std::uint64_t prev_max = max_latency_us_.load(std::memory_order_relaxed);
        while (latency_us > prev_max &&
               !max_latency_us_.compare_exchange_weak(prev_max, latency_us,
                                                      std::memory_order_relaxed)) {
        }

        active_workers_.fetch_sub(1, std::memory_order_relaxed);
    }
}

ProcessingMetrics ProcessingEngine::metrics() const {
    ProcessingMetrics m;
    m.queue_size = queue_.size();
    m.queue_capacity = queue_.capacity();
    m.worker_count = worker_count_;
    m.active_workers = active_workers_.load(std::memory_order_relaxed);
    m.processed_count = processed_count_.load(std::memory_order_relaxed);
    m.dropped_count = queue_.dropped_count();
    m.max_latency_us = max_latency_us_.load(std::memory_order_relaxed);

    const std::uint64_t total_us = total_latency_us_.load(std::memory_order_relaxed);
    if (m.processed_count > 0) {
        m.avg_latency_us = static_cast<double>(total_us) /
                           static_cast<double>(m.processed_count);
    }
    return m;
}

} // namespace forgewatch::processing
