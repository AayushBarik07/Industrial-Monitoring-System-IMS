#include "forgewatch/storage/database.hpp"

namespace forgewatch::storage {

Database::Database(std::string path) : path_(std::move(path)) {}

Database::~Database() {
    close();
}

bool Database::open() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (db_ != nullptr) {
        return true;
    }

    const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
    if (sqlite3_open_v2(path_.c_str(), &db_, flags, nullptr) != SQLITE_OK) {
        if (db_ != nullptr) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        return false;
    }

    sqlite3_busy_timeout(db_, 5000);
    return true;
}

void Database::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (db_ != nullptr) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool Database::execute(const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (db_ == nullptr) {
        return false;
    }
    char* err_msg = nullptr;
    const int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);
    if (err_msg != nullptr) {
        sqlite3_free(err_msg);
    }
    return rc == SQLITE_OK;
}

bool Database::init_schema() {
    if (!execute("PRAGMA journal_mode=WAL;") ||
        !execute("PRAGMA synchronous=NORMAL;") ||
        !execute("PRAGMA foreign_keys=ON;")) {
        return false;
    }

    const char* schema_sql = R"sql(
        CREATE TABLE IF NOT EXISTS machines (
            id              TEXT PRIMARY KEY,
            name            TEXT NOT NULL,
            type            TEXT NOT NULL,
            location        TEXT NOT NULL DEFAULT '',
            health_state    TEXT NOT NULL DEFAULT 'Offline',
            config_json     TEXT NOT NULL DEFAULT '{}',
            registered_at   INTEGER NOT NULL,
            last_seen_at    INTEGER NOT NULL
        );

        CREATE TABLE IF NOT EXISTS sensor_readings (
            id              INTEGER PRIMARY KEY AUTOINCREMENT,
            machine_id      TEXT NOT NULL,
            timestamp_ms    INTEGER NOT NULL,
            temperature     REAL NOT NULL,
            vibration       REAL NOT NULL,
            pressure        REAL NOT NULL,
            rpm             REAL NOT NULL,
            FOREIGN KEY (machine_id) REFERENCES machines(id) ON DELETE CASCADE
        );

        CREATE INDEX IF NOT EXISTS idx_readings_machine_time
            ON sensor_readings(machine_id, timestamp_ms DESC);

        CREATE TABLE IF NOT EXISTS alerts (
            id              INTEGER PRIMARY KEY,
            machine_id      TEXT NOT NULL,
            severity        TEXT NOT NULL,
            metric          TEXT NOT NULL,
            message         TEXT NOT NULL,
            triggered_at    INTEGER NOT NULL,
            acknowledged    INTEGER NOT NULL DEFAULT 0,
            acknowledged_at INTEGER NOT NULL DEFAULT 0,
            resolved_at     INTEGER NOT NULL DEFAULT 0,
            FOREIGN KEY (machine_id) REFERENCES machines(id) ON DELETE CASCADE
        );

        CREATE INDEX IF NOT EXISTS idx_alerts_active
            ON alerts(resolved_at, triggered_at DESC);
    )sql";

    return execute(schema_sql);
}

} // namespace forgewatch::storage
