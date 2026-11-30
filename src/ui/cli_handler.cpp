#include "forgewatch/ui/cli_handler.hpp"
#include "forgewatch/core/types.hpp"
#include "forgewatch/storage/database.hpp"
#include "forgewatch/storage/persistence_manager.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>

namespace forgewatch::ui {

namespace {

void print_usage() {
    std::cout << "ORVEX - Industrial Equipment Monitoring & Fault Detection\n\n"
              << "Usage: forgewatch [OPTIONS]\n\n"
              << "Server Options:\n"
              << "  --db <path>           SQLite database file (default: forgewatch.db)\n"
              << "  --tcp-port <port>     TCP listen port (default: 9000)\n"
              << "  --udp-port <port>     UDP listen port (default: 9001)\n"
              << "  --headless            Run without TUI dashboard (console mode)\n"
              << "  --simulate <N>        Also run N built-in simulated machines\n"
              << "  --interval-ms <ms>    Built-in simulator tick interval (default: 500)\n"
              << "  --fault <id:type>     Inject fault (overheat|vibration|pressure|stall)\n\n"
              << "CLI Query & Management Commands:\n"
              << "  --list-machines       List registered machines from DB\n"
              << "  --status <id>         Show machine status from DB\n"
              << "  --list-alerts         List alerts from DB (add --active for unresolved)\n"
              << "  --history <id>        Show recent sensor readings (add --limit N)\n"
              << "  --ack <alert_id>      Acknowledge an alert in DB\n"
              << "  --help                Show this help message\n";
}

} // namespace

CliAction handle_cli(int argc, char* argv[], ServerOptions& options) {
    bool list_machines = false;
    bool list_alerts = false;
    bool active_only = false;
    std::string status_id;
    std::string history_id;
    std::size_t history_limit = 20;
    std::uint64_t ack_id = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage();
            return CliAction::ExitSuccess;
        } else if (arg == "--db" && i + 1 < argc) {
            options.db_path = argv[++i];
        } else if (arg == "--tcp-port" && i + 1 < argc) {
            options.tcp_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--udp-port" && i + 1 < argc) {
            options.udp_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--headless") {
            options.headless = true;
        } else if (arg == "--simulate" && i + 1 < argc) {
            options.sim_machines = std::stoi(argv[++i]);
        } else if (arg == "--interval-ms" && i + 1 < argc) {
            options.sim_interval_ms = std::stoi(argv[++i]);
        } else if (arg == "--fault" && i + 1 < argc) {
            const std::string spec = argv[++i];
            const auto colon = spec.find(':');
            if (colon != std::string::npos) {
                options.faults.emplace_back(spec.substr(0, colon), spec.substr(colon + 1));
            }
        } else if (arg == "--list-machines") {
            list_machines = true;
        } else if (arg == "--status" && i + 1 < argc) {
            status_id = argv[++i];
        } else if (arg == "--list-alerts") {
            list_alerts = true;
        } else if (arg == "--active") {
            active_only = true;
        } else if (arg == "--history" && i + 1 < argc) {
            history_id = argv[++i];
        } else if (arg == "--limit" && i + 1 < argc) {
            history_limit = static_cast<std::size_t>(std::stoul(argv[++i]));
        } else if (arg == "--ack" && i + 1 < argc) {
            ack_id = std::stoull(argv[++i]);
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return CliAction::ExitError;
        }
    }

    const bool is_query = list_machines || !status_id.empty() || list_alerts ||
                          !history_id.empty() || ack_id > 0;
    if (!is_query) {
        return CliAction::RunServer;
    }

    storage::Database db(options.db_path);
    if (!db.open() || !db.init_schema()) {
        std::cerr << "Failed to open database: " << options.db_path << "\n";
        return CliAction::ExitError;
    }
    storage::PersistenceManager persistence(db);

    if (list_machines) {
        const auto machines = persistence.load_machines();
        std::cout << "Registered Machines (" << machines.size() << "):\n";
        for (const auto& m : machines) {
            std::cout << "  " << m.id << " | " << m.name << " (" << m.type << ") | "
                      << core::to_string(m.health) << "\n";
        }
        return CliAction::ExitSuccess;
    }

    if (!status_id.empty()) {
        const auto machines = persistence.load_machines();
        for (const auto& m : machines) {
            if (m.id == status_id) {
                std::cout << "Machine: " << m.id << " (" << m.name << ")\n"
                          << "Type:    " << m.type << "\n"
                          << "Health:  " << core::to_string(m.health) << "\n";
                auto recent = persistence.query_recent_readings(m.id, 1);
                if (!recent.empty()) {
                    const auto& r = recent.front();
                    std::cout << std::fixed << std::setprecision(2)
                              << "Latest:  Temp=" << r.temperature << " C, Vib=" << r.vibration
                              << " mm/s, Press=" << r.pressure << " bar, RPM=" << r.rpm << "\n";
                }
                return CliAction::ExitSuccess;
            }
        }
        std::cerr << "Machine not found: " << status_id << "\n";
        return CliAction::ExitError;
    }

    if (list_alerts) {
        const auto alerts = persistence.query_alerts(active_only, 100);
        std::cout << "Alerts (" << alerts.size() << "):\n";
        for (const auto& a : alerts) {
            std::cout << "  #" << a.id << " [" << core::to_string(a.severity) << "] "
                      << a.machine_id << " | " << a.metric << " | " << a.message
                      << (a.acknowledged ? " [ACK]" : "")
                      << (a.resolved_at_ms > 0 ? " [RESOLVED]" : "") << "\n";
        }
        return CliAction::ExitSuccess;
    }

    if (!history_id.empty()) {
        const auto rows = persistence.query_recent_readings(history_id, history_limit);
        std::cout << "Recent readings for " << history_id << " (" << rows.size() << "):\n";
        std::cout << std::fixed << std::setprecision(2);
        for (const auto& r : rows) {
            std::cout << "  ts=" << r.timestamp_ms << " | Temp=" << r.temperature
                      << " C | Vib=" << r.vibration << " mm/s | Press=" << r.pressure
                      << " bar | RPM=" << r.rpm << "\n";
        }
        return CliAction::ExitSuccess;
    }

    if (ack_id > 0) {
        const auto alerts = persistence.query_alerts(false, 500);
        for (auto a : alerts) {
            if (a.id == ack_id) {
                a.acknowledged = true;
                a.acknowledged_at_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                persistence.start();
                persistence.enqueue_alert_upsert(a);
                persistence.stop();
                std::cout << "Acknowledged alert #" << ack_id << "\n";
                return CliAction::ExitSuccess;
            }
        }
        std::cerr << "Alert not found: #" << ack_id << "\n";
        return CliAction::ExitError;
    }

    return CliAction::ExitSuccess;
}

} // namespace forgewatch::ui
