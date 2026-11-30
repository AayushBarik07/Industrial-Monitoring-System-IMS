#include "forgewatch/networking/tcp_server.hpp"
#include "forgewatch/networking/message_parser.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstring>

namespace forgewatch::networking {

namespace {

bool set_non_blocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

std::int64_t steady_ms() {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

} // namespace

TcpServer::TcpServer(std::uint16_t port,
                     core::MachineRegistry& registry,
                     processing::ProcessingEngine& engine,
                     std::int64_t idle_timeout_ms)
    : port_(port),
      registry_(registry),
      engine_(engine),
      idle_timeout_ms_(idle_timeout_ms) {}

TcpServer::~TcpServer() {
    stop();
}

bool TcpServer::start() {
    if (running_.load()) {
        return true;
    }

    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        return false;
    }

    int opt = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (!set_non_blocking(listen_fd_)) {
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port_);

    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    if (::listen(listen_fd_, 64) < 0) {
        ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    }

    running_.store(true);
    io_thread_ = std::thread(&TcpServer::io_loop, this);
    return true;
}

void TcpServer::stop() {
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false)) {
        return;
    }

    if (io_thread_.joinable()) {
        io_thread_.join();
    }

    if (listen_fd_ >= 0) {
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
}

std::uint64_t TcpServer::messages_received() const noexcept {
    return messages_received_.load(std::memory_order_relaxed);
}

std::uint64_t TcpServer::invalid_messages() const noexcept {
    return invalid_messages_.load(std::memory_order_relaxed);
}

void TcpServer::io_loop() {
    std::unordered_map<int, ClientState> clients;

    while (running_.load()) {
        std::vector<pollfd> fds;
        fds.reserve(1 + clients.size());
        fds.push_back({listen_fd_, POLLIN, 0});
        for (const auto& [fd, state] : clients) {
            fds.push_back({fd, POLLIN, 0});
        }

        const int ready = ::poll(fds.data(), static_cast<nfds_t>(fds.size()), 100);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }

        if (ready > 0) {
            if ((fds[0].revents & POLLIN) != 0) {
                accept_clients(clients);
            }

            std::vector<int> to_close;
            for (std::size_t i = 1; i < fds.size(); ++i) {
                const int fd = fds[i].fd;
                if ((fds[i].revents & (POLLERR | POLLNVAL)) != 0) {
                    to_close.push_back(fd);
                    continue;
                }
                if ((fds[i].revents & POLLIN) != 0) {
                    auto it = clients.find(fd);
                    if (it != clients.end() && !handle_client_read(it->second)) {
                        to_close.push_back(fd);
                        continue;
                    }
                }
                if ((fds[i].revents & POLLHUP) != 0) {
                    to_close.push_back(fd);
                }
            }

            for (int fd : to_close) {
                ::close(fd);
                clients.erase(fd);
            }
        }

        const std::int64_t now = steady_ms();
        for (auto it = clients.begin(); it != clients.end();) {
            if ((now - it->second.last_activity_ms) > idle_timeout_ms_) {
                ::close(it->first);
                it = clients.erase(it);
            } else {
                ++it;
            }
        }
    }

    for (const auto& [fd, state] : clients) {
        ::close(fd);
    }
}

void TcpServer::accept_clients(std::unordered_map<int, ClientState>& clients) {
    while (true) {
        sockaddr_in client_addr{};
        socklen_t len = sizeof(client_addr);
        int client_fd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &len);
        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            break;
        }

        if (!set_non_blocking(client_fd)) {
            ::close(client_fd);
            continue;
        }

        ClientState state;
        state.fd = client_fd;
        state.last_activity_ms = steady_ms();
        clients.emplace(client_fd, std::move(state));
    }
}

bool TcpServer::handle_client_read(ClientState& client) {
    std::uint8_t buf[4096];
    while (true) {
        const ssize_t n = ::recv(client.fd, buf, sizeof(buf), 0);
        if (n > 0) {
            client.last_activity_ms = steady_ms();
            client.read_buffer.insert(client.read_buffer.end(), buf, buf + n);

            std::string payload;
            while (true) {
                const FrameStatus status = MessageParser::try_decode_frame(client.read_buffer, payload);
                if (status == FrameStatus::NeedMoreData) {
                    break;
                }
                if (status == FrameStatus::InvalidFrame) {
                    invalid_messages_.fetch_add(1, std::memory_order_relaxed);
                    return false;
                }
                handle_payload(client.fd, payload);
            }
        } else if (n == 0) {
            return false; // Peer closed cleanly
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return true;
            }
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
    }
}

void TcpServer::handle_payload(int client_fd, const std::string& payload) {
    auto parsed = MessageParser::parse_json(payload);
    if (!parsed.has_value()) {
        invalid_messages_.fetch_add(1, std::memory_order_relaxed);
        send_ack(client_fd, false, "invalid_message");
        return;
    }

    messages_received_.fetch_add(1, std::memory_order_relaxed);

    if (std::holds_alternative<RegisterMessage>(*parsed)) {
        const auto& reg = std::get<RegisterMessage>(*parsed);
        registry_.register_machine(reg.machine);
        send_ack(client_fd, true, "registered");
    } else if (std::holds_alternative<TelemetryMessage>(*parsed)) {
        const auto& tel = std::get<TelemetryMessage>(*parsed);
        engine_.submit({tel.machine_id, tel.reading, 0});
    }
}

void TcpServer::send_ack(int client_fd, bool ok, const std::string& reason) {
    const std::string body = std::string("{\"status\":\"") +
                             (ok ? "ok" : "error") +
                             "\",\"detail\":\"" + reason + "\"}";
    auto frame = MessageParser::encode_frame(body);
    ::send(client_fd, frame.data(), frame.size(), MSG_NOSIGNAL);
}

} // namespace forgewatch::networking
