#pragma once

#include <iostream>
#include <string>
#include <mutex>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <functional>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "hard_numbers.hpp"

// Categories for system and network log lines
enum class LogLevel
{
    INFO,
    WARN,
    ERR,
    NET,
    CRYPTO
};

// Thread-safe console logger with timestamping and a future DB sink hook
class Logger
{
public:
    // Callback signature for future database persistence
    using DbSinkCallback = std::function<void(const std::string& timestamp, const std::string& tag, const std::string& message)>;

    // Singleton accessor shared safely across all threads
    inline static Logger& get();

    // Delete copy/move operations to preserve single mutex ownership
    inline Logger(const Logger&) = delete;
    inline Logger& operator=(const Logger&) = delete;

    // Controls whether incoming logs should reprint the active typing prompt
    inline void set_chat_active(bool is_active);

    // Registers an optional database persistence hook for future use
    inline void set_db_callback(DbSinkCallback callback);

    // Logs a timestamped system, network, or error message
    inline void log(LogLevel level, const std::string& message);

    // Logs a confirmed outgoing chat message distinct from the typing prompt
    inline void log_chat_sent(const std::string& message);

    // Logs an incoming chat message from a peer and preserves the typing prompt
    inline void log_chat_received(const std::string& peer_name, const std::string& message);

    // Prints the active typing prompt on the current line
    inline void show_input_prompt();

    // Logs a message, moves off an active typing prompt, and disables chat prompt reprinting
    inline void log_and_end_chat(LogLevel level, const std::string& message);

    // Prints un-timestamped raw text for clean interactive menus and inline prompts
    inline void print_raw(const std::string& text, bool add_newline = false);

    // Appends one typed character to the active buffer and echoes it
    inline void append_typing_char(char ch);

    // Removes the last character from the active typing buffer
    inline void backspace_typing_char();

    // Clears and returns the completed line when the user presses Enter
    inline bool submit_typing_line(std::string& out_line);

    // Returns the current local timestamp string in YY-MM-DD HH:MM:SS format
    inline static std::string current_timestamp();

    // Prints a historical message loaded from the database using its saved timestamp
    inline void print_history_line(const std::string& timestamp, const std::string& sender_label, const std::string& content);

private:
    Logger();

    // Builds the current local timestamp in [YY-MM-DD HH:MM:SS] format
    inline std::string build_timestamp() const;

    // Maps a LogLevel enum value to a fixed-width tag string
    inline std::string level_to_tag(LogLevel level) const;

    // Invokes the DB hook if registered (placeholder until DB module exists)
    inline void forward_to_db(const std::string& timestamp, const std::string& tag, const std::string& message);

    // Enables ANSI escape processing on the Windows console
    inline void enable_virtual_terminal();

    std::mutex m_logMutex;
    bool m_chatActive;
    bool m_promptVisible;
    std::string m_typingBuffer;
    DbSinkCallback m_dbCallback;
};

// --constructor and singleton implementations-- //

inline Logger::Logger() : m_chatActive(false), m_promptVisible(false), m_typingBuffer(""), m_dbCallback(nullptr)
{
    // Enable ANSI line-clearing codes in Windows Terminal / Console
    enable_virtual_terminal();
}

inline Logger& Logger::get()
{
    // Meyer's singleton is thread-safe in C++11 and later
    static Logger instance;
    return instance;
}

// --configuration methods-- //

inline void Logger::set_chat_active(bool is_active)
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Erase any leftover prompt when leaving chat mode
    if (!is_active && m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE << std::flush;
        m_promptVisible = false;
    }

    // Clear partial buffer when entering or exiting chat mode
    if (!is_active)
    {
        m_typingBuffer.clear();
    }

    m_chatActive = is_active;
}

inline void Logger::set_db_callback(DbSinkCallback callback)
{
    std::lock_guard<std::mutex> lock(m_logMutex);
    m_dbCallback = callback;
}

// --internal helper methods-- //

