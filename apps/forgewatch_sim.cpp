#include "forgewatch/networking/message_parser.hpp"
#include "forgewatch/simulation/fault_injector.hpp"
#include "forgewatch/simulation/sensor_generator.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> g_running{true};

void handle_signal(int) {
    g_running.store(false);
}

bool send_all(int fd, const std::uint8_t* data, std::size_t len) {
    std::size_t sent = 0;
    while (sent < len) {
        const ssize_t n = ::send(fd, data + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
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

    std::string host = "127.0.0.1";
    std::uint16_t tcp_port = 9000;
    std::uint16_t udp_port = 9001;
    int machine_count = 5;
    int interval_ms = 500;
    simulation::FaultInjector injector;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--tcp-port" && i + 1 < argc) {
            tcp_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--udp-port" && i + 1 < argc) {
            udp_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--machines" && i + 1 < argc) {
            machine_count = std::stoi(argv[++i]);
        } else if (arg == "--interval-ms" && i + 1 < argc) {
            interval_ms = std::stoi(argv[++i]);
        } else if (arg == "--fault" && i + 1 < argc) {
            std::string spec = argv[++i];
            auto colon = spec.find(':');
            if (colon != std::string::npos) {
                injector.set_fault(spec.substr(0, colon), parse_fault(spec.substr(colon + 1)));
            }
        }
    }

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    // 1. Connect via TCP and register all simulated machines
    int tcp_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_fd < 0) {
        std::cerr << "Failed to create TCP socket\n";
        return 1;
    }

    sockaddr_in tcp_addr{};
    tcp_addr.sin_family = AF_INET;
    tcp_addr.sin_port = htons(tcp_port);
    if (::inet_pton(AF_INET, host.c_str(), &tcp_addr.sin_addr) <= 0) {
        std::cerr << "Invalid host IP: " << host << "\n";
        ::close(tcp_fd);
        return 1;
    }

    if (::connect(tcp_fd, reinterpret_cast<sockaddr*>(&tcp_addr), sizeof(tcp_addr)) < 0) {
        std::cerr << "Failed to connect to ForgeWatch TCP server at "
                  << host << ":" << tcp_port << "\n";
        ::close(tcp_fd);
        return 1;
    }

    struct SimMachine {
        core::Machine info;
        simulation::SensorGenerator generator;
    };
    std::vector<SimMachine> machines;
    machines.reserve(static_cast<std::size_t>(machine_count));

    for (int i = 1; i <= machine_count; ++i) {
        core::Machine m;
        m.id = "M-" + std::to_string(i);
        m.name = "Machine " + std::to_string(i);
        m.type = (i % 2 == 0) ? "Hydraulic Press" : "CNC Lathe";
        m.location = "Bay " + std::to_string((i - 1) / 3 + 1);

        const std::string payload = networking::MessageParser::serialize_register(m);
        const auto frame = networking::MessageParser::encode_frame(payload);
        if (!send_all(tcp_fd, frame.data(), frame.size())) {
            std::cerr << "Failed to register " << m.id << "\n";
            ::close(tcp_fd);
            return 1;
        }
        machines.push_back({m, simulation::SensorGenerator({}, static_cast<std::uint32_t>(100 + i))});
    }
    ::close(tcp_fd);
    std::cout << "Registered " << machine_count << " machines via TCP.\n";

    // 2. Stream telemetry over UDP
    int udp_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (udp_fd < 0) {
        std::cerr << "Failed to create UDP socket\n";
        return 1;
    }

    sockaddr_in udp_addr{};
    udp_addr.sin_family = AF_INET;
    udp_addr.sin_port = htons(udp_port);
    ::inet_pton(AF_INET, host.c_str(), &udp_addr.sin_addr);

    std::cout << "Streaming UDP telemetry to " << host << ":" << udp_port
              << " every " << interval_ms << "ms (Ctrl+C to stop)...\n";

    std::uint64_t packets_sent = 0;
    while (g_running.load()) {
        for (auto& sim : machines) {
            core::SensorData reading = sim.generator.next_reading();
            injector.apply(sim.info.id, reading);

            const std::string json =
                networking::MessageParser::serialize_telemetry(sim.info.id, reading);
            ::sendto(udp_fd, json.data(), json.size(), 0,
                     reinterpret_cast<sockaddr*>(&udp_addr), sizeof(udp_addr));
            ++packets_sent;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }

    ::close(udp_fd);
    std::cout << "Simulator stopped. Total UDP packets sent: " << packets_sent << "\n";
    return 0;
}
