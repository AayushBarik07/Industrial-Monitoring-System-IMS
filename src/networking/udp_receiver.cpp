#include "forgewatch/networking/udp_receiver.hpp"
#include "forgewatch/networking/message_parser.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <vector>

namespace forgewatch::networking {

UdpReceiver::UdpReceiver(std::uint16_t port, processing::ProcessingEngine& engine)
    : port_(port), engine_(engine) {}

UdpReceiver::~UdpReceiver() {
    stop();
}

bool UdpReceiver::start() {
    if (running_.load()) {
        return true;
    }

    sock_fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock_fd_ < 0) {
        return false;
    }

    int opt = 1;
    ::setsockopt(sock_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    int flags = fcntl(sock_fd_, F_GETFL, 0);
    if (flags < 0 || fcntl(sock_fd_, F_SETFL, flags | O_NONBLOCK) < 0) {
        ::close(sock_fd_);
        sock_fd_ = -1;
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port_);

    if (::bind(sock_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(sock_fd_);
        sock_fd_ = -1;
        return false;
    }

    running_.store(true);
    recv_thread_ = std::thread(&UdpReceiver::recv_loop, this);
    return true;
}

void UdpReceiver::stop() {
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false)) {
        return;
    }

    if (recv_thread_.joinable()) {
        recv_thread_.join();
    }

    if (sock_fd_ >= 0) {
        ::close(sock_fd_);
        sock_fd_ = -1;
    }
}

std::uint64_t UdpReceiver::packets_received() const noexcept {
    return packets_received_.load(std::memory_order_relaxed);
}

std::uint64_t UdpReceiver::invalid_packets() const noexcept {
    return invalid_packets_.load(std::memory_order_relaxed);
}

void UdpReceiver::recv_loop() {
    std::vector<char> buffer(65536);

    while (running_.load()) {
        pollfd pfd{sock_fd_, POLLIN, 0};
        const int ready = ::poll(&pfd, 1, 100);
        if (ready <= 0) {
            if (ready < 0 && errno != EINTR) {
                break;
            }
            continue;
        }

        while (running_.load()) {
            sockaddr_in sender{};
            socklen_t sender_len = sizeof(sender);
            const ssize_t n = ::recvfrom(sock_fd_, buffer.data(), buffer.size(), 0,
                                         reinterpret_cast<sockaddr*>(&sender), &sender_len);
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                if (errno == EINTR) {
                    continue;
                }
                break;
            }

            packets_received_.fetch_add(1, std::memory_order_relaxed);
            std::string payload(buffer.data(), static_cast<std::size_t>(n));
            auto parsed = MessageParser::parse_json(payload);
            if (!parsed.has_value() || !std::holds_alternative<TelemetryMessage>(*parsed)) {
                invalid_packets_.fetch_add(1, std::memory_order_relaxed);
                continue;
            }

            const auto& tel = std::get<TelemetryMessage>(*parsed);
            engine_.try_submit({tel.machine_id, tel.reading, 0});
        }
    }
}

} // namespace forgewatch::networking
