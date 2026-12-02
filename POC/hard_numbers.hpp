#pragma once
#include <cstddef> // Needed for std::size_t

// -- Default Network Configuration -- //
            
constexpr const char* IP_ADDRESS = "127.0.0.1";           // Default loopback IP address used for local testing
constexpr int PORT = 8080;                                // Default TCP port used when hosting or connecting locally

// -- Network Input Validation Limits -- //

constexpr int MIN_PORT = 1;                               // Minimum valid TCP port number
constexpr int MAX_PORT = 65535;                           // Maximum valid TCP port number
constexpr std::size_t MIN_IPV4_LENGTH = 7;                // Minimum string length for a valid IPv4 address (e.g. "1.1.1.1")
constexpr std::size_t MAX_IPV4_LENGTH = 15;               // Maximum string length for a valid IPv4 address (e.g. "255.255.255.255")
constexpr const char* VALID_IP_CHARS = "0123456789.";     // Allowed characters inside a standard IPv4 address string

// -- Menu & Connection Prompt Constants -- //

constexpr int MENU_HOST = 1;                              // Main menu option to host a session
constexpr int MENU_CONNECT = 2;                           // Main menu option to connect to a peer
constexpr int MENU_EXIT = 3;                              // Main menu option to exit the application
constexpr int CONNECT_MODE_LOOPBACK = 1;                  // Connection target option to use local loopback IP
constexpr int CONNECT_MODE_MANUAL = 2;                    // Connection target option to manually type peer IP and port
constexpr int USE_DEFAULT_PORT = 0;                       // Shortcut input value to select the default port

// -- IPv4 Parsing Constants -- //

constexpr int MIN_IPV4_OCTET = 0;                         // Minimum numeric value of a single IPv4 octet
constexpr int MAX_IPV4_OCTET = 255;                       // Maximum numeric value of a single IPv4 octet
constexpr std::size_t IPV4_OCTET_COUNT = 4;               // Expected number of octets in an IPv4 address
constexpr std::size_t MAX_OCTET_DIGITS = 3;               // Maximum number of digits allowed in a single IPv4 octet
constexpr int DECIMAL_BASE = 10;                          // Decimal base used when parsing octet digit characters

// -- Logger & Timestamp Formatting Constants -- //

constexpr int TM_YEAR_BASE = 1900;                        // Base year used by std::tm (years since 1900)
constexpr int TWO_DIGIT_YEAR_MOD = 100;                   // Modulo used to extract the last two digits of the year (e.g. 2026 -> 26)
constexpr int TM_MONTH_OFFSET = 1;                        // Offset applied to std::tm::tm_mon (0-11 -> 1-12)
constexpr int TIME_FIELD_WIDTH = 2;                       // Fixed character width for date and time numeric fields (e.g. "08")
constexpr const char* INPUT_PROMPT_TEXT = "[type  ]: ";   // Fixed-width prompt displayed while the user is typing a message
constexpr const char* DEFAULT_PEER_LABEL = "Friend";      // Default display label for a connected peer before contacts/nicknames are added

constexpr const char* LOG_TAG_INFO = "INFO  ";            // Fixed-width log level tags for consistent alignment
constexpr const char* LOG_TAG_WARN = "WARN  ";
constexpr const char* LOG_TAG_ERROR = "ERROR ";
constexpr const char* LOG_TAG_NET = "NET   ";
constexpr const char* LOG_TAG_CRYPTO = "CRYPTO";
constexpr const char* LOG_TAG_SENT = "SENT  ";

// -- Console Input & Terminal Formatting Constants -- //

