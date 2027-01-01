#include "code.hpp"

int main()
{
	// Run self-tests for cryptography and database before starting the application
	if (test() != 0)
	{
		Logger::get().log(LogLevel::ERR, "Self-test failed. Exiting application.");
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