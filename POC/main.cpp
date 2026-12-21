#include <iostream>
#include <thread>
#include <conio.h>
#include <atomic> // Added for thread-safe flags
#include <limits> // added for std::numeric_limits and Minimum and maximum values
#include "connection.hpp"
#include "aes256.hpp"
#include "aes256_gcm.hpp"
#include "crypto_cng.hpp"
#include "database.hpp"

// atomic is used here to ensure that the 'running' flag can be safely read and written by multiple threads without data races.
std::atomic<bool> running{ false }; // Changed to atomic

void message_listener(Connection& conn)
{
    std::string msg = "";
    std::string timestamp = "";

    while (running)
    {
        msg = conn.receive_secure_msg();

        // Exit quietly if the local user already stopped the session
        if (!running)
        {
            break;
        }

        // Handle remote disconnect cleanly without leaving a broken prompt
        if (msg.empty() && !conn.is_alive())
        {
            Logger::get().log_and_end_chat(LogLevel::WARN, "Connection lost.");
            running = false;
            break;
        }

        // Save received message to DB linked by peer public key and print it
        if (!msg.empty())
        {
            timestamp = Logger::current_timestamp();
            Database::get().save_message(conn.get_peer_public_key(), MSG_DIRECTION_RECEIVED, msg, timestamp);
            Logger::get().log_chat_received(conn.get_peer_display_name(), msg);
        }
    }
}

// Reads an integer from std::cin safely and clears leftover buffer/error state
bool read_int_safely(int& out_value)
{
    bool is_valid = false;

    // Attempt to read an integer from standard input
    if (std::cin >> out_value)
    {
        is_valid = true;
    }
    else
    {
        // Clear stream error flags when non-numeric input is entered
        std::cin.clear();
        is_valid = false;
    }

    // Flush the rest of the input line including the trailing newline
    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
    return is_valid;
}

// Validates an IPv4 string for length, allowed characters, and 4 octets (0-255)
bool is_valid_ipv4(const std::string& ip)
{
    std::size_t index = 0;
    std::size_t octet_count = 0;
    std::size_t octet_digits = 0;
    int octet_value = 0;
    bool has_leading_zero = false;
    char current_char = '\0';

    // Check overall IPv4 string length bounds
    if (ip.length() < MIN_IPV4_LENGTH || ip.length() > MAX_IPV4_LENGTH)
    {
        return false;
    }

    // Reject characters outside digits and dots
    if (ip.find_first_not_of(VALID_IP_CHARS) != std::string::npos)
    {
        return false;
    }

    // Reject leading or trailing dots
    if (ip[0] == '.' || ip[ip.length() - 1] == '.')
    {
        return false;
    }

    // Walk through each character to validate dot placement and octet values
    for (index = 0; index < ip.length(); ++index)
    {
        current_char = ip[index];

        if (current_char == '.')
        {
            // Reject empty octets from consecutive dots
            if (octet_digits == 0)
            {
                return false;
            }

            // Commit octet and reset counters for the next octet
            octet_count += 1;
            octet_digits = 0;
            octet_value = 0;
            has_leading_zero = false;
        }
        else
        {
            // Reject multi-digit octets with a leading zero (e.g. "01")
            if (octet_digits == 0 && current_char == '0')
            {
                has_leading_zero = true;
            }
            else if (has_leading_zero)
            {
                return false;
            }

            // Verify digit count per octet does not exceed 3
            octet_digits += 1;
            if (octet_digits > MAX_OCTET_DIGITS)
            {
                return false;
            }

            // Build octet integer value and verify 0-255 bounds
            octet_value = (octet_value * DECIMAL_BASE) + (current_char - '0');
            if (octet_value < MIN_IPV4_OCTET || octet_value > MAX_IPV4_OCTET)
            {
                return false;
            }
        }
    }

    // Ensure the last octet was non-empty and total count equals 4
    if (octet_digits == 0)
    {
        return false;
    }

    octet_count += 1;
    if (octet_count != IPV4_OCTET_COUNT)
    {
        return false;
    }

    return true;
}

