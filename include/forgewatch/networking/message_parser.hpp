#pragma once

#include "forgewatch/core/types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace forgewatch::networking {

struct RegisterMessage {
    core::Machine machine;
};

struct TelemetryMessage {
    std::string machine_id;
    core::SensorData reading;
};

using ParsedMessage = std::variant<RegisterMessage, TelemetryMessage>;

enum class FrameStatus {
    Ok,
    NeedMoreData,
    InvalidFrame
};

class MessageParser {
public:
    static constexpr std::uint32_t kMaxFrameBytes = 65536;

    static std::optional<ParsedMessage> parse_json(const std::string& json_text);

    static std::string serialize_register(const core::Machine& machine);
    static std::string serialize_telemetry(const std::string& machine_id,
                                           const core::SensorData& reading);

    static std::vector<std::uint8_t> encode_frame(const std::string& payload);
    static FrameStatus try_decode_frame(std::vector<std::uint8_t>& buffer,
                                        std::string& payload_out);
};

} // namespace forgewatch::networking
