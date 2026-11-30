#include "forgewatch/storage/database.hpp"
#include "forgewatch/storage/persistence_manager.hpp"

#include <filesystem>
#include <gtest/gtest.h>

namespace {

using namespace forgewatch;

TEST(StorageTest, PersistsAndQueriesMachinesReadingsAndAlerts) {
    const auto db_path = std::filesystem::temp_directory_path() / "forgewatch_unit_test.db";
    std::filesystem::remove(db_path);

    {
        storage::Database db(db_path.string());
        ASSERT_TRUE(db.open());
        ASSERT_TRUE(db.init_schema());

        storage::PersistenceManager persistence(db);
        persistence.start();

        core::Machine m{"M-1", "Lathe 1", "CNC", "Bay 1", core::HealthState::Normal, {}, {}, 1000};
        persistence.enqueue_machine_upsert(m);
        persistence.enqueue_reading("M-1", {60.5, 1.9, 98.0, 1800.0, 1001});

        monitoring::Alert a{1, "M-1", core::HealthState::Warning, "temperature", "Warm", 1001, false, 0, 0};
        persistence.enqueue_alert_upsert(a);

        persistence.stop(); // Flushes all pending writes cleanly

        EXPECT_EQ(persistence.persisted_readings_count(), 1u);
        auto machines = persistence.load_machines();
        ASSERT_EQ(machines.size(), 1u);
        EXPECT_EQ(machines[0].id, "M-1");

        auto readings = persistence.query_recent_readings("M-1", 10);
        ASSERT_EQ(readings.size(), 1u);
        EXPECT_DOUBLE_EQ(readings[0].temperature, 60.5);

        auto alerts = persistence.query_alerts(true, 10);
        ASSERT_EQ(alerts.size(), 1u);
        EXPECT_EQ(alerts[0].id, 1u);
    }

    std::filesystem::remove(db_path);
}

} // namespace
