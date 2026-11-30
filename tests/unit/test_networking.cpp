#include "forgewatch/networking/message_parser.hpp"

#include <gtest/gtest.h>

namespace {

using namespace forgewatch::networking;
using namespace forgewatch::core;

TEST(MessageParserTest, ParsesValidRegisterAndTelemetry) {
    Machine m;
    m.id = "M-10";
    m.name = "Pump 10";
    m.type = "Pump";
    m.location = "Bay 3";

    auto parsed_reg = MessageParser::parse_json(MessageParser::serialize_register(m));
    ASSERT_TRUE(parsed_reg.has_value());
    ASSERT_TRUE(std::holds_alternative<RegisterMessage>(*parsed_reg));
    EXPECT_EQ(std::get<RegisterMessage>(*parsed_reg).machine.id, "M-10");

    SensorData d{64.5, 2.2, 101.0, 1750.0, 123456};
    auto parsed_tel = MessageParser::parse_json(MessageParser::serialize_telemetry("M-10", d));
    ASSERT_TRUE(parsed_tel.has_value());
    ASSERT_TRUE(std::holds_alternative<TelemetryMessage>(*parsed_tel));
    EXPECT_DOUBLE_EQ(std::get<TelemetryMessage>(*parsed_tel).reading.temperature, 64.5);
}

TEST(MessageParserTest, RejectsMalformedAndOutOfRangeJson) {
    EXPECT_FALSE(MessageParser::parse_json("{not json").has_value());
    EXPECT_FALSE(MessageParser::parse_json(R"({"type":"telemetry","machine_id":"M-1"})").has_value());
    EXPECT_FALSE(MessageParser::parse_json(
        R"({"type":"telemetry","machine_id":"M-1","temperature":55,"vibration":1,"pressure":95,"rpm":-50})")
        .has_value());
}

TEST(MessageParserTest, HandlesPartialAndCoalescedFrames) {
    auto f1 = MessageParser::encode_frame("hello");
    auto f2 = MessageParser::encode_frame("world");

    std::vector<std::uint8_t> stream;
    stream.insert(stream.end(), f1.begin(), f1.begin() + 3); // Partial frame 1

    std::string out;
    EXPECT_EQ(MessageParser::try_decode_frame(stream, out), FrameStatus::NeedMoreData);

    stream.insert(stream.end(), f1.begin() + 3, f1.end());
    stream.insert(stream.end(), f2.begin(), f2.end()); // Coalesced frame 2

    EXPECT_EQ(MessageParser::try_decode_frame(stream, out), FrameStatus::Ok);
    EXPECT_EQ(out, "hello");
    EXPECT_EQ(MessageParser::try_decode_frame(stream, out), FrameStatus::Ok);
    EXPECT_EQ(out, "world");
    EXPECT_TRUE(stream.empty());
}

} // namespace
