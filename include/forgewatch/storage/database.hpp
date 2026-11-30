#pragma once

#include <mutex>
#include <sqlite3.h>
#include <string>

namespace forgewatch::storage {

class Database {
public:
    explicit Database(std::string path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    bool open();
    void close();

    bool execute(const std::string& sql);
    bool init_schema();

    sqlite3* handle() const noexcept { return db_; }
    std::mutex& mutex() noexcept { return mutex_; }

private:
    std::string path_;
    sqlite3* db_ = nullptr;
    std::mutex mutex_;
};

} // namespace forgewatch::storage
