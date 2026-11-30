#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/monitoring/health_monitor.hpp"
#include "forgewatch/processing/bounded_queue.hpp"
#include "forgewatch/processing/processing_engine.hpp"

#include <gtest/gtest.h>
#include <thread>
#include <vector>

namespace {

using namespace forgewatch;

TEST(BoundedQueueTest, TryPushEnforcesCapacityAndDrops) {
    processing::BoundedQueue<int> q(3);
    EXPECT_TRUE(q.try_push(1));
    EXPECT_TRUE(q.try_push(2));
    EXPECT_TRUE(q.try_push(3));
    EXPECT_FALSE(q.try_push(4));
    EXPECT_EQ(q.dropped_count(), 1u);
    EXPECT_EQ(q.size(), 3u);

    q.close();
    int val = 0;
    std::vector<int> drained;
    while (q.pop(val)) {
        drained.push_back(val);
    }
    EXPECT_EQ(drained, (std::vector<int>{1, 2, 3}));
}

TEST(ProcessingEngineTest, ConcurrentProducersDrainCleanly) {
    core::MachineRegistry registry;
    monitoring::AlertManager alerts;
    monitoring::HealthMonitor monitor(registry, alerts);
    processing::ProcessingEngine engine(monitor, 2048, 4);

    core::Machine m;
    m.id = "M-1";
    m.name = "M-1";
    registry.register_machine(m);

    engine.start();
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&engine]() {
            for (int i = 0; i < 100; ++i) {
                engine.submit({"M-1", {55.0, 1.5, 95.0, 1800.0, 1000 + i}, 0});
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    engine.stop();

    auto stats = engine.metrics();
    EXPECT_EQ(stats.processed_count, 400u);
    EXPECT_EQ(stats.dropped_count, 0u);
}

} // namespace
