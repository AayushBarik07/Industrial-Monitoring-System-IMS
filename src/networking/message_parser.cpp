#include "forgewatch/networking/message_parser.hpp"

#include <arpa/inet.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <cstring>

namespace forgewatch::networking {

namespace {

bool is_valid_number(double v, double min_v, double max_v) {
    return std::isfinite(v) && v >= min_v && v <= max_v;
}

} // namespace

std::optional<ParsedMessage> MessageParser::parse_json(const std::string& json_text) {
    nlohmann::json j = nlohmann::json::parse(json_text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return std::nullopt;
    }

    if (!j.contains("type") || !j["type"].is_string()) {
        return std::nullopt;
    }

    const std::string type = j["type"].get<std::string>();

    if (type == "register") {
        if (!j.contains("machine_id") || !j["machine_id"].is_string()) {
            return std::nullopt;
        }
        core::Machine m;
        m.id = j["machine_id"].get<std::string>();
        if (m.id.empty()) {
            return std::nullopt;
        }
        m.name = j.value("name", m.id);
        m.type = j.value("machine_type", "Generic");
        m.location = j.value("location", "");
        m.health = core::HealthState::Normal;
        return RegisterMessage{std::move(m)};
    }

    if (type == "telemetry") {
        if (!j.contains("machine_id") || !j["machine_id"].is_string() ||
            !j.contains("temperature") || !j["temperature"].is_number() ||
            !j.contains("vibration") || !j["vibration"].is_number() ||
            !j.contains("pressure") || !j["pressure"].is_number() ||
            !j.contains("rpm") || !j["rpm"].is_number()) {
            return std::nullopt;
        }

        TelemetryMessage msg;
        msg.machine_id = j["machine_id"].get<std::string>();
        if (msg.machine_id.empty()) {
            return std::nullopt;
        }

        msg.reading.temperature = j["temperature"].get<double>();
        msg.reading.vibration = j["vibration"].get<double>();
        msg.reading.pressure = j["pressure"].get<double>();
        msg.reading.rpm = j["rpm"].get<double>();
        msg.reading.timestamp_ms = j.value("timestamp_ms", std::int64_t{0});

        if (!is_valid_number(msg.reading.temperature, -100.0, 500.0) ||
            !is_valid_number(msg.reading.vibration, 0.0, 200.0) ||
            !is_valid_number(msg.reading.pressure, 0.0, 2000.0) ||
            !is_valid_number(msg.reading.rpm, 0.0, 50000.0)) {
            return std::nullopt;
        }

        return msg;
    }

    return std::nullopt;
}

std::string MessageParser::serialize_register(const core::Machine& machine) {
    nlohmann::json j = {
        {"type", "register"},
        {"machine_id", machine.id},
        {"name", machine.name},
        {"machine_type", machine.type},
        {"location", machine.location}
    };
    return j.dump();
}

std::string MessageParser::serialize_telemetry(const std::string& machine_id,
                                               const core::SensorData& reading) {
    nlohmann::json j = {
        {"type", "telemetry"},
        {"machine_id", machine_id},
        {"temperature", reading.temperature},
        {"vibration", reading.vibration},
        {"pressure", reading.pressure},
        {"rpm", reading.rpm},
        {"timestamp_ms", reading.timestamp_ms}
    };
    return j.dump();
}

std::vector<std::uint8_t> MessageParser::encode_frame(const std::string& payload) {
    const auto len = static_cast<std::uint32_t>(payload.size());
    const std::uint32_t net_len = htonl(len);

    std::vector<std::uint8_t> frame(sizeof(net_len) + payload.size());
    std::memcpy(frame.data(), &net_len, sizeof(net_len));
    if (!payload.empty()) {
        std::memcpy(frame.data() + sizeof(net_len), payload.data(), payload.size());
    }
    return frame;
}

FrameStatus MessageParser::try_decode_frame(std::vector<std::uint8_t>& buffer,
                                            std::string& payload_out) {
    if (buffer.size() < sizeof(std::uint32_t)) {
        return FrameStatus::NeedMoreData;
    }

    std::uint32_t net_len = 0;
    std::memcpy(&net_len, buffer.data(), sizeof(net_len));
    const std::uint32_t payload_len = ntohl(net_len);

    if (payload_len == 0 || payload_len > kMaxFrameBytes) {
        return FrameStatus::InvalidFrame;
    }

    const std::size_t total_len = sizeof(std::uint32_t) + payload_len;
    if (buffer.size() < total_len) {
        return FrameStatus::NeedMoreData;
    }

    payload_out.assign(reinterpret_cast<const char*>(buffer.data() + sizeof(std::uint32_t)),
                       payload_len);
    buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total_len));
    return FrameStatus::Ok;
}

} // namespace forgewatch::networking
