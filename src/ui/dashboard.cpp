#include "forgewatch/ui/dashboard.hpp"
#include "forgewatch/simulation/sensor_generator.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/dom/table.hpp>

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <thread>

namespace forgewatch::ui {

namespace {

std::string fmt_double(double v, int precision = 1) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << v;
    return oss.str();
}

ftxui::Color health_color(core::HealthState state) {
    switch (state) {
        case core::HealthState::Normal:   return ftxui::Color::GreenLight;
        case core::HealthState::Warning:  return ftxui::Color::YellowLight;
        case core::HealthState::Critical: return ftxui::Color::RedLight;
        case core::HealthState::Offline:  return ftxui::Color::GrayDark;
    }
    return ftxui::Color::White;
}

std::string fault_name(simulation::FaultType f) {
    using simulation::FaultType;
    switch (f) {
        case FaultType::None:          return "None";
        case FaultType::Overheat:      return "Overheat";
        case FaultType::HighVibration: return "HighVibration";
        case FaultType::PressureSurge: return "PressureSurge";
        case FaultType::MotorStall:    return "MotorStall";
    }
    return "None";
}

simulation::FaultType next_fault(simulation::FaultType f) {
    using simulation::FaultType;
    switch (f) {
        case FaultType::None:          return FaultType::Overheat;
        case FaultType::Overheat:      return FaultType::HighVibration;
        case FaultType::HighVibration: return FaultType::PressureSurge;
        case FaultType::PressureSurge: return FaultType::MotorStall;
        case FaultType::MotorStall:    return FaultType::None;
    }
    return FaultType::None;
}

} // namespace

Dashboard::Dashboard(core::MachineRegistry& registry,
                     monitoring::AlertManager& alerts,
                     processing::ProcessingEngine& engine,
                     storage::PersistenceManager& persistence,
                     networking::TcpServer& tcp_server,
                     networking::UdpReceiver& udp_receiver,
                     simulation::FaultInjector* fault_injector)
    : registry_(registry),
      alerts_(alerts),
      engine_(engine),
      persistence_(persistence),
      tcp_server_(tcp_server),
      udp_receiver_(udp_receiver),
      fault_injector_(fault_injector) {}

DashboardSnapshot Dashboard::capture_snapshot(const std::string& selected_machine_id) const {
    DashboardSnapshot snap;
    snap.machines = registry_.list_machines();
    std::sort(snap.machines.begin(), snap.machines.end(),
              [](const core::Machine& a, const core::Machine& b) {
                  return a.id < b.id;
              });

    for (const auto& m : snap.machines) {
        switch (m.health) {
            case core::HealthState::Normal:   ++snap.normal_count; break;
            case core::HealthState::Warning:  ++snap.warning_count; break;
            case core::HealthState::Critical: ++snap.critical_count; break;
            case core::HealthState::Offline:  ++snap.offline_count; break;
        }
    }

    snap.active_alerts = alerts_.list_active_alerts();
    snap.perf = engine_.metrics();
    snap.persisted_count = persistence_.persisted_readings_count();
    snap.tcp_rx = tcp_server_.messages_received();
    snap.udp_rx = udp_receiver_.packets_received();

    if (!selected_machine_id.empty()) {
        snap.selected_history = persistence_.query_recent_readings(selected_machine_id, 10);
    }
    return snap;
}