constexpr int KEY_ENTER_CR = 13;                           // ASCII carriage return produced by Enter in _getch()
constexpr int KEY_ENTER_LF = 10;                           // ASCII line feed character
constexpr int KEY_BACKSPACE = 8;                           // ASCII backspace character
constexpr int KEY_DELETE_BACKSPACE = 127;                  // Alternate delete/backspace key code
constexpr int KEY_EXTENDED_ZERO = 0;                       // Prefix codes emitted by _getch() before extended keys (arrows, F-keys)
constexpr int KEY_EXTENDED_PREFIX = 224;
constexpr int ASCII_PRINTABLE_MIN = 32;                    // Inclusive printable ASCII character range for chat input
constexpr int ASCII_PRINTABLE_MAX = 126;
constexpr unsigned long INPUT_POLL_DELAY_MS = 10;          // Sleep interval in milliseconds between keyboard polls
constexpr const char* ANSI_CLEAR_LINE = "\r\033[2K";       // ANSI escape sequence to return to column 0 and clear the entire current line
constexpr const char* BACKSPACE_ERASE_SEQ = "\b \b";       // Sequence used to visually erase a single typed character on backspace

// -- Cryptography & Contact Key Size Constants (Windows CNG P-256) -- //

constexpr std::size_t P256_COORD_SIZE = 32;                // Byte length of a single 256-bit elliptic curve coordinate or scalar
constexpr std::size_t P256_PUBLIC_KEY_SIZE = 64;           // Byte length of an uncompressed P-256 public key (X || Y)
constexpr std::size_t P256_PRIVATE_KEY_SIZE = 96;          // Byte length of a P-256 private key payload (X || Y || d)
constexpr std::size_t KEY_PREVIEW_BYTE_COUNT = 4;          // Number of leading key bytes shown when formatting an unsaved peer's display label
constexpr int HEX_BYTE_WIDTH = 2;                          // Character width for formatting a single byte as hex in display labels
constexpr const char* UNSAVED_PEER_PREFIX = "Peer-";       // Prefix used for unsaved peers when generating a temporary display label

// -- Windows CNG Crypto & Handshake Constants -- //

constexpr unsigned long P256_KEY_BITS = 256;               // Bit length for NIST P-256 elliptic curve keys
constexpr std::size_t SHA256_DIGEST_SIZE = 32;             // Byte length of a SHA-256 digest and 256-bit symmetric session key
constexpr std::size_t AES_KEY_BYTE_SIZE = 32;
constexpr std::size_t ECDSA_P256_SIGNATURE_SIZE = 64;      // Byte length of a raw P-256 ECDSA signature (R || S)
constexpr unsigned long KDF_PARAM_BUFFER_COUNT = 1;        // Number of BCryptBuffer entries passed to BCryptDeriveKey
constexpr unsigned int HEX_RADIX = 16;                     // Numeric radix used when parsing hexadecimal strings
constexpr const char* HANDSHAKE_PREFIX_EPH = "EPH:";       // Handshake message prefixes and field separator
constexpr std::size_t HANDSHAKE_PREFIX_EPH_LEN = 4;
constexpr const char* HANDSHAKE_PREFIX_AUTH = "AUTH:";
constexpr std::size_t HANDSHAKE_PREFIX_AUTH_LEN = 5;
constexpr const char* HANDSHAKE_PREFIX_ID = "ID:";
constexpr std::size_t HANDSHAKE_PREFIX_ID_LEN = 3;
constexpr const char* HANDSHAKE_FIELD_SEP = ":";
constexpr std::size_t HANDSHAKE_SEP_LEN = 1;

// -- Expected hex/raw payload sizes for handshake validation -- //

constexpr std::size_t P256_PUB_HEX_LEN = P256_PUBLIC_KEY_SIZE * 2;
constexpr std::size_t AUTH_PAYLOAD_RAW_LEN = P256_PUBLIC_KEY_SIZE + ECDSA_P256_SIGNATURE_SIZE;
constexpr std::size_t AUTH_PAYLOAD_HEX_LEN = AUTH_PAYLOAD_RAW_LEN * 2;

// -- Domain separation labels for key derivation -- //

constexpr const char* KDF_LABEL_HANDSHAKE = "HS";
constexpr const char* KDF_LABEL_CHAT = "CHAT";