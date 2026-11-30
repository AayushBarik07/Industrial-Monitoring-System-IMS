#include "forgewatch/storage/persistence_manager.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <sqlite3.h>

namespace forgewatch::storage {

namespace {

core::HealthState health_from_string(const std::string& s) {
    if (s == "Normal") return core::HealthState::Normal;
    if (s == "Warning") return core::HealthState::Warning;
    if (s == "Critical") return core::HealthState::Critical;
    return core::HealthState::Offline;
}

std::string serialize_thresholds(const core::MachineThresholds& t) {
    nlohmann::json j = {
        {"temp_warning", t.temp_warning},
        {"temp_critical", t.temp_critical},
        {"vibration_warning", t.vibration_warning},
        {"vibration_critical", t.vibration_critical},
        {"pressure_warning", t.pressure_warning},
        {"pressure_critical", t.pressure_critical},
        {"rpm_min_warning", t.rpm_min_warning},
        {"rpm_max_warning", t.rpm_max_warning},
        {"rpm_max_critical", t.rpm_max_critical}
    };
    return j.dump();
}

} // namespace

PersistenceManager::PersistenceManager(Database& db) : db_(db) {}

PersistenceManager::~PersistenceManager() {
    stop();
}

void PersistenceManager::start() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (running_) {
        return;
    }
    running_ = true;
    writer_thread_ = std::thread(&PersistenceManager::writer_loop, this);
}

void PersistenceManager::stop() {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (!running_) {
            return;
        }
        running_ = false;
    }
    cv_.notify_all();
    if (writer_thread_.joinable()) {
        writer_thread_.join();
    }
}

void PersistenceManager::enqueue_machine_upsert(const core::Machine& machine) {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        pending_machines_.push_back(machine);
    }
    cv_.notify_one();
}

void PersistenceManager::enqueue_reading(const std::string& machine_id,
                                         const core::SensorData& reading) {
    bool wake_now = false;
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        pending_readings_.push_back({machine_id, reading});
        wake_now = pending_readings_.size() >= 250;
    }
    if (wake_now) {
        cv_.notify_one();
    }
}

void PersistenceManager::enqueue_alert_upsert(const monitoring::Alert& alert) {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        pending_alerts_.push_back(alert);
    }
    cv_.notify_one();
}

std::uint64_t PersistenceManager::persisted_readings_count() const noexcept {
    return persisted_readings_.load(std::memory_order_relaxed);
}

void PersistenceManager::writer_loop() {
    while (true) {
        std::vector<core::Machine> machines;
        std::vector<ReadingRow> readings;
        std::vector<monitoring::Alert> alerts;

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            cv_.wait_for(lock, std::chrono::milliseconds(200), [this] {
                return !running_ ||
                       !pending_machines_.empty() ||
                       !pending_alerts_.empty() ||
                       pending_readings_.size() >= 250;
            });

            machines.swap(pending_machines_);
            readings.swap(pending_readings_);
            alerts.swap(pending_alerts_);

            if (!running_ && machines.empty() && readings.empty() && alerts.empty()) {
                break;
            }
        }

        if (!machines.empty() || !readings.empty() || !alerts.empty()) {
            flush_batch(machines, readings, alerts);
        }
    }
}

