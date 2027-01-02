#include "database.hpp"

// --record struct and singleton constructor implementations-- //

DbIdentityRecord::DbIdentityRecord() : public_key(), private_key(), display_name(""), created_at("")
{
}

DbContactRecord::DbContactRecord() : public_key(), name(""), is_saved(false), last_ip(""), last_port(0), last_seen("")
{
}

DbMessageRecord::DbMessageRecord() : id(0), peer_public_key(), direction(MSG_DIRECTION_SENT), content(""), timestamp("")
{
}

Database::Database() : m_dbMutex(), m_db(nullptr)
{
}

Database::~Database()
{
    close();
}

Database& Database::get()
{
    // Meyer's singleton guarantees thread-safe initialization
    static Database instance;
    return instance;
}

// --connection lifecycle methods-- //

bool Database::open(const std::string& db_path)
{
    std::string error_msg = "";
    int rc = SQLITE_OK;
    bool opened = false;

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        // Close any previously open handle first
        if (m_db != nullptr)
        {
            sqlite3_close(m_db);
            m_db = nullptr;
        }

        // Open SQLite file (or ":memory:")
        rc = sqlite3_open(db_path.c_str(), &m_db);
        if (rc != SQLITE_OK)
        {
            error_msg = (m_db != nullptr) ? sqlite3_errmsg(m_db) : "Failed to allocate sqlite3 handle.";
            if (m_db != nullptr)
            {
                sqlite3_close(m_db);
                m_db = nullptr;
            }
        }
        else
        {
            // Enable foreign keys, WAL mode, and initialize all 4 tables
            if (exec_sql_locked("PRAGMA foreign_keys = ON;", error_msg) &&
                exec_sql_locked("PRAGMA journal_mode = WAL;", error_msg) &&
                initialize_schema())
            {
                opened = true;
            }
            else
            {
                if (error_msg.empty() && m_db != nullptr)
                {
                    error_msg = sqlite3_errmsg(m_db);
                }

                sqlite3_close(m_db);
                m_db = nullptr;
            }
        }
    }

    // Log outside m_dbMutex to prevent lock-order deadlocks with Logger
    if (!opened && !error_msg.empty())
    {
        Logger::get().log(LogLevel::ERR, "Database open failed: " + error_msg);
    }

    return opened;
}

