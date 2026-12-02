#pragma once

#include <cstddef> // Needed for std::size_t

// -- Default Network Configuration -- //

// Default loopback IP address used for local testing
constexpr const char* IP_ADDRESS = "127.0.0.1";

// Default TCP port used when hosting or connecting locally
constexpr int PORT = 8080;

// -- Network Input Validation Limits -- //

// Minimum valid TCP port number
constexpr int MIN_PORT = 1;

// Maximum valid TCP port number
constexpr int MAX_PORT = 65535;

// Minimum string length for a valid IPv4 address (e.g. "1.1.1.1")
constexpr std::size_t MIN_IPV4_LENGTH = 7;

// Maximum string length for a valid IPv4 address (e.g. "255.255.255.255")
constexpr std::size_t MAX_IPV4_LENGTH = 15;

// Allowed characters inside a standard IPv4 address string
constexpr const char* VALID_IP_CHARS = "0123456789.";

// -- Menu & Connection Prompt Constants -- //

// Main menu option to host a session
constexpr int MENU_HOST = 1;

// Main menu option to connect to a peer
constexpr int MENU_CONNECT = 2;

// Main menu option to exit the application
constexpr int MENU_EXIT = 3;

// Connection target option to use local loopback IP
constexpr int CONNECT_MODE_LOOPBACK = 1;

// Connection target option to manually type peer IP and port
constexpr int CONNECT_MODE_MANUAL = 2;

// Shortcut input value to select the default port
constexpr int USE_DEFAULT_PORT = 0;

// -- IPv4 Parsing Constants -- //

// Minimum numeric value of a single IPv4 octet
constexpr int MIN_IPV4_OCTET = 0;

// Maximum numeric value of a single IPv4 octet
constexpr int MAX_IPV4_OCTET = 255;

// Expected number of octets in an IPv4 address
constexpr std::size_t IPV4_OCTET_COUNT = 4;

// Maximum number of digits allowed in a single IPv4 octet
constexpr std::size_t MAX_OCTET_DIGITS = 3;

// Decimal base used when parsing octet digit characters
constexpr int DECIMAL_BASE = 10;

// -- Logger & Timestamp Formatting Constants -- //

// Base year used by std::tm (years since 1900)
constexpr int TM_YEAR_BASE = 1900;

// Modulo used to extract the last two digits of the year (e.g. 2026 -> 26)
constexpr int TWO_DIGIT_YEAR_MOD = 100;

// Offset applied to std::tm::tm_mon (0-11 -> 1-12)
constexpr int TM_MONTH_OFFSET = 1;

// Fixed character width for date and time numeric fields (e.g. "08")
constexpr int TIME_FIELD_WIDTH = 2;

// Fixed-width prompt displayed while the user is typing a message
constexpr const char* INPUT_PROMPT_TEXT = "[type  ]: ";

// Default display label for a connected peer before contacts/nicknames are added
constexpr const char* DEFAULT_PEER_LABEL = "Friend";

// Fixed-width log level tags for consistent alignment
constexpr const char* LOG_TAG_INFO = "INFO  ";
constexpr const char* LOG_TAG_WARN = "WARN  ";
constexpr const char* LOG_TAG_ERROR = "ERROR ";
constexpr const char* LOG_TAG_NET = "NET   ";
constexpr const char* LOG_TAG_CRYPTO = "CRYPTO";
constexpr const char* LOG_TAG_SENT = "SENT  ";

// -- Console Input & Terminal Formatting Constants -- //

// ASCII carriage return produced by Enter in _getch()
constexpr int KEY_ENTER_CR = 13;

// ASCII line feed character
constexpr int KEY_ENTER_LF = 10;

// ASCII backspace character
constexpr int KEY_BACKSPACE = 8;

// Alternate delete/backspace key code
constexpr int KEY_DELETE_BACKSPACE = 127;

// Prefix codes emitted by _getch() before extended keys (arrows, F-keys)
constexpr int KEY_EXTENDED_ZERO = 0;
constexpr int KEY_EXTENDED_PREFIX = 224;

// Inclusive printable ASCII character range for chat input
constexpr int ASCII_PRINTABLE_MIN = 32;
constexpr int ASCII_PRINTABLE_MAX = 126;

// Sleep interval in milliseconds between keyboard polls
constexpr unsigned long INPUT_POLL_DELAY_MS = 10;

// ANSI escape sequence to return to column 0 and clear the entire current line
constexpr const char* ANSI_CLEAR_LINE = "\r\033[2K";

// Sequence used to visually erase a single typed character on backspace
constexpr const char* BACKSPACE_ERASE_SEQ = "\b \b";