inline void Logger::enable_virtual_terminal()
{
    HANDLE console_handle = INVALID_HANDLE_VALUE;
    DWORD console_mode = 0;

    // Fetch standard output handle to enable ANSI escape sequences
    console_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (console_handle == INVALID_HANDLE_VALUE || console_handle == nullptr)
    {
        return;
    }

    // Turn on virtual terminal processing if supported by the console
    if (GetConsoleMode(console_handle, &console_mode))
    {
        console_mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(console_handle, console_mode);
    }
}

inline std::string Logger::build_timestamp() const
{
    std::time_t now_time = 0;
    std::tm local_tm{};
    std::ostringstream time_stream;
    int two_digit_year = 0;
    int month = 0;

    // Read current system time and convert safely to local time (MSVC)
    now_time = std::time(nullptr);
    localtime_s(&local_tm, &now_time);

    // Extract 2-digit year and 1-based month
    two_digit_year = (local_tm.tm_year + TM_YEAR_BASE) % TWO_DIGIT_YEAR_MOD;
    month = local_tm.tm_mon + TM_MONTH_OFFSET;

    // Format fixed-width YY-MM-DD HH:MM:SS string
    time_stream << std::setfill('0')
        << std::setw(TIME_FIELD_WIDTH) << two_digit_year << "-"
        << std::setw(TIME_FIELD_WIDTH) << month << "-"
        << std::setw(TIME_FIELD_WIDTH) << local_tm.tm_mday << " "
        << std::setw(TIME_FIELD_WIDTH) << local_tm.tm_hour << ":"
        << std::setw(TIME_FIELD_WIDTH) << local_tm.tm_min << ":"
        << std::setw(TIME_FIELD_WIDTH) << local_tm.tm_sec;

    return time_stream.str();
}

inline std::string Logger::level_to_tag(LogLevel level) const
{
    // Map enum category to its fixed-width label
    if (level == LogLevel::INFO)
    {
        return LOG_TAG_INFO;
    }
    else if (level == LogLevel::WARN)
    {
        return LOG_TAG_WARN;
    }
    else if (level == LogLevel::ERR)
    {
        return LOG_TAG_ERROR;
    }
    else if (level == LogLevel::NET)
    {
        return LOG_TAG_NET;
    }
    else if (level == LogLevel::CRYPTO)
    {
        return LOG_TAG_CRYPTO;
    }

    return LOG_TAG_INFO;
}

inline void Logger::forward_to_db(const std::string& timestamp, const std::string& tag, const std::string& message)
{
    // Invoke registered DB sink if present; otherwise no-op for now
    if (m_dbCallback)
    {
        m_dbCallback(timestamp, tag, message);
    }
}

inline void Logger::print_raw(const std::string& text, bool add_newline)
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Print menu or prompt text without timestamps
    if (add_newline)
    {
        std::cout << text << std::endl;
    }
    else
    {
        std::cout << text << std::flush;
    }
}

inline void Logger::log(LogLevel level, const std::string& message)
{
    std::lock_guard<std::mutex> lock(m_logMutex);
    std::string timestamp = "";
    std::string tag = "";

    // Build consistent timestamp and level tag
    timestamp = build_timestamp();
    tag = level_to_tag(level);

    // Clear active typing line before printing the log line
    if (m_chatActive && m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE;
        m_promptVisible = false;
    }

    // Print error-level logs to std::cerr and others to std::cout
    if (level == LogLevel::ERR)
    {
        std::cerr << "[" << timestamp << "][" << tag << "] " << message << std::endl;
    }
    else
    {
        std::cout << "[" << timestamp << "][" << tag << "] " << message << std::endl;
    }

    // Forward log entry to future DB hook if connected
    forward_to_db(timestamp, tag, message);

    // Restore typing prompt along with any unsent user text
    if (m_chatActive)
    {
        std::cout << INPUT_PROMPT_TEXT << m_typingBuffer << std::flush;
        m_promptVisible = true;
    }
}

