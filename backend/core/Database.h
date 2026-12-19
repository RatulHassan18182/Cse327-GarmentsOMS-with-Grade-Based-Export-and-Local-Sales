#pragma once
#include <mutex>
#include <string>
#include <vector>
#include <mysql.h>

#include "core/Config.h"

using namespace std;

// Prepared statements only: "?" values are sent as data, so input can't change the SQL.
// All requests share this one connection; a lock makes them take turns.
class Database {
public:
    using Row = vector<string>;

    static Database& instance();

    void connect(const Config& config);

    vector<Row> query(const string& sql, const vector<string>& params = {});

    long long execute(const string& sql, const vector<string>& params = {});

    void beginTransaction();
    void commit();
    void rollback();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

private:
    Database() = default;
    ~Database();

    void reconnectIfNeeded();
    MYSQL_STMT* prepareAndRun(const string& sql, const vector<string>& params);

    Config config_;
    MYSQL* connection_ = nullptr;
    bool inTransaction_ = false;

    // "recursive" so the thread that started a transaction can keep running
    // queries while it holds the lock until commit() or rollback().
    recursive_mutex lock_;
};