void Database::close()
{
    std::lock_guard<std::mutex> lock(m_dbMutex);

    // Close SQLite connection safely if open
    if (m_db != nullptr)
    {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
}

bool Database::is_open() const
{
    std::lock_guard<std::mutex> lock(m_dbMutex);
    return m_db != nullptr;
}

bool Database::initialize_schema()
{
    std::string err = "";

    // Table 1: Single permanent local identity row
    const char* sql_identity =
        "CREATE TABLE IF NOT EXISTS local_identity ("
        "id INTEGER PRIMARY KEY CHECK (id = 1),"
        "public_key BLOB NOT NULL,"
        "private_key BLOB NOT NULL,"
        "display_name TEXT NOT NULL DEFAULT '',"
        "created_at TEXT NOT NULL"
        ");";

    // Table 2: Peer contacts indexed by raw 64-byte public_key
    const char* sql_contacts =
        "CREATE TABLE IF NOT EXISTS contacts ("
        "public_key BLOB PRIMARY KEY,"
        "name TEXT NOT NULL DEFAULT '',"
        "is_saved INTEGER NOT NULL DEFAULT 0,"
        "last_ip TEXT NOT NULL DEFAULT '',"
        "last_port INTEGER NOT NULL DEFAULT 0,"
        "last_seen TEXT NOT NULL DEFAULT ''"
        ");";

    // Table 3: Chat history linked permanently to contacts(public_key)
    const char* sql_messages =
        "CREATE TABLE IF NOT EXISTS messages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "peer_public_key BLOB NOT NULL,"
        "direction INTEGER NOT NULL,"
        "content TEXT NOT NULL,"
        "timestamp TEXT NOT NULL,"
        "FOREIGN KEY (peer_public_key) REFERENCES contacts(public_key)"
        ");";

    // Index for fast per-peer chat loading
    const char* sql_msg_index =
        "CREATE INDEX IF NOT EXISTS idx_messages_peer ON messages(peer_public_key, id);";

    // Table 4: Diagnostic system/network/crypto logs
    const char* sql_logs =
        "CREATE TABLE IF NOT EXISTS system_logs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "timestamp TEXT NOT NULL,"
        "level TEXT NOT NULL,"
        "message TEXT NOT NULL"
        ");";

    // Table 5: Per-user key/value settings (theme, preferences, etc.)
    const char* sql_settings =
        "CREATE TABLE IF NOT EXISTS user_settings ("
        "key TEXT PRIMARY KEY,"
        "value TEXT NOT NULL"
        ");";

    return exec_sql_locked(sql_identity, err) &&
        exec_sql_locked(sql_contacts, err) &&
        exec_sql_locked(sql_messages, err) &&
        exec_sql_locked(sql_msg_index, err) &&
        exec_sql_locked(sql_logs, err) &&
        exec_sql_locked(sql_settings, err);
}

// --local identity methods-- //

bool Database::save_local_identity(const DbIdentityRecord& identity)
{
    const char* sql =
        "INSERT OR REPLACE INTO local_identity "
        "(id, public_key, private_key, display_name, created_at) "
        "VALUES (?, ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;
    std::string error_msg = "";

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        if (m_db == nullptr || identity.public_key.empty() || identity.private_key.empty())
        {
            return false;
        }

        rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
        if (rc == SQLITE_OK)
        {
            sqlite3_bind_int(stmt, param_idx++, DB_IDENTITY_ROW_ID);
            sqlite3_bind_blob(stmt, param_idx++, identity.public_key.data(), static_cast<int>(identity.public_key.size()), SQLITE_TRANSIENT);
            sqlite3_bind_blob(stmt, param_idx++, identity.private_key.data(), static_cast<int>(identity.private_key.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, param_idx++, identity.display_name.c_str(), static_cast<int>(identity.display_name.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, param_idx++, identity.created_at.c_str(), static_cast<int>(identity.created_at.size()), SQLITE_TRANSIENT);

            rc = sqlite3_step(stmt);
            if (rc == SQLITE_DONE)
            {
                ok = true;
            }
            else
            {
                error_msg = sqlite3_errmsg(m_db);
            }
        }
        else
        {
            error_msg = sqlite3_errmsg(m_db);
        }

        if (stmt != nullptr)
        {
            sqlite3_finalize(stmt);
        }
    }

    if (!ok && !error_msg.empty())
    {
        Logger::get().log(LogLevel::ERR, "DB save_local_identity failed: " + error_msg);
    }

    return ok;
}

bool Database::load_local_identity(DbIdentityRecord& out_identity)
{
    const char* sql =
        "SELECT public_key, private_key, display_name, created_at "
        "FROM local_identity WHERE id = ?;";

    sqlite3_stmt* stmt = nullptr;
    int col_idx = SQL_FIRST_COL;
    int rc = SQLITE_OK;
    bool found = false;

    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr)
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        sqlite3_bind_int(stmt, SQL_FIRST_PARAM, DB_IDENTITY_ROW_ID);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            out_identity.public_key = read_blob_column(stmt, col_idx++);
            out_identity.private_key = read_blob_column(stmt, col_idx++);
            out_identity.display_name = read_text_column(stmt, col_idx++);
            out_identity.created_at = read_text_column(stmt, col_idx++);
            found = !out_identity.public_key.empty() && !out_identity.private_key.empty();
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return found;
}

// --contact management methods-- //

bool Database::upsert_contact(const DbContactRecord& contact)
{
    const char* sql =
        "INSERT INTO contacts (public_key, name, is_saved, last_ip, last_port, last_seen) "
        "VALUES (?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(public_key) DO UPDATE SET "
        "name = CASE WHEN excluded.name != '' THEN excluded.name ELSE contacts.name END, "
        "is_saved = CASE WHEN excluded.is_saved != 0 THEN 1 ELSE contacts.is_saved END, "
        "last_ip = CASE WHEN excluded.last_ip != '' THEN excluded.last_ip ELSE contacts.last_ip END, "
        "last_port = CASE WHEN excluded.last_port > 0 THEN excluded.last_port ELSE contacts.last_port END, "
        "last_seen = CASE WHEN excluded.last_seen != '' THEN excluded.last_seen ELSE contacts.last_seen END;";

    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;
    std::string error_msg = "";

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        if (m_db == nullptr || contact.public_key.empty())
        {
            return false;
        }

        rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
        if (rc == SQLITE_OK)
        {
            sqlite3_bind_blob(stmt, param_idx++, contact.public_key.data(), static_cast<int>(contact.public_key.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, param_idx++, contact.name.c_str(), static_cast<int>(contact.name.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, param_idx++, contact.is_saved ? 1 : 0);
            sqlite3_bind_text(stmt, param_idx++, contact.last_ip.c_str(), static_cast<int>(contact.last_ip.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, param_idx++, contact.last_port);
            sqlite3_bind_text(stmt, param_idx++, contact.last_seen.c_str(), static_cast<int>(contact.last_seen.size()), SQLITE_TRANSIENT);

            rc = sqlite3_step(stmt);
            if (rc == SQLITE_DONE)
            {
                ok = true;
            }
            else
            {
                error_msg = sqlite3_errmsg(m_db);
            }
        }
        else
        {
            error_msg = sqlite3_errmsg(m_db);
        }

        if (stmt != nullptr)
        {
            sqlite3_finalize(stmt);
        }
    }

    if (!ok && !error_msg.empty())
    {
        Logger::get().log(LogLevel::ERR, "DB upsert_contact failed: " + error_msg);
    }

    return ok;
}

bool Database::set_contact_name(const DbKeyBytes& public_key, const std::string& name, bool is_saved)
{
    const char* sql = "UPDATE contacts SET name = ?, is_saved = ? WHERE public_key = ?;";
    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;
    std::string error_msg = "";

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        if (m_db == nullptr || public_key.empty())
        {
            return false;
        }

        rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
        if (rc == SQLITE_OK)
        {
            sqlite3_bind_text(stmt, param_idx++, name.c_str(), static_cast<int>(name.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, param_idx++, is_saved ? 1 : 0);
            sqlite3_bind_blob(stmt, param_idx++, public_key.data(), static_cast<int>(public_key.size()), SQLITE_TRANSIENT);

            if (sqlite3_step(stmt) == SQLITE_DONE)
            {
                ok = (sqlite3_changes(m_db) > 0);
            }
            else
            {
                error_msg = sqlite3_errmsg(m_db);
            }
        }
        else
        {
            error_msg = sqlite3_errmsg(m_db);
        }

        if (stmt != nullptr)
        {
            sqlite3_finalize(stmt);
        }
    }

    if (!ok && !error_msg.empty())
    {
        Logger::get().log(LogLevel::ERR, "DB set_contact_name failed: " + error_msg);
    }

    return ok;
}

bool Database::load_all_contacts(std::vector<DbContactRecord>& out_contacts)
{
    const char* sql =
        "SELECT public_key, name, is_saved, last_ip, last_port, last_seen "
        "FROM contacts;";

    sqlite3_stmt* stmt = nullptr;
    int col_idx = SQL_FIRST_COL;
    int rc = SQLITE_OK;
    bool ok = false;
    DbContactRecord row;

    out_contacts.clear();
    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr)
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
        {
            col_idx = SQL_FIRST_COL;
            row.public_key = read_blob_column(stmt, col_idx++);
            row.name = read_text_column(stmt, col_idx++);
            row.is_saved = (sqlite3_column_int(stmt, col_idx++) != 0);
            row.last_ip = read_text_column(stmt, col_idx++);
            row.last_port = sqlite3_column_int(stmt, col_idx++);
            row.last_seen = read_text_column(stmt, col_idx++);
            out_contacts.push_back(row);
        }

        if (rc == SQLITE_DONE)
        {
            ok = true;
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return ok;
}

bool Database::delete_contact(const DbKeyBytes& public_key)
{
    const char* sql = "DELETE FROM contacts WHERE public_key = ?;";
    sqlite3_stmt* stmt = nullptr;
    int rc = SQLITE_OK;
    bool ok = false;

    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr || public_key.empty())
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        sqlite3_bind_blob(stmt, SQL_FIRST_PARAM, public_key.data(), static_cast<int>(public_key.size()), SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_DONE)
        {
            ok = true;
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return ok;
}

// --message history and system log methods-- //

bool Database::save_message(const DbKeyBytes& peer_public_key, int direction, const std::string& content, const std::string& timestamp)
{
    const char* sql =
        "INSERT INTO messages (peer_public_key, direction, content, timestamp) "
        "VALUES (?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;
    std::string error_msg = "";

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        if (m_db == nullptr || peer_public_key.empty())
        {
            return false;
        }

        rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
        if (rc == SQLITE_OK)
        {
            sqlite3_bind_blob(stmt, param_idx++, peer_public_key.data(), static_cast<int>(peer_public_key.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, param_idx++, direction);
            sqlite3_bind_text(stmt, param_idx++, content.c_str(), static_cast<int>(content.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, param_idx++, timestamp.c_str(), static_cast<int>(timestamp.size()), SQLITE_TRANSIENT);

            if (sqlite3_step(stmt) == SQLITE_DONE)
            {
                ok = true;
            }
            else
            {
                error_msg = sqlite3_errmsg(m_db);
            }
        }
        else
        {
            error_msg = sqlite3_errmsg(m_db);
        }

        if (stmt != nullptr)
        {
            sqlite3_finalize(stmt);
        }
    }

    if (!ok && !error_msg.empty())
    {
        Logger::get().log(LogLevel::ERR, "DB save_message failed: " + error_msg);
    }

    return ok;
}

bool Database::get_recent_messages(const DbKeyBytes& peer_public_key, std::size_t limit, std::vector<DbMessageRecord>& out_messages)
{
    const char* sql =
        "SELECT id, peer_public_key, direction, content, timestamp "
        "FROM messages WHERE peer_public_key = ? "
        "ORDER BY id DESC LIMIT ?;";

    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int col_idx = SQL_FIRST_COL;
    int rc = SQLITE_OK;
    bool ok = false;
    std::size_t i = 0;
    std::size_t swap_idx = 0;
    DbMessageRecord row;
    DbMessageRecord temp;

    out_messages.clear();

    {
        std::lock_guard<std::mutex> lock(m_dbMutex);

        if (m_db == nullptr || peer_public_key.empty() || limit == 0)
        {
            return false;
        }

        rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
        if (rc == SQLITE_OK)
        {
            sqlite3_bind_blob(stmt, param_idx++, peer_public_key.data(), static_cast<int>(peer_public_key.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, param_idx++, static_cast<int>(limit));

            while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
            {
                col_idx = SQL_FIRST_COL;
                row.id = sqlite3_column_int64(stmt, col_idx++);
                row.peer_public_key = read_blob_column(stmt, col_idx++);
                row.direction = sqlite3_column_int(stmt, col_idx++);
                row.content = read_text_column(stmt, col_idx++);
                row.timestamp = read_text_column(stmt, col_idx++);
                out_messages.push_back(row);
            }

            if (rc == SQLITE_DONE)
            {
                ok = true;
            }
        }

        if (stmt != nullptr)
        {
            sqlite3_finalize(stmt);
        }
    }

    // Reverse newest-first query output into chronological (oldest -> newest) order
    for (i = 0; i < (out_messages.size() / DB_HALF_DIVISOR); ++i)
    {
        swap_idx = out_messages.size() - 1 - i;
        temp = out_messages[i];
        out_messages[i] = out_messages[swap_idx];
        out_messages[swap_idx] = temp;
    }

    return ok;
}

bool Database::save_system_log(const std::string& timestamp, const std::string& level, const std::string& message)
{
    const char* sql = "INSERT INTO system_logs (timestamp, level, message) VALUES (?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;

    // Never call Logger::get().log() inside save_system_log to prevent recursion deadlock
    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr)
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, param_idx++, timestamp.c_str(), static_cast<int>(timestamp.size()), SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, param_idx++, level.c_str(), static_cast<int>(level.size()), SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, param_idx++, message.c_str(), static_cast<int>(message.size()), SQLITE_TRANSIENT);

        if (sqlite3_step(stmt) == SQLITE_DONE)
        {
            ok = true;
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return ok;
}

bool Database::set_setting(const std::string& key, const std::string& value)
{
    const char* sql = "INSERT OR REPLACE INTO user_settings (key, value) VALUES (?, ?);";
    sqlite3_stmt* stmt = nullptr;
    int param_idx = SQL_FIRST_PARAM;
    int rc = SQLITE_OK;
    bool ok = false;

    // Lock DB and persist key/value pair safely
    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr || key.empty())
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, param_idx++, key.c_str(), static_cast<int>(key.size()), SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, param_idx++, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT);

        if (sqlite3_step(stmt) == SQLITE_DONE)
        {
            ok = true;
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return ok;
}

bool Database::get_setting(const std::string& key, std::string& out_value)
{
    const char* sql = "SELECT value FROM user_settings WHERE key = ?;";
    sqlite3_stmt* stmt = nullptr;
    int rc = SQLITE_OK;
    bool found = false;

    out_value = "";
    std::lock_guard<std::mutex> lock(m_dbMutex);
    if (m_db == nullptr || key.empty())
    {
        return false;
    }

    rc = sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, SQL_FIRST_PARAM, key.c_str(), static_cast<int>(key.size()), SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            out_value = read_text_column(stmt, SQL_FIRST_COL);
            found = true;
        }
    }

    if (stmt != nullptr)
    {
        sqlite3_finalize(stmt);
    }

    return found;
}

// --internal SQLite helpers-- //

bool Database::exec_sql_locked(const char* sql, std::string& out_error)
{
    char* raw_err = nullptr;
    int rc = SQLITE_OK;

    rc = sqlite3_exec(m_db, sql, nullptr, nullptr, &raw_err);
    if (rc != SQLITE_OK)
    {
        if (raw_err != nullptr)
        {
            out_error = raw_err;
            sqlite3_free(raw_err);
        }

        return false;
    }

    return true;
}

DbKeyBytes Database::read_blob_column(sqlite3_stmt* stmt, int col_index)
{
    const void* blob_ptr = nullptr;
    int blob_bytes = 0;
    const uint8_t* byte_ptr = nullptr;
    DbKeyBytes result;
    int i = 0;

    blob_ptr = sqlite3_column_blob(stmt, col_index);
    blob_bytes = sqlite3_column_bytes(stmt, col_index);

    if (blob_ptr != nullptr && blob_bytes > 0)
    {
        byte_ptr = static_cast<const uint8_t*>(blob_ptr);
        result.resize(static_cast<std::size_t>(blob_bytes));

        for (i = 0; i < blob_bytes; ++i)
        {
            result[static_cast<std::size_t>(i)] = byte_ptr[i];
        }
    }

    return result;
}

std::string Database::read_text_column(sqlite3_stmt* stmt, int col_index)
{
    const unsigned char* text_ptr = nullptr;

    text_ptr = sqlite3_column_text(stmt, col_index);
    if (text_ptr == nullptr)
    {
        return "";
    }

    return std::string(reinterpret_cast<const char*>(text_ptr));
}

// --in-memory self-test across all 4 tables-- //

bool Database::run_self_test()
{
    Database test_db;
    DbIdentityRecord id_in;
    DbIdentityRecord id_out;
    DbContactRecord peer_in;
    std::vector<DbContactRecord> contacts_out;
    std::vector<DbMessageRecord> msgs_out;

    // 1. Open temporary in-memory database (no disk file created)
    if (!test_db.open(TEST_MEMORY_DB_PATH))
    {
        return false;
    }

    // 2. Test local_identity save and load
    id_in.public_key.assign(P256_PUBLIC_KEY_SIZE, 0xAA);
    id_in.private_key.assign(P256_PRIVATE_KEY_SIZE, 0xBB);
    id_in.display_name = "SelfTestMe";
    id_in.created_at = "26-12-21 23:30:00";

    if (!test_db.save_local_identity(id_in) ||
        !test_db.load_local_identity(id_out) ||
        id_out.public_key != id_in.public_key ||
        id_out.private_key != id_in.private_key ||
        id_out.display_name != id_in.display_name)
    {
        return false;
    }

    // 3. Test contacts upsert, rename, and load
    peer_in.public_key.assign(P256_PUBLIC_KEY_SIZE, 0xCC);
    peer_in.name = "";
    peer_in.is_saved = false;
    peer_in.last_ip = IP_ADDRESS;
    peer_in.last_port = PORT;
    peer_in.last_seen = "26-12-21 23:31:00";

    if (!test_db.upsert_contact(peer_in) ||
        !test_db.set_contact_name(peer_in.public_key, "Dorel", true) ||
        !test_db.load_all_contacts(contacts_out) ||
        contacts_out.size() != 1 ||
        contacts_out[0].name != "Dorel" ||
        !contacts_out[0].is_saved)
    {
        return false;
    }

    // 4. Test messages insert and chronological load
    if (!test_db.save_message(peer_in.public_key, MSG_DIRECTION_RECEIVED, "msg one", "26-12-21 23:31:01") ||
        !test_db.save_message(peer_in.public_key, MSG_DIRECTION_SENT, "msg two", "26-12-21 23:31:02") ||
        !test_db.get_recent_messages(peer_in.public_key, DEFAULT_HISTORY_LOAD_LIMIT, msgs_out) ||
        msgs_out.size() != DB_HALF_DIVISOR ||
        msgs_out[0].content != "msg one" ||
        msgs_out[1].content != "msg two")
    {
        return false;
    }

    // 5. Test system_logs insert
    if (!test_db.save_system_log("26-12-21 23:31:05", LOG_TAG_INFO, "DB self-test entry"))
    {
        return false;
    }

    test_db.close();
    return true;
}
