#pragma once

#include "forgewatch/processing/processing_engine.hpp"

#include <atomic>
#include <cstdint>
#include <thread>

namespace forgewatch::networking {

class UdpReceiver {
public:
    UdpReceiver(std::uint16_t port, processing::ProcessingEngine& engine);
    ~UdpReceiver();

    UdpReceiver(const UdpReceiver&) = delete;
    UdpReceiver& operator=(const UdpReceiver&) = delete;

    bool start();
    void stop();

    std::uint64_t packets_received() const noexcept;
    std::uint64_t invalid_packets() const noexcept;

private:
    void recv_loop();

    std::uint16_t port_;
    processing::ProcessingEngine& engine_;

    int sock_fd_ = -1;
    std::atomic<bool> running_{false};
    std::thread recv_thread_;

    std::atomic<std::uint64_t> packets_received_{0};
    std::atomic<std::uint64_t> invalid_packets_{0};
};

} // namespace forgewatch::networking
