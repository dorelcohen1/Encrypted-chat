#include "pch.h"
#include "../../POC/code.hpp"

#include <string>
#include <vector>
#include <mutex>
#include <windows.h>

// -- Bridge Return & Status Constants -- //

constexpr int BRIDGE_FAIL = 0;
constexpr int BRIDGE_OK = 1;
constexpr int BRIDGE_NO_NEW_MSG = 2;
constexpr int BRIDGE_BUFFER_TOO_SMALL = -1;

// -- Bridge Shared State -- //

static std::mutex g_bridgeMutex;
static std::string g_currentUsername = "";
static std::vector<DbMessageRecord> g_cachedHistory;

// Single persistent Connection instance shared by the GUI bridge
Connection& GetConnection()
{
    static Connection connection;
    return connection;
}

// Converts a UTF-16 C# string into UTF-8 std::string
std::string ConvertToUtf8(const wchar_t* text)
{
    int size = 0;

    if (text == nullptr)
    {
        return "";
    }

    size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1)
    {
        return "";
    }

    std::vector<char> buffer(static_cast<std::size_t>(size));
    WideCharToMultiByte(CP_UTF8, 0, text, -1, buffer.data(), size, nullptr, nullptr);
    return std::string(buffer.data());
}

// Converts UTF-8 std::string into a caller-provided UTF-16 buffer
bool ConvertFromUtf8(const std::string& text, wchar_t* output, int outputSize)
{
    int needed = 0;

    if (output == nullptr || outputSize <= 0)
    {
        return false;
    }

    needed = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (needed <= 0 || needed > outputSize)
    {
        output[0] = L'\0';
        return false;
    }

    return MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, output, outputSize) > 0;
}

// -- Startup Self-Tests & User Profile Exports (Reusing code.hpp) -- //

