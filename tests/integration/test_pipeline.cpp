#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/monitoring/health_monitor.hpp"
#include "forgewatch/networking/message_parser.hpp"
#include "forgewatch/networking/tcp_server.hpp"
#include "forgewatch/networking/udp_receiver.hpp"
#include "forgewatch/processing/processing_engine.hpp"
#include "forgewatch/storage/database.hpp"
#include "forgewatch/storage/persistence_manager.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <thread>

namespace {

using namespace forgewatch;

TEST(PipelineIntegrationTest, TcpRegisterAndUdpTelemetryPersistToSqlite) {
    const auto db_path = std::filesystem::temp_directory_path() / "forgewatch_integ_test.db";
    std::filesystem::remove(db_path);

    {
        storage::Database db(db_path.string());
        ASSERT_TRUE(db.open());
        ASSERT_TRUE(db.init_schema());

        storage::PersistenceManager persistence(db);
        core::MachineRegistry registry;
        monitoring::AlertManager alerts;
        alerts.set_on_change([&persistence](const monitoring::Alert& a) {
            persistence.enqueue_alert_upsert(a);
        });

        monitoring::HealthMonitor monitor(registry, alerts);
        processing::ProcessingEngine engine(monitor, 1024, 2);
        engine.set_on_processed([&persistence, &registry](const std::string& id,
                                                          const core::SensorData& reading,
                                                          const monitoring::DetectionResult&) {
            persistence.enqueue_reading(id, reading);
            if (auto m = registry.get_machine(id)) {
                persistence.enqueue_machine_upsert(*m);
            }
        });

        constexpr std::uint16_t kTcpPort = 19000;
        constexpr std::uint16_t kUdpPort = 19001;
        networking::TcpServer tcp(kTcpPort, registry, engine);
        networking::UdpReceiver udp(kUdpPort, engine);

        persistence.start();
        engine.start();
        ASSERT_TRUE(tcp.start());
        ASSERT_TRUE(udp.start());

        // 1. Register M-99 via TCP
        int tcp_fd = ::socket(AF_INET, SOCK_STREAM, 0);
        ASSERT_GE(tcp_fd, 0);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(kTcpPort);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        ASSERT_EQ(::connect(tcp_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)), 0);

        core::Machine m{"M-99", "Test Press", "Press", "Bay Z", core::HealthState::Normal, {}, {}, 0};
        auto frame = networking::MessageParser::encode_frame(
            networking::MessageParser::serialize_register(m));
        ASSERT_EQ(::send(tcp_fd, frame.data(), frame.size(), 0), static_cast<ssize_t>(frame.size()));
        ::close(tcp_fd);

        // Wait briefly for TCP registration
        for (int i = 0; i < 20 && !registry.get_machine("M-99").has_value(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        ASSERT_TRUE(registry.get_machine("M-99").has_value());

        // 2. Send Critical UDP telemetry
        int udp_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        ASSERT_GE(udp_fd, 0);
        sockaddr_in udp_addr{};
        udp_addr.sin_family = AF_INET;
        udp_addr.sin_port = htons(kUdpPort);
        ::inet_pton(AF_INET, "127.0.0.1", &udp_addr.sin_addr);

        core::SensorData crit{99.5, 2.0, 95.0, 1800.0, 5000};
        auto payload = networking::MessageParser::serialize_telemetry("M-99", crit);
        ::sendto(udp_fd, payload.data(), payload.size(), 0,
                 reinterpret_cast<sockaddr*>(&udp_addr), sizeof(udp_addr));
        ::close(udp_fd);

        for (int i = 0; i < 20 && engine.metrics().processed_count == 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }

        udp.stop();
        tcp.stop();
        engine.stop();
        persistence.stop();

        EXPECT_EQ(registry.get_machine("M-99")->health, core::HealthState::Critical);
        EXPECT_EQ(alerts.list_active_alerts().size(), 1u);
        EXPECT_GE(persistence.persisted_readings_count(), 1u);
    }

    std::filesystem::remove(db_path);
}

} // namespace
