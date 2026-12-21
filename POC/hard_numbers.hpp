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

// -- AES-256 Core Block Cipher Constants (FIPS 197) -- //

constexpr std::size_t AES_BLOCK_SIZE = 16;                 // AES block size in bytes (128 bits)
constexpr std::size_t AES_NUM_ROUNDS = 14;                 // Number of encryption rounds for AES-256
constexpr std::size_t AES_ROUND_KEY_COUNT = 15;            // Total round keys (Round 0..14)
constexpr std::size_t AES_EXPANDED_KEY_SIZE = 240;         // Expanded key schedule size in bytes (15 * 16)
constexpr std::size_t AES_SBOX_SIZE = 256;                 // Number of entries in the AES S-Box
constexpr std::size_t AES_WORD_SIZE = 4;                   // Bytes per 32-bit key word
constexpr std::size_t AES_COL_STRIDE = 4;                  // State matrix row/column dimension (4x4)
constexpr std::size_t AES_HALF_KEY_SIZE = 16;              // Offset inside 32-byte key period for SubWord-only rule
constexpr std::size_t BITS_PER_BYTE = 8;                   // Bit width of a single byte

constexpr uint8_t AES_GF_HIGH_BIT = 0x80;                  // High-bit mask for GF(2^8) reduction
constexpr uint8_t AES_GF_REDUCTION = 0x1B;                 // Rijndael irreducible polynomial low byte (x^8+x^4+x^3+x+1)
constexpr uint8_t AES_AFFINE_CONST = 0x63;                 // Rijndael S-Box affine constant
constexpr uint8_t AES_GF_INV_POWER = 254;                  // Exponent (2^8 - 2) for multiplicative inverse in GF(2^8)
constexpr uint8_t AES_RCON_INITIAL = 0x01;                 // Initial round constant for key expansion

constexpr uint8_t AES_AFFINE_SHIFT_1 = 1;                  // Bit-rotation offsets for S-Box affine transform
constexpr uint8_t AES_AFFINE_SHIFT_2 = 2;
constexpr uint8_t AES_AFFINE_SHIFT_3 = 3;
constexpr uint8_t AES_AFFINE_SHIFT_4 = 4;

constexpr uint8_t AES_MC_MUL_2 = 0x02;                     // MixColumns GF(2^8) matrix coefficients
constexpr uint8_t AES_MC_MUL_3 = 0x03;
constexpr uint8_t AES_INV_MC_MUL_9 = 0x09;                 // InvMixColumns GF(2^8) matrix coefficients
constexpr uint8_t AES_INV_MC_MUL_11 = 0x0B;
constexpr uint8_t AES_INV_MC_MUL_13 = 0x0D;
constexpr uint8_t AES_INV_MC_MUL_14 = 0x0E;

constexpr std::size_t AES_COL_ROW_0 = 0;                   // Byte offsets within a 4-byte state column
constexpr std::size_t AES_COL_ROW_1 = 1;
constexpr std::size_t AES_COL_ROW_2 = 2;
constexpr std::size_t AES_COL_ROW_3 = 3;

// -- AES-256-GCM Mode Constants (NIST SP 800-38D) -- //

constexpr std::size_t GCM_IV_SIZE = 12;                                    // Standard 96-bit GCM nonce/IV size in bytes
constexpr std::size_t GCM_TAG_SIZE = 16;                                   // Standard 128-bit GCM authentication tag size in bytes
constexpr std::size_t GCM_COUNTER_OFFSET = 12;                             // Starting byte offset of the 32-bit counter in J_0
constexpr uint8_t GCM_INITIAL_COUNTER_SUFFIX = 0x01;                       // Final byte value of initial counter block J_0 (IV || 0x00000001)
constexpr uint8_t GCM_GHASH_R_BYTE = 0xE1;                                 // High byte of NIST SP 800-38D GF(2^128) reduction polynomial
constexpr uint8_t GCM_MSB_MASK = 0x80;                                     // Most significant bit mask for big-endian bit scanning
constexpr std::size_t GCM_MSB_SHIFT = 7;                                   // Bit shift to carry LSB into MSB during 128-bit right shift
constexpr std::size_t GCM_LEN_FIELD_BYTES = 8;                             // Byte width of each 64-bit bit-length field in GHASH final block
constexpr uint8_t GCM_TAMPER_TEST_FLIP = 0x01;                             // Bit flip mask used by negative tamper self-test
constexpr std::size_t GCM_HEX_OVERHEAD = (GCM_IV_SIZE + GCM_TAG_SIZE) * 2; // Hex char overhead for IV + Tag (56 chars)

// Expected hex length of an AES-256-GCM encrypted AUTH/ID handshake payload (IV + Ciphertext + Tag)
constexpr std::size_t AUTH_GCM_HEX_LEN = AUTH_PAYLOAD_HEX_LEN + GCM_HEX_OVERHEAD; 

// -- SQLite Database Configuration & Schema Constants -- //

constexpr const char* DEFAULT_DB_PATH = "chat.db";             // Default local SQLite database file
constexpr const char* TEST_MEMORY_DB_PATH = ":memory:";        // In-memory SQLite path used for self-tests
constexpr int DB_IDENTITY_ROW_ID = 1;                          // Fixed row ID for the single local_identity record
constexpr int MSG_DIRECTION_SENT = 0;                          // Message direction flag: outgoing from local user
constexpr int MSG_DIRECTION_RECEIVED = 1;                      // Message direction flag: incoming from peer
constexpr std::size_t DEFAULT_HISTORY_LOAD_LIMIT = 20;         // Default number of recent messages loaded per chat
constexpr int SQL_FIRST_PARAM = 1;                             // SQLite parameter binding is 1-based
constexpr int SQL_FIRST_COL = 0;                               // SQLite result column indexing is 0-based
constexpr int DB_HALF_DIVISOR = 2;                             // Divisor for in-place chronological message reversal

// -- User Profile & Slash Command Constants -- //

constexpr const char* DB_FILE_EXT = ".db";                     // File extension for per-user SQLite databases
constexpr std::size_t DB_FILE_EXT_LEN = 3;                     // Length of ".db" extension
constexpr const char* DB_SEARCH_PATTERN = "*.db";              // Windows file search wildcard for user DBs

constexpr int AUTH_MENU_SIGN_IN = 1;                           // Startup menu option to sign into an existing DB user
constexpr int AUTH_MENU_NEW_USER = 2;                          // Startup menu option to create a new DB user
constexpr int AUTH_MENU_EXIT = 3;                              // Startup menu option to exit before signing in

constexpr std::size_t MIN_USERNAME_LENGTH = 1;                 // Minimum length of a user profile name
constexpr std::size_t MAX_USERNAME_LENGTH = 32;                // Maximum length of a user profile name
constexpr const char* VALID_USERNAME_CHARS =                   // Safe filename characters allowed in usernames
"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";

constexpr char CHAT_COMMAND_PREFIX = '/';                      // Prefix identifying all chat commands
constexpr const char* CMD_HELP = "/help";                      // Command to print available chat commands
constexpr const char* CMD_MENU = "/menu";                      // Command to return to Host/Connect menu
constexpr const char* CMD_EXIT = "/exit";                      // Command to disconnect and exit application
constexpr const char* CMD_NAME_PREFIX = "/name ";              // Command prefix to assign a nickname to current peer
constexpr std::size_t CMD_NAME_PREFIX_LEN = 6;                 // Length of "/name "