extern "C" __declspec(dllexport) int __cdecl Chat_RunSelfTests()
{
    return (test() == 0) ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_GetUsers(wchar_t* output, int outputSize)
{
    std::vector<std::string> users = list_existing_users();
    std::string joined = "";
    std::size_t i = 0;

    // Join discovered usernames with newline characters for the C# GUI
    for (i = 0; i < users.size(); ++i)
    {
        if (i > 0)
        {
            joined += "\n";
        }

        joined += users[i];
    }

    return ConvertFromUtf8(joined, output, outputSize) ? BRIDGE_OK : BRIDGE_BUFFER_TOO_SMALL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_UserExists(const wchar_t* username)
{
    std::string name = ConvertToUtf8(username);

    if (!is_valid_username(name))
    {
        return BRIDGE_FAIL;
    }

    return user_db_exists(name + DB_FILE_EXT) ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_OpenUserProfile(const wchar_t* username, int isNewUser)
{
    std::string name = ConvertToUtf8(username);

    if (!is_valid_username(name))
    {
        return BRIDGE_FAIL;
    }

    if (isNewUser != 0 && user_db_exists(name + DB_FILE_EXT))
    {
        return BRIDGE_FAIL;
    }

    if (!open_user_profile(name, isNewUser != 0))
    {
        return BRIDGE_FAIL;
    }

    {
        std::lock_guard<std::mutex> lock(g_bridgeMutex);
        g_currentUsername = name;
    }

    return BRIDGE_OK;
}

extern "C" __declspec(dllexport) void __cdecl Chat_CloseDatabase()
{
    GetConnection().stop();
    Logger::get().set_db_callback(nullptr);
    Database::get().close();
    ContactBook::get().clear_local_identity();
    ContactBook::get().clear_contacts();

    std::lock_guard<std::mutex> lock(g_bridgeMutex);
    g_currentUsername = "";
    g_cachedHistory.clear();
}

extern "C" __declspec(dllexport) int __cdecl Chat_GetMyDisplayName(wchar_t* output, int outputSize)
{
    std::string username = "";
    KeyBytes my_pub = ContactBook::get().get_local_public_key();
    std::string label = "";

    {
        std::lock_guard<std::mutex> lock(g_bridgeMutex);
        username = g_currentUsername;
    }

    if (my_pub.empty())
    {
        label = username;
    }
    else if (username.empty())
    {
        label = ContactBook::get().get_display_name(my_pub);
    }
    else
    {
        label = username + " (" + ContactBook::get().get_display_name(my_pub) + ")";
    }

    return ConvertFromUtf8(label, output, outputSize) ? BRIDGE_OK : BRIDGE_BUFFER_TOO_SMALL;
}

// -- Connection, Contacts & Chat Exports -- //

extern "C" __declspec(dllexport) int __cdecl Chat_Host(int port)
{
    return GetConnection().establish_as_host(port) ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_Connect(const wchar_t* ip, int port)
{
    std::string address = ConvertToUtf8(ip);
    return GetConnection().establish_as_client(address, port) ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_GetPeerDisplayName(wchar_t* output, int outputSize)
{
    std::string peer_name = GetConnection().get_peer_display_name();
    return ConvertFromUtf8(peer_name, output, outputSize) ? BRIDGE_OK : BRIDGE_BUFFER_TOO_SMALL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_SetPeerName(const wchar_t* nickname)
{
    std::string new_name = ConvertToUtf8(nickname);
    KeyBytes peer_key = GetConnection().get_peer_public_key();

    if (new_name.empty() || peer_key.empty())
    {
        return BRIDGE_FAIL;
    }

    ContactBook::get().set_contact_name(peer_key, new_name, true);
    if (Database::get().is_open())
    {
        Database::get().set_contact_name(peer_key, new_name, true);
    }

    return BRIDGE_OK;
}

extern "C" __declspec(dllexport) int __cdecl Chat_LoadRecentHistoryCount()
{
    KeyBytes peer_key = GetConnection().get_peer_public_key();
    std::vector<DbMessageRecord> loaded;

    if (peer_key.empty() || !Database::get().is_open())
    {
        std::lock_guard<std::mutex> lock(g_bridgeMutex);
        g_cachedHistory.clear();
        return 0;
    }

    Database::get().get_recent_messages(peer_key, DEFAULT_HISTORY_LOAD_LIMIT, loaded);

    std::lock_guard<std::mutex> lock(g_bridgeMutex);
    g_cachedHistory = loaded;
    return static_cast<int>(g_cachedHistory.size());
}

extern "C" __declspec(dllexport) int __cdecl Chat_GetHistoryItem(
    int index,
    int* outDirection,
    wchar_t* outTimestamp,
    int tsSize,
    wchar_t* outContent,
    int contentSize)
{
    DbMessageRecord item;

    {
        std::lock_guard<std::mutex> lock(g_bridgeMutex);
        if (index < 0 || static_cast<std::size_t>(index) >= g_cachedHistory.size())
        {
            return BRIDGE_FAIL;
        }

        item = g_cachedHistory[static_cast<std::size_t>(index)];
    }

    if (outDirection != nullptr)
    {
        *outDirection = item.direction;
    }

    if (!ConvertFromUtf8(item.timestamp, outTimestamp, tsSize) ||
        !ConvertFromUtf8(item.content, outContent, contentSize))
    {
        return BRIDGE_BUFFER_TOO_SMALL;
    }

    return BRIDGE_OK;
}

extern "C" __declspec(dllexport) int __cdecl Chat_SendMessage(
    const wchar_t* message,
    wchar_t* outTimestamp,
    int tsSize)
{
    std::string text = ConvertToUtf8(message);
    std::string timestamp = "";
    KeyBytes peer_key;

    if (!GetConnection().send_secure_msg(text))
    {
        return BRIDGE_FAIL;
    }

    timestamp = Logger::current_timestamp();
    peer_key = GetConnection().get_peer_public_key();

    if (Database::get().is_open() && !peer_key.empty())
    {
        Database::get().save_message(peer_key, MSG_DIRECTION_SENT, text, timestamp);
    }

    ConvertFromUtf8(timestamp, outTimestamp, tsSize);
    return BRIDGE_OK;
}

extern "C" __declspec(dllexport) int __cdecl Chat_ReceiveMessage(
    wchar_t* outTimestamp,
    int tsSize,
    wchar_t* outMessage,
    int msgSize)
{
    std::string message = GetConnection().receive_secure_msg();
    std::string timestamp = "";
    KeyBytes peer_key;

    // Empty message: distinguish closed socket (0) from still-alive ignored packet (2)
    if (message.empty())
    {
        return GetConnection().is_alive() ? BRIDGE_NO_NEW_MSG : BRIDGE_FAIL;
    }

    timestamp = Logger::current_timestamp();
    peer_key = GetConnection().get_peer_public_key();

    if (Database::get().is_open() && !peer_key.empty())
    {
        Database::get().save_message(peer_key, MSG_DIRECTION_RECEIVED, message, timestamp);
    }

    if (!ConvertFromUtf8(timestamp, outTimestamp, tsSize) ||
        !ConvertFromUtf8(message, outMessage, msgSize))
    {
        return BRIDGE_BUFFER_TOO_SMALL;
    }

    return BRIDGE_OK;
}

extern "C" __declspec(dllexport) int __cdecl Chat_IsConnected()
{
    return GetConnection().is_alive() ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) void __cdecl Chat_Disconnect()
{
    GetConnection().stop();
}

// -- Per-User Settings Exports (Theme Persistence) -- //

extern "C" __declspec(dllexport) int __cdecl Chat_SetSetting(const wchar_t* key, const wchar_t* value)
{
    std::string k = ConvertToUtf8(key);
    std::string v = ConvertToUtf8(value);

    if (k.empty() || !Database::get().is_open())
    {
        return BRIDGE_FAIL;
    }

    return Database::get().set_setting(k, v) ? BRIDGE_OK : BRIDGE_FAIL;
}

extern "C" __declspec(dllexport) int __cdecl Chat_GetSetting(const wchar_t* key, wchar_t* outValue, int outSize)
{
    std::string k = ConvertToUtf8(key);
    std::string v = "";

    if (k.empty() || !Database::get().is_open())
    {
        return BRIDGE_FAIL;
    }

    if (!Database::get().get_setting(k, v))
    {
        return BRIDGE_FAIL;
    }

    return ConvertFromUtf8(v, outValue, outSize) ? BRIDGE_OK : BRIDGE_BUFFER_TOO_SMALL;
}

// Pull in C++ engine implementations directly into the bridge translation unit
#include "../../POC/aes256.cpp"
#include "../../POC/aes256_gcm.cpp"
#include "../../POC/database.cpp"