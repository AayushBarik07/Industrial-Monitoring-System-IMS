#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/monitoring/health_monitor.hpp"
#include "forgewatch/networking/tcp_server.hpp"
#include "forgewatch/networking/udp_receiver.hpp"
#include "forgewatch/processing/processing_engine.hpp"
#include "forgewatch/simulation/fault_injector.hpp"
#include "forgewatch/simulation/sensor_generator.hpp"
#include "forgewatch/storage/database.hpp"
#include "forgewatch/storage/persistence_manager.hpp"
#include "forgewatch/ui/cli_handler.hpp"
#include "forgewatch/ui/dashboard.hpp"

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> g_running{true};

void handle_signal(int) {
    g_running.store(false);
}

forgewatch::simulation::FaultType parse_fault(const std::string& name) {
    using forgewatch::simulation::FaultType;
    if (name == "overheat") return FaultType::Overheat;
    if (name == "vibration") return FaultType::HighVibration;
    if (name == "pressure") return FaultType::PressureSurge;
    if (name == "stall") return FaultType::MotorStall;
    return FaultType::None;
}

} // namespace

int main(int argc, char* argv[]) {
    using namespace forgewatch;

    ui::ServerOptions options;
    const ui::CliAction action = ui::handle_cli(argc, argv, options);
    if (action == ui::CliAction::ExitSuccess) return 0;
    if (action == ui::CliAction::ExitError) return 1;

    std::filesystem::create_directories("logs");
    auto file_logger = spdlog::basic_logger_mt("forgewatch", "logs/forgewatch.log");
    spdlog::set_default_logger(file_logger);
    spdlog::flush_on(spdlog::level::info);

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    storage::Database db(options.db_path);
    if (!db.open() || !db.init_schema()) {
        std::cerr << "Failed to open/initialize SQLite database: " << options.db_path << "\n";
        return 1;
    }

    storage::PersistenceManager persistence(db);
    core::MachineRegistry registry;
    monitoring::AlertManager alerts;
    alerts.set_next_id(persistence.max_alert_id() + 1);
    alerts.set_on_change([&persistence](const monitoring::Alert& a) {
        persistence.enqueue_alert_upsert(a);
    });

    monitoring::HealthMonitor monitor(registry, alerts);
    processing::ProcessingEngine engine(monitor, /*queue_capacity=*/4096, /*workers=*/4);
    engine.set_on_processed([&persistence, &registry](const std::string& id,
                                                      const core::SensorData& reading,
                                                      const monitoring::DetectionResult&) {
        persistence.enqueue_reading(id, reading);
        if (auto m = registry.get_machine(id)) {
            persistence.enqueue_machine_upsert(*m);
        }
    });

    networking::TcpServer tcp_server(options.tcp_port, registry, engine);
    networking::UdpReceiver udp_receiver(options.udp_port, engine);

    persistence.start();
    engine.start();
    if (!tcp_server.start() || !udp_receiver.start()) {
        std::cerr << "Failed to start network servers on TCP:" << options.tcp_port
                  << " / UDP:" << options.udp_port << "\n";
        return 1;
    }

    spdlog::info("ForgeWatch started (TCP:{}, UDP:{}, DB:{})",
                 options.tcp_port, options.udp_port, options.db_path);

    // Optional built-in simulator for quick single-command TUI demo
    simulation::FaultInjector fault_injector;
    for (const auto& [id, ftype] : options.faults) {
        fault_injector.set_fault(id, parse_fault(ftype));
    }

    std::thread sim_thread;
    if (options.sim_machines > 0) {
        for (int i = 1; i <= options.sim_machines; ++i) {
            core::Machine m;
            m.id = "M-" + std::to_string(i);
            m.name = "Machine " + std::to_string(i);
            m.type = (i % 2 == 0) ? "Hydraulic Press" : "CNC Lathe";
            m.location = "Bay " + std::to_string((i - 1) / 3 + 1);
            m.health = core::HealthState::Normal;
            registry.register_machine(m);
        }
        sim_thread = std::thread([&]() {
            std::vector<simulation::SensorGenerator> gens;
            for (int i = 1; i <= options.sim_machines; ++i) {
                gens.emplace_back(simulation::SimulationProfile{}, static_cast<std::uint32_t>(100 + i));
            }
            while (g_running.load()) {
                for (int i = 1; i <= options.sim_machines; ++i) {
                    const std::string id = "M-" + std::to_string(i);
                    auto reading = gens[static_cast<std::size_t>(i - 1)].next_reading();
                    fault_injector.apply(id, reading);
                    engine.submit({id, reading, 0});
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(options.sim_interval_ms));
            }
        });
    }

    std::thread watchdog_thread([&]() {
        while (g_running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            if (!g_running.load()) break;
            monitor.check_offline_machines(simulation::SensorGenerator::current_time_ms(), 5000);
        }
    });

    if (options.headless) {
        std::cout << "ForgeWatch headless mode (TCP:" << options.tcp_port
                  << ", UDP:" << options.udp_port << "). Press Ctrl+C to stop.\n";
        while (g_running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (!g_running.load()) break;
            const auto stats = engine.metrics();
            std::cout << "[Status] Machines: " << registry.size()
                      << " | Processed: " << stats.processed_count
                      << " | Persisted: " << persistence.persisted_readings_count()
                      << " | Active Alerts: " << alerts.list_active_alerts().size() << "\n";
        }
    } else {
        ui::Dashboard dashboard(
            registry, alerts, engine, persistence, tcp_server, udp_receiver,
            options.sim_machines > 0 ? &fault_injector : nullptr);
        dashboard.run(g_running);
    }

    g_running.store(false);
    if (sim_thread.joinable()) sim_thread.join();
    if (watchdog_thread.joinable()) watchdog_thread.join();

    udp_receiver.stop();
    tcp_server.stop();
    engine.stop();
    persistence.stop();
    spdlog::info("ForgeWatch shutdown complete. Persisted readings: {}",
                 persistence.persisted_readings_count());
    return 0;
}
