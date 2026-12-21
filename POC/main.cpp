#include <iostream>
#include <thread>
#include "logger.hpp"
#include <conio.h>
#include <atomic> // Added for thread-safe flags
#include <limits> // added for std::numeric_limits and Minimum and maximum values
#include "connection.hpp"
#include "aes256.hpp"
#include "aes256_gcm.hpp"
#include "crypto_cng.hpp"

// atomic is used here to ensure that the 'running' flag can be safely read and written by multiple threads without data races.
std::atomic<bool> running{ false }; // Changed to atomic

void message_listener(Connection& conn)
{
    std::string msg = "";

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

        // Display non-empty received messages with local timestamp
        if (!msg.empty())
        {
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

    std::cout << "\n";

    while (true) // Infinite loop to allow returning to menu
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
        Logger::get().log(LogLevel::INFO, "Secure link established with " + conn.get_peer_display_name() + "! (type 'menu' to go back)");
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

            if (input == "menu" || input == "exit")
            {
                Logger::get().set_chat_active(false);
                running = false;

                if (!conn.stop())
                {
                    Logger::get().log(LogLevel::ERR, "Failed to stop connection.");
                    return 1;
                }

                break;
            }

            if (!input.empty())
            {
                if (!conn.send_secure_msg(input))
                {
                    Logger::get().set_chat_active(false);
                    running = false;
                    break;
                }

                // Log confirmed sent message in place of the typing prompt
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

    return 0;
}