// Prompts the user for a valid TCP port or 0 to select the default port
int prompt_for_port(const std::string& prompt_label)
{
    int port = 0;
    bool valid_port = false;

    // Loop until a valid port or default shortcut is entered
    while (!valid_port)
    {

        Logger::get().print_raw(prompt_label + " (" + std::to_string(MIN_PORT) + "-" + std::to_string(MAX_PORT) + ", or " + std::to_string(USE_DEFAULT_PORT) + " for default " + std::to_string(PORT) + "): ");

        if (!read_int_safely(port))
        {
            Logger::get().log(LogLevel::ERR, "Invalid input. Please enter a numeric port.");
            continue;
        }

        if (port == USE_DEFAULT_PORT)
        {
            port = PORT;
            valid_port = true;
        }
        else if (port < MIN_PORT || port > MAX_PORT)
        {
            Logger::get().log(LogLevel::ERR, "Invalid port. Please enter a number between " + std::to_string(MIN_PORT) + " and " + std::to_string(MAX_PORT) + ".");
        }
        else
        {
            valid_port = true;
        }
    }

    return port;
}

// Prompts the user to pick loopback or manually enter a peer IPv4 and port
void prompt_for_connection_target(std::string& out_ip, int& out_port)
{
    int connect_mode = 0;
    bool valid_mode = false;
    bool valid_ip = false;

    // Ask whether to connect over local loopback or to a remote peer IP
    while (!valid_mode)
    {
        Logger::get().print_raw("\nConnection Target:\n" + std::to_string(CONNECT_MODE_LOOPBACK) + ". Loopback (" + IP_ADDRESS + ")\n" + std::to_string(CONNECT_MODE_MANUAL) + ". Enter Peer IP & Port\nChoice: ");

        if (!read_int_safely(connect_mode))
        {
            Logger::get().log(LogLevel::ERR, "Invalid input. Please enter " + std::to_string(CONNECT_MODE_LOOPBACK) + " or " + std::to_string(CONNECT_MODE_MANUAL) + ".");
            continue;
        }

        if (connect_mode == CONNECT_MODE_LOOPBACK)
        {
            out_ip = IP_ADDRESS;
            valid_mode = true;
        }
        else if (connect_mode == CONNECT_MODE_MANUAL)
        {
            // Prompt until a strictly valid IPv4 address is provided
            while (!valid_ip)
            {
                Logger::get().print_raw("Enter Peer IP: ");
                std::getline(std::cin, out_ip);

                if (!is_valid_ipv4(out_ip))
                {
                    Logger::get().log(LogLevel::ERR, "Invalid IP address. Please enter a valid IPv4 address.");
                }
                else
                {
                    valid_ip = true;
                }
            }

            valid_mode = true;
        }
        else
        {
            Logger::get().log(LogLevel::ERR, "Invalid choice. Please enter " + std::to_string(CONNECT_MODE_LOOPBACK) + " or " + std::to_string(CONNECT_MODE_MANUAL) + ".");
        }
    }

    // Prompt for the destination port after IP selection
    out_port = prompt_for_port("Enter Peer Port");
}

// Reads a line non-blockingly via _kbhit/_getch while preserving live typing on interrupts
bool read_chat_line(std::string& out_line)
{
    int key_code = 0;
    bool line_ready = false;

    // Poll keyboard input while the chat session remains active
    while (running)
    {
        while (_kbhit())
        {
            key_code = _getch();

            // Consume and ignore two-byte extended keys (arrows, F-keys, etc.)
            if (key_code == KEY_EXTENDED_ZERO || key_code == KEY_EXTENDED_PREFIX)
            {
                (void)_getch();
                continue;
            }

            // Submit the completed message when Enter is pressed
            if (key_code == KEY_ENTER_CR || key_code == KEY_ENTER_LF)
            {
                line_ready = Logger::get().submit_typing_line(out_line);
                if (line_ready)
                {
                    return true;
                }
            }
            else if (key_code == KEY_BACKSPACE || key_code == KEY_DELETE_BACKSPACE)
            {
                // Erase the last typed character
                Logger::get().backspace_typing_char();
            }
            else if (key_code >= ASCII_PRINTABLE_MIN && key_code <= ASCII_PRINTABLE_MAX)
            {
                // Add printable ASCII characters to the typing buffer
                Logger::get().append_typing_char(static_cast<char>(key_code));
            }
        }

        // Sleep briefly to keep CPU usage near zero while idle
        Sleep(INPUT_POLL_DELAY_MS);
    }

    return false;
}

// Validates that a username contains only safe filename characters
bool is_valid_username(const std::string& username)
{
    std::size_t i = 0;
    std::string allowed = VALID_USERNAME_CHARS;

    if (username.length() < MIN_USERNAME_LENGTH || username.length() > MAX_USERNAME_LENGTH)
    {
        return false;
    }

    for (i = 0; i < username.length(); ++i)
    {
        if (allowed.find(username[i]) == std::string::npos)
        {
            return false;
        }
    }

    return true;
}

