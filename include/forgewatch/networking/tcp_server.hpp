#pragma once

#include "forgewatch/core/machine_registry.hpp"
#include "forgewatch/processing/processing_engine.hpp"

#include <atomic>
#include <cstdint>
#include <thread>
#include <unordered_map>
#include <vector>

namespace forgewatch::networking {

class TcpServer {
public:
    TcpServer(std::uint16_t port,
              core::MachineRegistry& registry,
              processing::ProcessingEngine& engine,
              std::int64_t idle_timeout_ms = 30000);
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    bool start();
    void stop();

    std::uint64_t messages_received() const noexcept;
    std::uint64_t invalid_messages() const noexcept;

private:
    struct ClientState {
        int fd = -1;
        std::vector<std::uint8_t> read_buffer;
        std::int64_t last_activity_ms = 0;
    };

    void io_loop();
    void accept_clients(std::unordered_map<int, ClientState>& clients);
    bool handle_client_read(ClientState& client);
    void handle_payload(int client_fd, const std::string& payload);
    void send_ack(int client_fd, bool ok, const std::string& reason);

    std::uint16_t port_;
    core::MachineRegistry& registry_;
    processing::ProcessingEngine& engine_;
    std::int64_t idle_timeout_ms_;

    int listen_fd_ = -1;
    std::atomic<bool> running_{false};
    std::thread io_thread_;

    std::atomic<std::uint64_t> messages_received_{0};
    std::atomic<std::uint64_t> invalid_messages_{0};
};

} // namespace forgewatch::networking
