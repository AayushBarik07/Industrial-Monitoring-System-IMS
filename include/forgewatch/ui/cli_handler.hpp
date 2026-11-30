#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace forgewatch::ui {

struct ServerOptions {
    std::string db_path = "forgewatch.db";
    std::uint16_t tcp_port = 9000;
    std::uint16_t udp_port = 9001;
    bool headless = false;
    int sim_machines = 0;
    int sim_interval_ms = 500;
    std::vector<std::pair<std::string, std::string>> faults;
};

enum class CliAction {
    RunServer,
    ExitSuccess,
    ExitError
};

CliAction handle_cli(int argc, char* argv[], ServerOptions& options);

} // namespace forgewatch::ui
