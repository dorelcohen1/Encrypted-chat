#pragma once

#include <vector>
#include <string>
#include <mutex>
#include <cstdint>
#include <cstddef>
#include "sqlite3.h"
#include "hard_numbers.hpp"
#include "logger.hpp"

// Raw byte container matching KeyBytes in contacts.hpp
using DbKeyBytes = std::vector<uint8_t>;

// Represents the single row in local_identity
struct DbIdentityRecord
{
    DbIdentityRecord();

    DbKeyBytes public_key;
    DbKeyBytes private_key;
    std::string display_name;
    std::string created_at;
};

// Represents one row in contacts
struct DbContactRecord
{
    DbContactRecord();

    DbKeyBytes public_key;
    std::string name;
    bool is_saved;
    std::string last_ip;
    int last_port;
    std::string last_seen;
};

// Represents one row in messages
struct DbMessageRecord
{
    DbMessageRecord();

    long long id;
    DbKeyBytes peer_public_key;
    int direction;
    std::string content;
    std::string timestamp;
};

// Thread-safe SQLite database manager for identity, contacts, messages, and logs
class Database
{
public:
    // Singleton accessor shared safely across threads
    static Database& get();

    // Prevent copying or moving to protect SQLite handle and mutex
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Opens the SQLite database file and creates all 4 tables if missing
    bool open(const std::string& db_path = DEFAULT_DB_PATH);

    // Closes the active SQLite connection cleanly
    void close();

    // Returns true if the database handle is currently open
    bool is_open() const;

    // Saves or replaces the single local_identity row (id = 1)
    bool save_local_identity(const DbIdentityRecord& identity);

    // Loads the saved local_identity row; returns false if none exists yet
    bool load_local_identity(DbIdentityRecord& out_identity);

    // Inserts a new contact or updates existing fields without erasing saved names
    bool upsert_contact(const DbContactRecord& contact);

    // Updates a contact's saved nickname and is_saved status
    bool set_contact_name(const DbKeyBytes& public_key, const std::string& name, bool is_saved);

    // Loads all contact rows from the database
    bool load_all_contacts(std::vector<DbContactRecord>& out_contacts);

    // Deletes a contact by public key
    bool delete_contact(const DbKeyBytes& public_key);

    // Inserts a chat message linked to peer_public_key
    bool save_message(const DbKeyBytes& peer_public_key, int direction, const std::string& content, const std::string& timestamp);

    // Loads the most recent N messages for a peer in chronological order
    bool get_recent_messages(const DbKeyBytes& peer_public_key, std::size_t limit, std::vector<DbMessageRecord>& out_messages);

    // Saves a diagnostic system log entry without calling back into Logger
    bool save_system_log(const std::string& timestamp, const std::string& level, const std::string& message);

    // Saves a generic per-user setting (e.g. "theme") in user_settings
    bool set_setting(const std::string& key, const std::string& value);

    // Loads a generic per-user setting; returns false if not set yet
    bool get_setting(const std::string& key, std::string& out_value);

    // Runs an isolated in-memory self-test across all 4 tables
    static bool run_self_test();

private:
    Database();
    ~Database();

    // Creates tables and indexes inside the opened database
    bool initialize_schema();

    // Executes a simple parameterless SQL statement (caller must hold m_dbMutex)
    bool exec_sql_locked(const char* sql, std::string& out_error);

    // Reads a BLOB column into a byte vector cleanly
    static DbKeyBytes read_blob_column(sqlite3_stmt* stmt, int col_index);

    // Reads a TEXT column into std::string safely
    static std::string read_text_column(sqlite3_stmt* stmt, int col_index);

    mutable std::mutex m_dbMutex;
    sqlite3* m_db;
};