#include "encryption.hpp"
#include "p2p.hpp"
#include "hard_numbers.hpp"
#include "logger.hpp"

class Connection
{
public:
    Connection();

    // Role-based establishment
    bool establish_as_host(int port = PORT);
    bool establish_as_client(const std::string& ip, int port);

    // High-level messaging
    bool send_secure_msg(const std::string& plaintext);
    std::string receive_secure_msg();

    bool is_alive() 
    {
        return m_net && m_net->is_connected();
    }

    bool stop()
    {
        if (m_net) 
        {
            return m_net->disconnect();
        }

        return false;
    }

private:
    std::unique_ptr<network> m_net;
    std::unique_ptr<Encryption> m_crypto;

    // Internal helper to exchange the key
    void handle_handshake(bool is_host);
};




// --constructor implementation-- //

Connection::Connection() : m_crypto(std::make_unique<Encryption>())
{
    // Initialize with default network settings first
    m_net = std::make_unique<network>();
}




// --role-based establishment methods-- //

bool Connection::establish_as_host(int port)
{
    // 1. Create network configured with the chosen listening port
    m_net = std::make_unique<network>(IP_ADDRESS, port);

    // 2. Start listening for incoming connections
    if (!m_net->accept_connection())
    {
        // Return false if accept_connection fails
        return false;
    }

    // 3. Perform the handshake to exchange keys
    handle_handshake(true);

    // 4. Return true to indicate successful establishment
    return true;
}

bool Connection::establish_as_client(const std::string& ip, int port)
{
	// 1. Create a new network object with the provided IP and port
    m_net = std::make_unique<network>(ip, port);

	// 2. Attempt to connect to the host
    if (!m_net->connect_to_peer()) 
    {
		// If connect_to_peer fails, we return false to indicate failure
        return false;
    }
	// 3. Perform the handshake to exchange keys
    handle_handshake(false);
	// 4. Return true to indicate successful establishment
    return true;
}



// --internal handshake method-- //

void Connection::handle_handshake(bool is_host)
{
    if (is_host)
    {
        // 1. Get the raw 32-byte key
        std::array<uint8_t, 32> rawKey = m_crypto->GetKey();

        // 2. Convert key to a Hex String (similar to Encrypt logic)
        std::ostringstream hexKey;
        for (uint8_t byte : rawKey) 
        {
            hexKey << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
        }

        // 3. Add the Header and send
        std::string handshake_msg = "KEY:" + hexKey.str();
        m_net->send_data(handshake_msg);
        Logger::get().log(LogLevel::CRYPTO, "Handshake: Key sent to friend.");
    }
    else
    {
        // 1. Wait for the key
        std::string received = m_net->receive_data();

        // 2. Verify the Header
        if (received.length() >= 4 && received.substr(0, 4) == "KEY:")
        {
            std::string hexKey = received.substr(4);
            std::array<uint8_t, 32> sharedKey;

            // 3. Convert Hex back to 32 bytes
            for (size_t i = 0; i < 32; ++i) 
            {
                std::string byteString = hexKey.substr(i * 2, 2);
                sharedKey[i] = static_cast<uint8_t>(strtol(byteString.c_str(), nullptr, 16));
            }

            // 4. Update our Encryption object with the friend's key
            m_crypto = std::make_unique<Encryption>(sharedKey);
            Logger::get().log(LogLevel::CRYPTO, "Handshake: Key received and synchronized!");
        }
    }
}




// --high-level messaging methods-- //

bool Connection::send_secure_msg(const std::string& plaintext)
{
    std::string ciphertext = m_crypto->Encrypt(plaintext);

	// just to verify that the encryption isnt failing we cheak:
	if (ciphertext.empty())
	{
		Logger::get().log(LogLevel::ERR, "Encryption failed, ciphertext is empty!");
		return false; // exit early since this is a critical failure do not send the message
	}
	else if (ciphertext.length() < plaintext.length())
	{
		Logger::get().log(LogLevel::WARN, "Ciphertext is shorter than plaintext, possible data loss!");
        return false; // exit early since this is a critical failure do not send the message
	}
	else if (ciphertext.length() > plaintext.length() * 2)
	{
		Logger::get().log(LogLevel::WARN, "Ciphertext is unexpectedly long, check encryption logic!");
        return false; // exit early since this is a critical failure do not send the message
	}
    else if (plaintext == ciphertext)
    {
        Logger::get().log(LogLevel::WARN, "Encrypted message is identical to plaintext!");
		return false; // exit early since this is a critical failure do not send the message
    }

    return m_net->send_data(ciphertext);
}

std::string Connection::receive_secure_msg()
{
    std::string ciphertext = m_net->receive_data();
    if (ciphertext.empty()) 
    { 
        return ""; 
    }

    return m_crypto->Decrypt(ciphertext);
}