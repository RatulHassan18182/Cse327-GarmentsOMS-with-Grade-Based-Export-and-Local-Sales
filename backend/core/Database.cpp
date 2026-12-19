#include "core/Database.h"

#include <algorithm>
#include <memory>
#include <stdexcept>

using namespace std;

Database& Database::instance() {
    static Database database;
    return database;
}

Database::~Database() {
    if (connection_) mysql_close(connection_);
}

void Database::connect(const Config& config) {
    config_ = config;
    connection_ = mysql_init(nullptr);
    if (!connection_) throw runtime_error("mysql_init failed");

    if (!mysql_real_connect(connection_, config.dbHost.c_str(), config.dbUser.c_str(),
                            config.dbPassword.c_str(), config.dbName.c_str(),
                            static_cast<unsigned>(config.dbPort), nullptr, 0)) {
        string error = mysql_error(connection_);
        mysql_close(connection_);
        connection_ = nullptr;
        throw runtime_error("Cannot connect to MySQL: " + error);
    }
    mysql_set_character_set(connection_, "utf8mb4");
}

// MySQL closes connections that sit idle for hours. Before each statement we
// check the connection and open a new one if needed. We never do this in the
// middle of a transaction, because a new connection would lose it.
void Database::reconnectIfNeeded() {
    if (inTransaction_) return;
    if (connection_ && mysql_ping(connection_) == 0) return;
    if (connection_) mysql_close(connection_);
    connection_ = nullptr;
    connect(config_);
}

MYSQL_STMT* Database::prepareAndRun(const string& sql, const vector<string>& params) {
    MYSQL_STMT* statement = mysql_stmt_init(connection_);
    if (!statement) throw runtime_error("mysql_stmt_init failed");

    auto fail = [statement](const string& step) {
        string error = mysql_stmt_error(statement);
        mysql_stmt_close(statement);
        throw runtime_error(step + " failed: " + error);
    };

    if (mysql_stmt_prepare(statement, sql.c_str(), sql.size()) != 0) fail("Prepare");

    vector<MYSQL_BIND> values(params.size());
    for (size_t i = 0; i < params.size(); ++i) {
        values[i].buffer_type   = MYSQL_TYPE_STRING;
        values[i].buffer        = const_cast<char*>(params[i].data());
        values[i].buffer_length = params[i].size();
    }
    if (!params.empty() && mysql_stmt_bind_param(statement, values.data()) != 0) fail("Bind");

    if (mysql_stmt_execute(statement) != 0) fail("Query");
    return statement;
}

vector<Database::Row> Database::query(const string& sql, const vector<string>& params) {
    lock_guard<recursive_mutex> guard(lock_);
    reconnectIfNeeded();
    MYSQL_STMT* statement = prepareAndRun(sql, params);
    vector<Row> rows;

    MYSQL_RES* columnInfo = mysql_stmt_result_metadata(statement);
    if (!columnInfo) {
        mysql_stmt_close(statement);
        return rows;
    }

    // Load all rows, and let MySQL tell us the longest value in each column
    // so we can make buffers big enough.
    bool updateMaxLength = true;
    mysql_stmt_attr_set(statement, STMT_ATTR_UPDATE_MAX_LENGTH, &updateMaxLength);
    if (mysql_stmt_store_result(statement) != 0) {
        string error = mysql_stmt_error(statement);
        mysql_free_result(columnInfo);
        mysql_stmt_close(statement);
        throw runtime_error("Reading result failed: " + error);
    }

    const unsigned columnCount = mysql_num_fields(columnInfo);
    MYSQL_FIELD* columns = mysql_fetch_fields(columnInfo);

    vector<vector<char>> buffers(columnCount);
    vector<unsigned long> lengths(columnCount);
    unique_ptr<bool[]> isNull(new bool[columnCount]());
    vector<MYSQL_BIND> outputs(columnCount);

    for (unsigned i = 0; i < columnCount; ++i) {
        unsigned long size = max(columns[i].max_length, min(columns[i].length, 1024UL)) + 1;
        buffers[i].resize(size);
        outputs[i].buffer_type   = MYSQL_TYPE_STRING;
        outputs[i].buffer        = buffers[i].data();
        outputs[i].buffer_length = size;
        outputs[i].length        = &lengths[i];
        outputs[i].is_null       = &isNull[i];
    }
    mysql_stmt_bind_result(statement, outputs.data());

    int status;
    while ((status = mysql_stmt_fetch(statement)) == 0 || status == MYSQL_DATA_TRUNCATED) {
        Row row;
        for (unsigned i = 0; i < columnCount; ++i) {
            if (isNull[i]) row.emplace_back();
            else row.emplace_back(buffers[i].data(), min<size_t>(lengths[i], buffers[i].size()));
        }
        rows.push_back(std::move(row));
    }

    mysql_free_result(columnInfo);
    mysql_stmt_close(statement);
    return rows;
}

long long Database::execute(const string& sql, const vector<string>& params) {
    lock_guard<recursive_mutex> guard(lock_);
    reconnectIfNeeded();
    MYSQL_STMT* statement = prepareAndRun(sql, params);
    long long newId = static_cast<long long>(mysql_stmt_insert_id(statement));
    mysql_stmt_close(statement);
    return newId;
}

// A transaction keeps the lock from beginTransaction() until commit() or
// rollback(), so no other request can run SQL in the middle of it.
void Database::beginTransaction() {
    lock_.lock();
    try {
        reconnectIfNeeded();
        if (mysql_query(connection_, "START TRANSACTION") != 0) {
            throw runtime_error(string("START TRANSACTION failed: ") + mysql_error(connection_));
        }
    } catch (...) {
        lock_.unlock();
        throw;
    }
    inTransaction_ = true;
}

void Database::commit() {
    inTransaction_ = false;
    bool failed = mysql_commit(connection_) != 0;
    string error = failed ? mysql_error(connection_) : "";
    lock_.unlock();
    if (failed) throw runtime_error("COMMIT failed: " + error);
}

void Database::rollback() {
    inTransaction_ = false;
    mysql_rollback(connection_);
    lock_.unlock();
}
