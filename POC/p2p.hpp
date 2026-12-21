// for networking and our p2p conaction
#include "include/asio.hpp"
#include <iostream>
#include "hard_numbers.hpp"
#include "logger.hpp"

class network
{
public:
    network(const std::string& ip, int p);
    network();
    ~network();

    bool send_data(const std::string& msg);
    std::string receive_data();

    bool accept_connection();
    bool connect_to_peer();

    bool is_connected() const;

    bool disconnect();

    std::string get_peer_ip() const;

    int get_port() const;

private:

    int port = PORT; // Use the constant from hard_numbers.hpp
    std::string ip_address = IP_ADDRESS; // Use the constant from hard_numbers.hpp

    // Core Asio engine objects live safely inside the class private zone
    asio::io_context io_ctx_;
    // Managed via smart pointer so clients never bind a listening port
    std::unique_ptr<asio::ip::tcp::acceptor> acceptor_;

	// Use a smart pointer for the session socket to manage its lifetime automatically
    std::unique_ptr<asio::ip::tcp::socket> session_socket_;
};

// --constructor and destructor implementations-- //

// --Parameterized Constructor-- //
network::network(const std::string& ip, int p) : port(p), ip_address(ip)
{
    // acceptor_ and session_socket_ remain nullptr until accept or connect
}

// --Default Constructor and Destructor-- //
network::network() : port(PORT), ip_address(IP_ADDRESS)
{
    // acceptor_ and session_socket_ remain nullptr until accept or connect
}

network::~network()
{
    // Clean up connections when the class is destroyed
    io_ctx_.stop();
}

// --send and receive methods-- //

bool network::send_data(const std::string& msg)
{
    try
    {
        // Check if we actually have a connection first
        if (session_socket_ && session_socket_->is_open())
        {
            asio::write(*session_socket_, asio::buffer(msg));
        }
        else
        {
            Logger::get().log(LogLevel::ERR, "Send failed: no active connection found.");
            return false;
        }
    }
    catch (std::exception& e)
    {
        Logger::get().log(LogLevel::ERR, std::string("Send error: ") + e.what());
        return false;
    }
    return true;
}

std::string network::receive_data()
{
    try
    {
        if (session_socket_ && session_socket_->is_open())
        {
            char data_buffer[1024] = { 0 };
            asio::error_code ec; // Use error_code to prevent exceptions on disconnect
            size_t bytes_received = session_socket_->read_some(asio::buffer(data_buffer), ec);

            if (ec == asio::error::eof || ec == asio::error::connection_reset)
            {
                session_socket_->close(); // Explicitly close on our end
                return "";
            }

            return std::string(data_buffer, bytes_received);
        }
    }
    catch (std::exception& e)
    {
        if (session_socket_)
        {
            session_socket_->close();
        }
		Logger::get().log(LogLevel::ERR, "Receive failed: " + std::string(e.what()));
    }
    return "";
}

// --connection methods-- //

bool network::accept_connection()
{
    try
    {
        // 1. Bind the acceptor only when hosting so clients never conflict on loopback
        acceptor_ = std::make_unique<asio::ip::tcp::acceptor>(io_ctx_, asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port));

        // 2. Initialize the session socket inside the smart pointer
        session_socket_ = std::make_unique<asio::ip::tcp::socket>(io_ctx_);

        Logger::get().log(LogLevel::INFO, "Waiting for a friend on port " + std::to_string(port) + "...");

        // 3. Block until a peer connects into our session socket
        acceptor_->accept(*session_socket_);

        Logger::get().log(LogLevel::INFO, "Friend connected from: " + session_socket_->remote_endpoint().address().to_string());

        return true;
    }
    catch (std::exception& e)
    {
        Logger::get().log(LogLevel::ERR, "Accept failed: " + std::string(e.what()));
        return false;
    }
}

bool network::connect_to_peer()
{
    try
    {
        // 1. Initialize the socket
        session_socket_ = std::make_unique<asio::ip::tcp::socket>(io_ctx_);

        // 2. Resolve the address and connect
        asio::ip::tcp::endpoint peer_addr(asio::ip::make_address(ip_address), port);
        session_socket_->connect(peer_addr);

        Logger::get().log(LogLevel::INFO, "Successfully connected to " + ip_address + ":" + std::to_string(port));
		return true;
    }
    catch (std::exception& e)
    {
        Logger::get().log(LogLevel::ERR, "Connect failed: " + std::string(e.what()));
		return false;
    }

}

bool network::is_connected() const
{
    return session_socket_ && session_socket_->is_open();
}

bool network::disconnect()
{
    try
    {
        // Close active session socket if open
        if (session_socket_ && session_socket_->is_open())
        {
            session_socket_->close();
        }

        // Close listening acceptor if open so the port is freed cleanly
        if (acceptor_ && acceptor_->is_open())
        {
            acceptor_->close();
        }

        return true;
    }
    catch (std::exception& e)
    {
        Logger::get().log(LogLevel::ERR, "Disconnect failed: " + std::string(e.what()));
        return false;
    }
}

std::string network::get_peer_ip() const
{
    try
    {
        // Query active remote socket IP when connected
        if (session_socket_ && session_socket_->is_open())
        {
            return session_socket_->remote_endpoint().address().to_string();
        }
    }
    catch (std::exception&)
    {
        // Fall back to configured IP if socket is closing
    }

    return ip_address;
}

int network::get_port() const
{
    return port;
}