inline void Logger::log_and_end_chat(LogLevel level, const std::string& message)
{
    std::lock_guard<std::mutex> lock(m_logMutex);
    std::string timestamp = "";
    std::string tag = "";

    // Build consistent timestamp and level tag
    timestamp = build_timestamp();
    tag = level_to_tag(level);

    // Clear active typing line and exit chat prompt mode
    if (m_chatActive && m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE;
    }

    m_chatActive = false;
    m_promptVisible = false;
    m_typingBuffer.clear();

    // Print error-level logs to std::cerr and others to std::cout
    if (level == LogLevel::ERR)
    {
        std::cerr << "[" << timestamp << "][" << tag << "] " << message << std::endl;
    }
    else
    {
        std::cout << "[" << timestamp << "][" << tag << "] " << message << std::endl;
    }

    // Forward log entry to future DB hook if connected
    forward_to_db(timestamp, tag, message);
}

inline void Logger::log_chat_sent(const std::string& message)
{
    std::lock_guard<std::mutex> lock(m_logMutex);
    std::string timestamp = "";

    // Generate local timestamp at the moment the message is sent
    timestamp = build_timestamp();

    // Clear active typing line if still visible
    if (m_chatActive && m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE;
        m_promptVisible = false;
    }

    // Print confirmed sent message on its own dedicated line
    std::cout << "[" << timestamp << "][" << LOG_TAG_SENT << "]: " << message << std::endl;

    // Print fresh typing prompt below the sent message
    if (m_chatActive)
    {
        std::cout << INPUT_PROMPT_TEXT << m_typingBuffer << std::flush;
        m_promptVisible = true;
    }
}

inline void Logger::log_chat_received(const std::string& peer_name, const std::string& message)
{
    std::lock_guard<std::mutex> lock(m_logMutex);
    std::string timestamp = "";

    // Calculate local arrival timestamp so sender cannot spoof time
    timestamp = build_timestamp();

    // Erase the current typing line cleanly before printing incoming message
    if (m_chatActive && m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE;
        m_promptVisible = false;
    }

    // Print the peer's message cleanly and record to DB hook
    std::cout << "[" << timestamp << "][" << peer_name << "]: " << message << std::endl;

    // Restore the typing prompt and exact unsent characters at the bottom
    if (m_chatActive)
    {
        std::cout << INPUT_PROMPT_TEXT << m_typingBuffer << std::flush;
        m_promptVisible = true;
    }
}

inline void Logger::show_input_prompt()
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Avoid printing a duplicate prompt if one is already visible
    if (!m_promptVisible)
    {
        std::cout << INPUT_PROMPT_TEXT << m_typingBuffer << std::flush;
        m_promptVisible = true;
    }
}

inline void Logger::append_typing_char(char ch)
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Append character to buffer and echo immediately to console
    m_typingBuffer += ch;
    std::cout << ch << std::flush;
}

inline void Logger::backspace_typing_char()
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Pop last character and erase it visually if buffer is not empty
    if (!m_typingBuffer.empty())
    {
        m_typingBuffer.pop_back();
        std::cout << BACKSPACE_ERASE_SEQ << std::flush;
    }
}

inline bool Logger::submit_typing_line(std::string& out_line)
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Ignore empty Enter presses without disturbing the prompt
    if (m_typingBuffer.empty())
    {
        return false;
    }

    // Move completed text out and erase the typing prompt line in-place
    out_line = m_typingBuffer;
    m_typingBuffer.clear();

    if (m_promptVisible)
    {
        std::cout << ANSI_CLEAR_LINE << std::flush;
        m_promptVisible = false;
    }

    return true;
}

inline std::string Logger::current_timestamp()
{
    return Logger::get().build_timestamp();
}

inline void Logger::print_history_line(const std::string& timestamp, const std::string& sender_label, const std::string& content)
{
    std::lock_guard<std::mutex> lock(m_logMutex);

    // Print stored message using its original DB timestamp without forwarding back to DB
    std::cout << "[" << timestamp << "][" << sender_label << "]: " << content << std::endl;
}