void Dashboard::run(std::atomic<bool>& external_running) {
    using namespace ftxui;

    auto screen = ScreenInteractive::Fullscreen();
    int active_tab = 0;
    std::size_t selected_machine_idx = 0;
    std::size_t selected_alert_idx = 0;

    std::vector<std::string> tab_titles = {
        "1: Monitor",
        "2: Alerts",
        "3: Machine Details",
        "4: Performance"
    };
    auto tab_toggle = Toggle(&tab_titles, &active_tab);

    auto renderer = Renderer(tab_toggle, [&] {
        std::string selected_id;
        auto pre_machines = registry_.list_machines();
        std::sort(pre_machines.begin(), pre_machines.end(),
                  [](const core::Machine& a, const core::Machine& b) { return a.id < b.id; });
        if (!pre_machines.empty()) {
            if (selected_machine_idx >= pre_machines.size()) {
                selected_machine_idx = pre_machines.size() - 1;
            }
            selected_id = pre_machines[selected_machine_idx].id;
        }

        const DashboardSnapshot snap = capture_snapshot(selected_id);

        if (!snap.active_alerts.empty() && selected_alert_idx >= snap.active_alerts.size()) {
            selected_alert_idx = snap.active_alerts.size() - 1;
        }

        core::HealthState system_health = core::HealthState::Normal;
        if (snap.critical_count > 0) {
            system_health = core::HealthState::Critical;
        } else if (snap.warning_count > 0 || snap.offline_count > 0) {
            system_health = core::HealthState::Warning;
        }

        // Section 1: System Overview (always visible header)
        auto overview_box = vbox({
            hbox({
                text(" ORVEX ") | bold | inverted,
                text(" Industrial Monitoring & Fault Detection  "),
                filler(),
                text("System: "),
                text(" " + core::to_string(system_health) + " ") | bold | color(health_color(system_health)),
            }),
            separator(),
            hbox({
                text(" Total: " + std::to_string(snap.machines.size()) + "  "),
                text("Normal: " + std::to_string(snap.normal_count) + "  ") | color(Color::GreenLight),
                text("Warning: " + std::to_string(snap.warning_count) + "  ") | color(Color::YellowLight),
                text("Critical: " + std::to_string(snap.critical_count) + "  ") | color(Color::RedLight),
                text("Offline: " + std::to_string(snap.offline_count) + "  ") | color(Color::GrayDark),
                filler(),
                text("Active Alerts: " + std::to_string(snap.active_alerts.size()) + " ") |
                    (snap.active_alerts.empty() ? color(Color::GreenLight) : color(Color::RedLight) | bold),
            }),
        }) | border;

        Element body;

        if (active_tab == 0) {
            // Section 2: Machine Monitor
            if (snap.machines.empty()) {
                body = text("No machines registered yet. Start forgewatch_sim or run with --simulate N.") | center | flex;
            } else {
                std::vector<std::vector<Element>> rows;
                rows.push_back({
                    text("Sel") | bold,
                    text("ID") | bold,
                    text("Name") | bold,
                    text("Status") | bold,
                    text("Temp (C)") | bold,
                    text("Vib (mm/s)") | bold,
                    text("Press (bar)") | bold,
                    text("RPM") | bold,
                });

                for (std::size_t i = 0; i < snap.machines.size(); ++i) {
                    const auto& m = snap.machines[i];
                    const bool is_sel = (i == selected_machine_idx);
                    rows.push_back({
                        text(is_sel ? ">" : " ") | bold,
                        text(m.id),
                        text(m.name),
                        text(core::to_string(m.health)) | color(health_color(m.health)) | bold,
                        text(fmt_double(m.latest_reading.temperature)),
                        text(fmt_double(m.latest_reading.vibration, 2)),
                        text(fmt_double(m.latest_reading.pressure)),
                        text(fmt_double(m.latest_reading.rpm, 0)),
                    });
                }

                Table table(rows);
                table.SelectAll().SeparatorVertical(LIGHT);
                table.SelectRow(0).Border(LIGHT);
                body = window(text(" Machine Monitor (Up/Down to select) "), table.Render() | yframe) | flex;
            }
        } else if (active_tab == 1) {
            // Section 3: Alerts
            if (snap.active_alerts.empty()) {
                body = window(text(" Active Alerts "), text("No active alerts. All systems nominal.") | color(Color::GreenLight) | center) | flex;
            } else {
                std::vector<std::vector<Element>> rows;
                rows.push_back({
                    text("Sel") | bold,
                    text("ID") | bold,
                    text("Machine") | bold,
                    text("Severity") | bold,
                    text("Metric") | bold,
                    text("Ack") | bold,
                    text("Message") | bold,
                });

                for (std::size_t i = 0; i < snap.active_alerts.size(); ++i) {
                    const auto& a = snap.active_alerts[i];
                    const bool is_sel = (i == selected_alert_idx);
                    rows.push_back({
                        text(is_sel ? ">" : " ") | bold,
                        text("#" + std::to_string(a.id)),
                        text(a.machine_id),
                        text(core::to_string(a.severity)) | color(health_color(a.severity)) | bold,
                        text(a.metric),
                        text(a.acknowledged ? "YES" : "NO") | color(a.acknowledged ? Color::GreenLight : Color::YellowLight),
                        text(a.message),
                    });
                }

                Table table(rows);
                table.SelectAll().SeparatorVertical(LIGHT);
                table.SelectRow(0).Border(LIGHT);
                body = window(text(" Active Alerts (Up/Down select, 'a' acknowledge) "), table.Render() | yframe) | flex;
            }
        } else if (active_tab == 2) {
            // Section 4: Machine Details & Historical Readings
            if (snap.machines.empty()) {
                body = text("No machine selected.") | center | flex;
            } else {
                const auto& m = snap.machines[selected_machine_idx];
                std::vector<Element> hist_lines;
                for (const auto& r : snap.selected_history) {
                    hist_lines.push_back(text(
                        "ts=" + std::to_string(r.timestamp_ms) +
                        " | T=" + fmt_double(r.temperature) + "C" +
                        " | V=" + fmt_double(r.vibration, 2) +
                        " | P=" + fmt_double(r.pressure) +
                        " | RPM=" + fmt_double(r.rpm, 0)));
                }
                if (hist_lines.empty()) {
                    hist_lines.push_back(text("No historical readings persisted yet.") | dim);
                }

                std::string fault_str = fault_injector_
                    ? fault_name(fault_injector_->get_fault(m.id))
                    : "External Simulator";

                body = hbox({
                    window(text(" Machine Profile "), vbox({
                        text("ID:       " + m.id),
                        text("Name:     " + m.name),
                        text("Type:     " + m.type),
                        text("Location: " + m.location),
                        hbox({text("Health:   "), text(core::to_string(m.health)) | color(health_color(m.health)) | bold}),
                        text("Fault:    " + fault_str),
                        separator(),
                        text("Thresholds:") | bold,
                        text("  Temp Warn/Crit:  " + fmt_double(m.thresholds.temp_warning) + " / " + fmt_double(m.thresholds.temp_critical) + " C"),
                        text("  Vib  Warn/Crit:  " + fmt_double(m.thresholds.vibration_warning) + " / " + fmt_double(m.thresholds.vibration_critical) + " mm/s"),
                        text("  Pres Warn/Crit:  " + fmt_double(m.thresholds.pressure_warning) + " / " + fmt_double(m.thresholds.pressure_critical) + " bar"),
                        text("  RPM  Min/Max:    " + fmt_double(m.thresholds.rpm_min_warning, 0) + " / " + fmt_double(m.thresholds.rpm_max_critical, 0)),
                    })) | size(WIDTH, GREATER_THAN, 42),
                    window(text(" Recent SQLite History (Last 10) "), vbox(std::move(hist_lines)) | yframe) | flex,
                }) | flex;
            }
        } else {
            // Section 5: System Performance
            const float q_ratio = snap.perf.queue_capacity > 0
                ? static_cast<float>(snap.perf.queue_size) / static_cast<float>(snap.perf.queue_capacity)
                : 0.0f;

            body = window(text(" System Performance & Telemetry Pipeline "), vbox({
                hbox({text("Queue Utilization: "), gauge(q_ratio) | flex,
                      text(" " + std::to_string(snap.perf.queue_size) + "/" + std::to_string(snap.perf.queue_capacity))}),
                separator(),
                text("Worker Threads:      " + std::to_string(snap.perf.worker_count) +
                     " (Active: " + std::to_string(snap.perf.active_workers) + ")"),
                text("Processed Messages:  " + std::to_string(snap.perf.processed_count)),
                text("Dropped Messages:    " + std::to_string(snap.perf.dropped_count)),
                text("Persisted to SQLite: " + std::to_string(snap.persisted_count)),
                text("TCP Messages Rx:     " + std::to_string(snap.tcp_rx)),
                text("UDP Packets Rx:      " + std::to_string(snap.udp_rx)),
                text("Avg Latency:         " + fmt_double(snap.perf.avg_latency_us, 1) + " us"),
                text("Max Latency:         " + std::to_string(snap.perf.max_latency_us) + " us"),
            })) | flex;
        }

        auto footer = hbox({
            text(" [1-4/Tab] Switch View  [Up/Down] Select  [a] Ack Alert  "),
            text(fault_injector_ ? "[f] Cycle Fault  " : ""),
            text("[q] Quit "),
        }) | dim;

        return vbox({
            overview_box,
            tab_toggle->Render() | center,
            body,
            footer,
        });
    });

    auto main_component = CatchEvent(renderer, [&](Event event) {
        if (event == Event::Character('q') || event == Event::Character('Q') || event == Event::Escape) {
            external_running.store(false);
            screen.ExitLoopClosure()();
            return true;
        }
        if (event == Event::Character('1')) { active_tab = 0; return true; }
        if (event == Event::Character('2')) { active_tab = 1; return true; }
        if (event == Event::Character('3')) { active_tab = 2; return true; }
        if (event == Event::Character('4')) { active_tab = 3; return true; }
        if (event == Event::Tab) {
            active_tab = (active_tab + 1) % 4;
            return true;
        }
        if (event == Event::ArrowUp || event == Event::Character('k')) {
            if (active_tab == 1) {
                if (selected_alert_idx > 0) --selected_alert_idx;
            } else {
                if (selected_machine_idx > 0) --selected_machine_idx;
            }
            return true;
        }
        if (event == Event::ArrowDown || event == Event::Character('j')) {
            if (active_tab == 1) {
                ++selected_alert_idx;
            } else {
                ++selected_machine_idx;
            }
            return true;
        }
        if (event == Event::Character('a') || event == Event::Character('A')) {
            auto active = alerts_.list_active_alerts();
            if (!active.empty() && selected_alert_idx < active.size()) {
                alerts_.acknowledge(active[selected_alert_idx].id,
                                    simulation::SensorGenerator::current_time_ms());
            }
            return true;
        }
        if ((event == Event::Character('f') || event == Event::Character('F')) && fault_injector_) {
            auto machines = registry_.list_machines();
            std::sort(machines.begin(), machines.end(),
                      [](const core::Machine& a, const core::Machine& b) { return a.id < b.id; });
            if (!machines.empty() && selected_machine_idx < machines.size()) {
                const std::string& id = machines[selected_machine_idx].id;
                fault_injector_->set_fault(id, next_fault(fault_injector_->get_fault(id)));
            }
            return true;
        }
        return false;
    });

    std::atomic<bool> ui_alive{true};
    std::thread refresher([&] {
        while (ui_alive.load() && external_running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            screen.PostEvent(Event::Custom);
        }
        if (!external_running.load()) {
            screen.ExitLoopClosure()();
        }
    });

    screen.Loop(main_component);
    ui_alive.store(false);
    if (refresher.joinable()) {
        refresher.join();
    }
}

} // namespace forgewatch::ui