// Scans the working directory for existing *.db user profile files
std::vector<std::string> list_existing_users()
{
    std::vector<std::string> users;
    WIN32_FIND_DATAA find_data{};
    HANDLE find_handle = INVALID_HANDLE_VALUE;
    std::string filename = "";

    find_handle = FindFirstFileA(DB_SEARCH_PATTERN, &find_data);
    if (find_handle == INVALID_HANDLE_VALUE)
    {
        return users;
    }

    // Extract username by stripping the trailing ".db" extension
    do
    {
        filename = find_data.cFileName;
        if (filename.length() > DB_FILE_EXT_LEN)
        {
            users.push_back(filename.substr(0, filename.length() - DB_FILE_EXT_LEN));
        }
    } while (FindNextFileA(find_handle, &find_data) != 0);

    FindClose(find_handle);
    return users;
}

// Checks whether a database file already exists on disk
bool user_db_exists(const std::string& db_path)
{
    DWORD attrs = GetFileAttributesA(db_path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES;
}

// Opens user DB, hooks Logger, and loads or initializes permanent identity + contacts
bool open_user_profile(const std::string& username, bool is_new_user)
{
    std::string db_path = username + DB_FILE_EXT;
    DbIdentityRecord id_rec;
    CryptoBytes pub_key;
    CryptoBytes priv_key;
    std::vector<DbContactRecord> db_contacts;
    std::vector<Contact> ram_contacts;
    Contact ram_entry;
    std::size_t i = 0;

    if (!Database::get().open(db_path))
    {
        return false;
    }

    // Hook Logger system/network/crypto events into system_logs table
    Logger::get().set_db_callback([](const std::string& ts, const std::string& tag, const std::string& message)
        {
            Database::get().save_system_log(ts, tag, message);
        });

    // Load existing identity or create and persist one on first launch
    if (Database::get().load_local_identity(id_rec))
    {
        ContactBook::get().set_local_identity(id_rec.public_key, id_rec.private_key);
        Logger::get().log(LogLevel::CRYPTO, "Signed in as " + username + " (" + ContactBook::get().get_display_name(id_rec.public_key) + ")");
    }
    else
    {
        if (!CryptoCNG::generate_identity_keypair(pub_key, priv_key))
        {
            Logger::get().log(LogLevel::ERR, "Failed to generate permanent user identity.");
            return false;
        }

        id_rec.public_key = pub_key;
        id_rec.private_key = priv_key;
        id_rec.display_name = username;
        id_rec.created_at = Logger::current_timestamp();

        Database::get().save_local_identity(id_rec);
        ContactBook::get().set_local_identity(pub_key, priv_key);

        if (is_new_user)
        {
            Logger::get().log(LogLevel::CRYPTO, "Created new user '" + username + "' (" + ContactBook::get().get_display_name(pub_key) + ")");
        }
    }

    // Load all saved contacts from SQLite into RAM ContactBook
    if (Database::get().load_all_contacts(db_contacts))
    {
        ram_contacts.reserve(db_contacts.size());
        for (i = 0; i < db_contacts.size(); ++i)
        {
            ram_entry.public_key = db_contacts[i].public_key;
            ram_entry.name = db_contacts[i].name;
            ram_entry.is_saved = db_contacts[i].is_saved;
            ram_entry.last_ip = db_contacts[i].last_ip;
            ram_entry.last_port = db_contacts[i].last_port;
            ram_entry.last_seen = db_contacts[i].last_seen;
            ram_contacts.push_back(ram_entry);
        }

        ContactBook::get().load_contacts(ram_contacts);
        Logger::get().log(LogLevel::INFO, "Loaded " + std::to_string(ram_contacts.size()) + " contact(s) from database.");
    }

    return true;
}

// Handles startup Sign In vs Create New User selection
bool prompt_user_auth()
{
    int auth_choice = 0;
    int user_index = 0;
    std::size_t i = 0;
    std::vector<std::string> users;
    std::string username = "";
    bool authenticated = false;

    while (!authenticated)
    {
        Logger::get().print_raw("\n--- USER PROFILE ---", true);
        Logger::get().print_raw(std::to_string(AUTH_MENU_SIGN_IN) + ". Sign In", true);
        Logger::get().print_raw(std::to_string(AUTH_MENU_NEW_USER) + ". Create New User", true);
        Logger::get().print_raw(std::to_string(AUTH_MENU_EXIT) + ". Exit", true);
        Logger::get().print_raw("Choice: ");

        if (!read_int_safely(auth_choice))
        {
            Logger::get().log(LogLevel::ERR, "Invalid choice. Please enter a number.");
            continue;
        }

        if (auth_choice == AUTH_MENU_EXIT)
        {
            return false;
        }
        else if (auth_choice == AUTH_MENU_SIGN_IN)
        {
            users = list_existing_users();
            if (users.empty())
            {
                Logger::get().log(LogLevel::WARN, "No existing user databases found. Please create a new user.");
                continue;
            }

            Logger::get().print_raw("\nSelect User:", true);
            for (i = 0; i < users.size(); ++i)
            {
                Logger::get().print_raw(std::to_string(i + 1) + ". " + users[i], true);
            }

            Logger::get().print_raw("User number: ");
            if (!read_int_safely(user_index) || user_index < 1 || static_cast<std::size_t>(user_index) > users.size())
            {
                Logger::get().log(LogLevel::ERR, "Invalid user selection.");
                continue;
            }

            if (open_user_profile(users[static_cast<std::size_t>(user_index - 1)], false))
            {
                authenticated = true;
            }
        }
        else if (auth_choice == AUTH_MENU_NEW_USER)
        {
            Logger::get().print_raw("Enter new username (letters, digits, _, -): ");
            std::getline(std::cin, username);

            if (!is_valid_username(username))
            {
                Logger::get().log(LogLevel::ERR, "Invalid username. Use 1-32 letters, digits, '_' or '-'.");
                continue;
            }

            if (user_db_exists(username + DB_FILE_EXT))
            {
                Logger::get().log(LogLevel::WARN, "User '" + username + "' already exists. Choose Sign In or a different name.");
                continue;
            }

            if (open_user_profile(username, true))
            {
                authenticated = true;
            }
        }
        else
        {
            Logger::get().log(LogLevel::ERR, "Invalid choice.");
        }
    }

    return true;
}

// Loads and prints saved chat history for the connected peer in chronological order
void display_peer_chat_history(const Connection& conn)
{
    std::vector<DbMessageRecord> history;
    std::string peer_label = conn.get_peer_display_name();
    std::string sender_label = "";
    std::size_t i = 0;

    if (!Database::get().get_recent_messages(conn.get_peer_public_key(), DEFAULT_HISTORY_LOAD_LIMIT, history))
    {
        return;
    }

    if (history.empty())
    {
        return;
    }

    Logger::get().print_raw("--- Previous Chat History ---", true);
    for (i = 0; i < history.size(); ++i)
    {
        sender_label = (history[i].direction == MSG_DIRECTION_SENT) ? LOG_TAG_SENT : peer_label;
        Logger::get().print_history_line(history[i].timestamp, sender_label, history[i].content);
    }

    Logger::get().print_raw("--- Live Chat ---", true);
}

int main()
{
	// before entering the main menu, run a self-test of the AES-256 implementation to ensure correctness
	// this test is the NIST FIPS 197 Appendix C.3 test vectors for AES-256, which are known to be correct and made by the NIST organization
	// for the USA government, so if this test fails, it means the AES-256 implementation is broken and should not be used for secure communication
    if (Aes256::run_fips197_self_test())
    {
        Logger::get().log(LogLevel::CRYPTO, "AES-256 FIPS 197 self-test PASSED!");
    }
    else
    {
        Logger::get().log(LogLevel::ERR, "AES-256 FIPS 197 self-test FAILED!");
		return 1;
    }
    // Verify AES-256-GCM (CTR + GHASH) against official NIST SP 800-38D Test Cases 15 & 16
    if (Aes256Gcm::run_sp800_38d_self_test())
    {
        Logger::get().log(LogLevel::CRYPTO, "AES-256-GCM NIST SP 800-38D self-test PASSED!");
    }
    else
    {
        Logger::get().log(LogLevel::ERR, "AES-256-GCM NIST SP 800-38D self-test FAILED!");
        return 1;
    }
    // Verify Windows CNG CSPRNG, SHA-256, ECDSA P-256, and ECDH P-256 on startup
    if (CryptoCNG::run_self_test())
    {
        Logger::get().log(LogLevel::CRYPTO, "CryptoCNG (CSPRNG, SHA-256, ECDSA, ECDH) self-test PASSED!");
    }
    else
    {
        Logger::get().log(LogLevel::ERR, "CryptoCNG self-test FAILED!");
        return 1;
    }
	if (Database::run_self_test())
	{
		Logger::get().log(LogLevel::INFO, "Database self-test PASSED!");
	}
	else
	{
		Logger::get().log(LogLevel::ERR, "Database self-test FAILED!");
		return 1;
	}

    std::cout << "\n";

    if (!prompt_user_auth())
    {
        return 0;
    }

    bool exit_app = false;

    while (!exit_app) // Infinite loop to allow returning to menu
    {
        Connection conn;
        int choice = 0;
        int host_port = PORT;
        std::string ip = "";
        int port = PORT;

        Logger::get().print_raw("\n--- ENCRYPTED P2P CHAT ---", true);
        Logger::get().print_raw(std::to_string(MENU_HOST) + ". Host", true);
        Logger::get().print_raw(std::to_string(MENU_CONNECT) + ". Connect", true);
        Logger::get().print_raw(std::to_string(MENU_EXIT) + ". Exit", true);
        Logger::get().print_raw("Choice: ");

        if (!read_int_safely(choice))
        {
            Logger::get().log(LogLevel::ERR, "Invalid menu choice. Please enter a number.");
            continue;
        }

        if (choice == MENU_EXIT)
        {
            break;
        }

        if (choice == MENU_HOST)
        {
            // Let the host pick a listening port (or 0 for default 8080)
            host_port = prompt_for_port("Enter Port to listen on");

            if (!conn.establish_as_host(host_port))
            {
                continue;
            }
        }
        else if (choice == MENU_CONNECT)
        {
            // Ask for loopback vs manual IP, plus destination port
            prompt_for_connection_target(ip, port);

            if (!conn.establish_as_client(ip, port))
            {
                continue;
            }
        }
        else
        {
            Logger::get().log(LogLevel::ERR, "Invalid choice. Please select " + std::to_string(MENU_HOST) + ", " + std::to_string(MENU_CONNECT) + ", or " + std::to_string(MENU_EXIT) + ".");
            continue;
        }

        running = true;
        Logger::get().log(LogLevel::INFO, "Secure link established with " + conn.get_peer_display_name() + "! (type '/help' for commands)");
        display_peer_chat_history(conn);
        Logger::get().set_chat_active(true);

        std::thread listener(message_listener, std::ref(conn));

        while (running)
        {
            std::string input = "";

            // Show the typing prompt if not already visible
            Logger::get().show_input_prompt();

            // Wait for completed line or exit immediately if connection drops
            if (!read_chat_line(input))
            {
                break;
            }

            // Handle all slash commands starting with '/'
            if (!input.empty() && input[0] == CHAT_COMMAND_PREFIX)
            {
                if (input == CMD_MENU)
                {
                    Logger::get().set_chat_active(false);
                    running = false;
                    conn.stop();
                    break;
                }
                else if (input == CMD_EXIT)
                {
                    Logger::get().set_chat_active(false);
                    running = false;
                    exit_app = true;
                    conn.stop();
                    break;
                }
                else if (input == CMD_HELP)
                {
                    Logger::get().log(LogLevel::INFO, "Commands: /name <nickname> | /menu | /exit | /help");
                    continue;
                }
                else if (input.rfind(CMD_NAME_PREFIX, 0) == 0)
                {
                    std::string new_name = input.substr(CMD_NAME_PREFIX_LEN);
                    if (new_name.empty())
                    {
                        Logger::get().log(LogLevel::WARN, "Usage: /name <nickname>");
                    }
                    else
                    {
                        ContactBook::get().set_contact_name(conn.get_peer_public_key(), new_name, true);
                        Database::get().set_contact_name(conn.get_peer_public_key(), new_name, true);
                        Logger::get().log(LogLevel::INFO, "Peer saved as: " + new_name);
                    }

                    continue;
                }
                else
                {
                    Logger::get().log(LogLevel::WARN, "Unknown command. Type /help for available commands.");
                    continue;
                }
            }

            if (!input.empty())
            {
                if (!conn.send_secure_msg(input))
                {
                    Logger::get().set_chat_active(false);
                    running = false;
                    break;
                }

                // Persist outgoing message to SQLite and display it
                Database::get().save_message(conn.get_peer_public_key(), MSG_DIRECTION_SENT, input, Logger::current_timestamp());
                Logger::get().log_chat_sent(input);
            }
        }

        if (listener.joinable())
        {
            listener.join();
        }

        Logger::get().set_chat_active(false);
        Logger::get().log(LogLevel::INFO, "Returning to Main Menu...");
    }

    Logger::get().set_db_callback(nullptr);
    Database::get().close();
    return 0;
}