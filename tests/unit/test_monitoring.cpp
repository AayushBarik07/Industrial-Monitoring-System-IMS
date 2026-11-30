#include "forgewatch/monitoring/alert_manager.hpp"
#include "forgewatch/monitoring/fault_detector.hpp"
#include "forgewatch/monitoring/trend_analyzer.hpp"

#include <gtest/gtest.h>

namespace {

using namespace forgewatch::core;
using namespace forgewatch::monitoring;

TEST(FaultDetectorTest, NormalReadingProducesNoFindings) {
    FaultDetector detector;
    MachineThresholds t;
    SensorData reading{55.0, 1.8, 95.0, 1800.0, 1000};

    auto res = detector.evaluate(reading, t);
    EXPECT_EQ(res.overall_state, HealthState::Normal);
    EXPECT_TRUE(res.findings.empty());
}

TEST(FaultDetectorTest, EscalatesWarningToCritical) {
    FaultDetector detector;
    MachineThresholds t;
    SensorData reading{95.0, 1.8, 125.0, 1800.0, 1000};

    auto res = detector.evaluate(reading, t);
    EXPECT_EQ(res.overall_state, HealthState::Critical);
    ASSERT_EQ(res.findings.size(), 2u);
}

TEST(FaultDetectorTest, DetectsLowRpmStall) {
    FaultDetector detector;
    MachineThresholds t;
    SensorData reading{55.0, 1.8, 95.0, 200.0, 1000};

    auto res = detector.evaluate(reading, t);
    EXPECT_EQ(res.overall_state, HealthState::Warning);
    ASSERT_EQ(res.findings.size(), 1u);
    EXPECT_EQ(res.findings[0].metric, "rpm");
}

TEST(TrendAnalyzerTest, DetectsGradualTemperatureRise) {
    TrendAnalyzer trend({6, 5.0, 1.0});
    for (int i = 0; i < 6; ++i) {
        SensorData r{60.0 + i * 2.0, 1.5, 95.0, 1800.0, 1000 + i * 500};
        auto findings = trend.record_and_check("M-1", r);
        if (i < 5) {
            EXPECT_TRUE(findings.empty());
        } else {
            ASSERT_EQ(findings.size(), 1u);
            EXPECT_EQ(findings[0].metric, "temperature_trend");
        }
    }
}

TEST(AlertManagerTest, DeduplicatesAcknowledgeAndResolves) {
    AlertManager mgr;
    auto id1 = mgr.raise_alert("M-1", HealthState::Warning, "temperature", "High", 1000);
    auto id2 = mgr.raise_alert("M-1", HealthState::Critical, "temperature", "Critical", 2000);

    EXPECT_EQ(id1, id2);
    auto active = mgr.list_active_alerts();
    ASSERT_EQ(active.size(), 1u);
    EXPECT_EQ(active[0].severity, HealthState::Critical);

    EXPECT_TRUE(mgr.acknowledge(id1, 2500));
    EXPECT_FALSE(mgr.acknowledge(id1, 2600));

    EXPECT_TRUE(mgr.resolve("M-1", "temperature", 3000));
    EXPECT_TRUE(mgr.list_active_alerts().empty());
}

} // namespace