void PersistenceManager::flush_batch(std::vector<core::Machine>& machines,
                                     std::vector<ReadingRow>& readings,
                                     std::vector<monitoring::Alert>& alerts) {
    std::lock_guard<std::mutex> db_lock(db_.mutex());
    sqlite3* db = db_.handle();
    if (db == nullptr) {
        return;
    }

    sqlite3_exec(db, "BEGIN TRANSACTION;", nullptr, nullptr, nullptr);

    if (!machines.empty()) {
        const char* sql = R"sql(
            INSERT INTO machines (id, name, type, location, health_state, config_json, registered_at, last_seen_at)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?)
            ON CONFLICT(id) DO UPDATE SET
                name = excluded.name,
                type = excluded.type,
                location = excluded.location,
                health_state = excluded.health_state,
                config_json = excluded.config_json,
                last_seen_at = MAX(machines.last_seen_at, excluded.last_seen_at);
        )sql";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            for (const auto& m : machines) {
                const std::string health_str = core::to_string(m.health);
                const std::string cfg = serialize_thresholds(m.thresholds);
                sqlite3_bind_text(stmt, 1, m.id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 2, m.name.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, m.type.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 4, m.location.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, health_str.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 6, cfg.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 7, m.last_seen_ms);
                sqlite3_bind_int64(stmt, 8, m.last_seen_ms);
                sqlite3_step(stmt);
                sqlite3_reset(stmt);
            }
            sqlite3_finalize(stmt);
        }
    }

    if (!readings.empty()) {
        const char* ensure_machine_sql = R"sql(
            INSERT OR IGNORE INTO machines (id, name, type, location, health_state, config_json, registered_at, last_seen_at)
            VALUES (?, ?, 'Generic', '', 'Normal', '{}', ?, ?);
        )sql";
        sqlite3_stmt* ensure_stmt = nullptr;
        if (sqlite3_prepare_v2(db, ensure_machine_sql, -1, &ensure_stmt, nullptr) == SQLITE_OK) {
            for (const auto& r : readings) {
                sqlite3_bind_text(ensure_stmt, 1, r.machine_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ensure_stmt, 2, r.machine_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(ensure_stmt, 3, r.reading.timestamp_ms);
                sqlite3_bind_int64(ensure_stmt, 4, r.reading.timestamp_ms);
                sqlite3_step(ensure_stmt);
                sqlite3_reset(ensure_stmt);
            }
            sqlite3_finalize(ensure_stmt);
        }

        const char* insert_sql = R"sql(
            INSERT INTO sensor_readings (machine_id, timestamp_ms, temperature, vibration, pressure, rpm)
            VALUES (?, ?, ?, ?, ?, ?);
        )sql";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, insert_sql, -1, &stmt, nullptr) == SQLITE_OK) {
            std::uint64_t inserted = 0;
            for (const auto& r : readings) {
                sqlite3_bind_text(stmt, 1, r.machine_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 2, r.reading.timestamp_ms);
                sqlite3_bind_double(stmt, 3, r.reading.temperature);
                sqlite3_bind_double(stmt, 4, r.reading.vibration);
                sqlite3_bind_double(stmt, 5, r.reading.pressure);
                sqlite3_bind_double(stmt, 6, r.reading.rpm);
                if (sqlite3_step(stmt) == SQLITE_DONE) {
                    ++inserted;
                }
                sqlite3_reset(stmt);
            }
            sqlite3_finalize(stmt);
            persisted_readings_.fetch_add(inserted, std::memory_order_relaxed);
        }
    }

    if (!alerts.empty()) {
        const char* sql = R"sql(
            INSERT INTO alerts (id, machine_id, severity, metric, message, triggered_at, acknowledged, acknowledged_at, resolved_at)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)
            ON CONFLICT(id) DO UPDATE SET
                severity = excluded.severity,
                message = excluded.message,
                acknowledged = excluded.acknowledged,
                acknowledged_at = excluded.acknowledged_at,
                resolved_at = excluded.resolved_at;
        )sql";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            for (const auto& a : alerts) {
                const std::string sev = core::to_string(a.severity);
                sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(a.id));
                sqlite3_bind_text(stmt, 2, a.machine_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, sev.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 4, a.metric.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, a.message.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 6, a.triggered_at_ms);
                sqlite3_bind_int(stmt, 7, a.acknowledged ? 1 : 0);
                sqlite3_bind_int64(stmt, 8, a.acknowledged_at_ms);
                sqlite3_bind_int64(stmt, 9, a.resolved_at_ms);
                sqlite3_step(stmt);
                sqlite3_reset(stmt);
            }
            sqlite3_finalize(stmt);
        }
    }

    sqlite3_exec(db, "COMMIT;", nullptr, nullptr, nullptr);
}

