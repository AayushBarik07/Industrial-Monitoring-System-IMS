#include "forgewatch/simulation/sensor_generator.hpp"

#include <algorithm>
#include <chrono>

namespace forgewatch::simulation {

SensorGenerator::SensorGenerator(SimulationProfile profile, std::uint32_t seed)
    : profile_(profile), rng_(seed) {}

std::int64_t SensorGenerator::current_time_ms() {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

core::SensorData SensorGenerator::next_reading() {
    std::normal_distribution<double> temp_dist(profile_.base_temp, profile_.temp_stddev);
    std::normal_distribution<double> vib_dist(profile_.base_vibration, profile_.vibration_stddev);
    std::normal_distribution<double> press_dist(profile_.base_pressure, profile_.pressure_stddev);
    std::normal_distribution<double> rpm_dist(profile_.base_rpm, profile_.rpm_stddev);

    core::SensorData data;
    data.temperature = std::clamp(temp_dist(rng_), -20.0, 200.0);
    data.vibration = std::clamp(vib_dist(rng_), 0.0, 50.0);
    data.pressure = std::clamp(press_dist(rng_), 0.0, 500.0);
    data.rpm = std::clamp(rpm_dist(rng_), 0.0, 10000.0);
    data.timestamp_ms = current_time_ms();

    return data;
}

} // namespace forgewatch::simulation
