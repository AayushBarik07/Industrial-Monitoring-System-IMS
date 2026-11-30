#include "forgewatch/monitoring/trend_analyzer.hpp"

#include <sstream>

namespace forgewatch::monitoring {

TrendAnalyzer::TrendAnalyzer(TrendConfig config) : config_(config) {}

void TrendAnalyzer::clear(const std::string& machine_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    history_.erase(machine_id);
}

std::vector<FaultFinding> TrendAnalyzer::record_and_check(const std::string& machine_id,
                                                          const core::SensorData& reading) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& window = history_[machine_id];
    window.push_back(reading);
    if (window.size() > config_.window_size) {
        window.pop_front();
    }

    std::vector<FaultFinding> findings;
    if (window.size() < config_.window_size || config_.window_size < 2) {
        return findings;
    }

    const std::size_t half = window.size() / 2;
    double temp_first = 0.0;
    double temp_second = 0.0;
    double vib_first = 0.0;
    double vib_second = 0.0;

    for (std::size_t i = 0; i < half; ++i) {
        temp_first += window[i].temperature;
        vib_first += window[i].vibration;
    }
    for (std::size_t i = half; i < window.size(); ++i) {
        temp_second += window[i].temperature;
        vib_second += window[i].vibration;
    }

    const auto first_count = static_cast<double>(half);
    const auto second_count = static_cast<double>(window.size() - half);

    const double temp_delta = (temp_second / second_count) - (temp_first / first_count);
    if (temp_delta >= config_.temp_rise_warning) {
        std::ostringstream oss;
        oss << "Temperature rising trend detected (+" << temp_delta << " C)";
        findings.push_back({core::HealthState::Warning, "temperature_trend", oss.str()});
    }

    const double vib_delta = (vib_second / second_count) - (vib_first / first_count);
    if (vib_delta >= config_.vibration_rise_warning) {
        std::ostringstream oss;
        oss << "Vibration rising trend detected (+" << vib_delta << " mm/s)";
        findings.push_back({core::HealthState::Warning, "vibration_trend", oss.str()});
    }

    return findings;
}

} // namespace forgewatch::monitoring