std::vector<core::Machine> PersistenceManager::load_machines() {
    std::lock_guard<std::mutex> db_lock(db_.mutex());
    std::vector<core::Machine> result;
    sqlite3* db = db_.handle();
    if (db == nullptr) {
        return result;
    }

    const char* sql = "SELECT id, name, type, location, health_state, last_seen_at FROM machines ORDER BY id;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            core::Machine m;
            const auto* id_txt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            const auto* name_txt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            const auto* type_txt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            const auto* loc_txt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            const auto* health_txt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            m.id = id_txt ? id_txt : "";
            m.name = name_txt ? name_txt : "";
            m.type = type_txt ? type_txt : "";
            m.location = loc_txt ? loc_txt : "";
            m.health = health_from_string(health_txt ? health_txt : "Offline");
            m.last_seen_ms = sqlite3_column_int64(stmt, 5);
            result.push_back(std::move(m));
        }
        sqlite3_finalize(stmt);
    }
    return result;
}

std::vector<core::SensorData> PersistenceManager::query_recent_readings(const std::string& machine_id,
                                                                        std::size_t limit) {
    std::lock_guard<std::mutex> db_lock(db_.mutex());
    std::vector<core::SensorData> result;
    sqlite3* db = db_.handle();
    if (db == nullptr) {
        return result;
    }

    const char* sql = R"sql(
        SELECT timestamp_ms, temperature, vibration, pressure, rpm
        FROM sensor_readings
        WHERE machine_id = ?
        ORDER BY timestamp_ms DESC
        LIMIT ?;
    )sql";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, machine_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(limit));
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            core::SensorData d;
            d.timestamp_ms = sqlite3_column_int64(stmt, 0);
            d.temperature = sqlite3_column_double(stmt, 1);
            d.vibration = sqlite3_column_double(stmt, 2);
            d.pressure = sqlite3_column_double(stmt, 3);
            d.rpm = sqlite3_column_double(stmt, 4);
            result.push_back(d);
        }
        sqlite3_finalize(stmt);
    }
    return result;
}

std::vector<monitoring::Alert> PersistenceManager::query_alerts(bool active_only,
                                                                std::size_t limit) {
    std::lock_guard<std::mutex> db_lock(db_.mutex());
    std::vector<monitoring::Alert> result;
    sqlite3* db = db_.handle();
    if (db == nullptr) {
        return result;
    }

    const char* sql = active_only
        ? "SELECT id, machine_id, severity, metric, message, triggered_at, acknowledged, acknowledged_at, resolved_at FROM alerts WHERE resolved_at = 0 ORDER BY triggered_at DESC LIMIT ?;"
        : "SELECT id, machine_id, severity, metric, message, triggered_at, acknowledged, acknowledged_at, resolved_at FROM alerts ORDER BY triggered_at DESC LIMIT ?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(limit));
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            monitoring::Alert a;
            a.id = static_cast<std::uint64_t>(sqlite3_column_int64(stmt, 0));
            const auto* mid = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            const auto* sev = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
            const auto* met = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            const auto* msg = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
            a.machine_id = mid ? mid : "";
            a.severity = health_from_string(sev ? sev : "Warning");
            a.metric = met ? met : "";
            a.message = msg ? msg : "";
            a.triggered_at_ms = sqlite3_column_int64(stmt, 5);
            a.acknowledged = sqlite3_column_int(stmt, 6) != 0;
            a.acknowledged_at_ms = sqlite3_column_int64(stmt, 7);
            a.resolved_at_ms = sqlite3_column_int64(stmt, 8);
            result.push_back(std::move(a));
        }
        sqlite3_finalize(stmt);
    }
    return result;
}

std::uint64_t PersistenceManager::max_alert_id() {
    std::lock_guard<std::mutex> db_lock(db_.mutex());
    sqlite3* db = db_.handle();
    if (db == nullptr) {
        return 0;
    }
    std::uint64_t max_id = 0;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT COALESCE(MAX(id), 0) FROM alerts;", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            max_id = static_cast<std::uint64_t>(sqlite3_column_int64(stmt, 0));
        }
        sqlite3_finalize(stmt);
    }
    return max_id;
}

} // namespace forgewatch::storage
