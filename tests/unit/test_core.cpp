#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/core/types.hpp"

#include <gtest/gtest.h>

namespace {

using namespace forgewatch::core;

TEST(CoreTypesTest, HealthStateToString) {
    EXPECT_EQ(to_string(HealthState::Normal), "Normal");
    EXPECT_EQ(to_string(HealthState::Warning), "Warning");
    EXPECT_EQ(to_string(HealthState::Critical), "Critical");
    EXPECT_EQ(to_string(HealthState::Offline), "Offline");
}

TEST(MachineRegistryTest, RegisterLookupAndDuplicate) {
    MachineRegistry registry;
    Machine m{"M-1", "Lathe 1", "CNC", "Bay 1", HealthState::Normal, {}, {}, 1000};

    EXPECT_TRUE(registry.register_machine(m));
    EXPECT_FALSE(registry.register_machine(m));
    EXPECT_EQ(registry.size(), 1u);

    auto found = registry.get_machine("M-1");
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->name, "Lathe 1");
    EXPECT_FALSE(registry.get_machine("M-404").has_value());
}

TEST(MachineRegistryTest, RejectsEmptyId) {
    MachineRegistry registry;
    Machine invalid;
    EXPECT_FALSE(registry.register_machine(invalid));
    EXPECT_EQ(registry.size(), 0u);
}

TEST(MachineRegistryTest, UpdateReadingAndOfflineTimeout) {
    MachineRegistry registry;
    Machine m{"M-1", "Press 1", "Press", "Bay 2", HealthState::Normal, {}, {}, 1000};
    ASSERT_TRUE(registry.register_machine(m));

    SensorData reading{62.0, 2.0, 100.0, 1800.0, 5000};
    EXPECT_TRUE(registry.update_reading("M-1", reading));

    auto updated = registry.get_machine("M-1");
    ASSERT_TRUE(updated.has_value());
    EXPECT_DOUBLE_EQ(updated->latest_reading.temperature, 62.0);
    EXPECT_EQ(updated->last_seen_ms, 5000);

    // Not stale at 8000ms (delta = 3000 <= 5000)
    EXPECT_TRUE(registry.mark_offline_if_stale(8000, 5000).empty());

    // Stale at 11000ms (delta = 6000 > 5000)
    auto offline = registry.mark_offline_if_stale(11000, 5000);
    ASSERT_EQ(offline.size(), 1u);
    EXPECT_EQ(offline[0], "M-1");
    EXPECT_EQ(registry.get_machine("M-1")->health, HealthState::Offline);

    // Second check does not re-emit already offline machine
    EXPECT_TRUE(registry.mark_offline_if_stale(15000, 5000).empty());
}

} // namespace
