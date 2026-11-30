#pragma once

#include "forgewatch/core/types.hpp"

#include <cstdint>
#include <random>

namespace forgewatch::simulation {

struct SimulationProfile {
    double base_temp = 55.0;
    double temp_stddev = 1.5;

    double base_vibration = 1.8;
    double vibration_stddev = 0.25;

    double base_pressure = 95.0;
    double pressure_stddev = 2.0;

    double base_rpm = 1800.0;
    double rpm_stddev = 30.0;
};

class SensorGenerator {
public:
    explicit SensorGenerator(SimulationProfile profile = {},
                             std::uint32_t seed = std::random_device{}());

    core::SensorData next_reading();
    static std::int64_t current_time_ms();

private:
    SimulationProfile profile_;
    std::mt19937 rng_;
};

} // namespace forgewatch::simulation
