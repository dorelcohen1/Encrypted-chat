#pragma once

#include "contacts.hpp"
#include "crypto_cng.hpp"

#include "encryption.hpp"
#include "p2p.hpp"
#include "hard_numbers.hpp"
#include "logger.hpp"
#include "database.hpp"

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

    // Returns the verified peer's saved name or short key label
    std::string get_peer_display_name() const;

    // Returns the verified peer's raw public key bytes
    KeyBytes get_peer_public_key() const;

private:
    std::unique_ptr<network> m_net;
    std::unique_ptr<Encryption> m_crypto;

    KeyBytes m_peerPublicKey;

    // Ensures the local user has a permanent (per-run) ECDSA key pair in ContactBook
    bool ensure_local_identity();

    // Performs 3-step mutual authenticated ECDH + ECDSA handshake
    bool handle_handshake(bool is_host);
};

// --constructor implementation-- //
Connection::Connection() : m_crypto(std::make_unique<Encryption>()), m_peerPublicKey()
{
    // Initialize default network and ensure local permanent identity exists
    m_net = std::make_unique<network>();
    ensure_local_identity();
}

bool Connection::ensure_local_identity()
{
    CryptoBytes pub_key;
    CryptoBytes priv_key;

    // Reuse existing per-run identity if already generated
    if (ContactBook::get().has_local_identity())
    {
        return true;
    }

    // Generate a new ECDSA P-256 identity key pair and store in ContactBook
    if (!CryptoCNG::generate_identity_keypair(pub_key, priv_key))
    {
        Logger::get().log(LogLevel::ERR, "Failed to generate local identity key pair.");
        return false;
    }

    ContactBook::get().set_local_identity(pub_key, priv_key);
    Logger::get().log(LogLevel::CRYPTO, "Local identity ready: " + ContactBook::get().get_display_name(pub_key));
    return true;
}

std::string Connection::get_peer_display_name() const
{
    return ContactBook::get().get_display_name(m_peerPublicKey);
}

KeyBytes Connection::get_peer_public_key() const
{
    return m_peerPublicKey;
}

// --role-based establishment methods-- //

bool Connection::establish_as_host(int port)
{
    // 1. Create network configured with the chosen listening port
    m_net = std::make_unique<network>(IP_ADDRESS, port);

    // 2. Start listening for incoming connections
    if (!m_net->accept_connection())
    {
        return false;
    }

    // 3. Perform authenticated handshake; disconnect if verification fails
    if (!handle_handshake(true))
    {
        m_net->disconnect();
        return false;
    }

    return true;
}

bool Connection::establish_as_client(const std::string& ip, int port)
{
    // 1. Create a new network object with the provided IP and port
    m_net = std::make_unique<network>(ip, port);

    // 2. Attempt to connect to the host
    if (!m_net->connect_to_peer())
    {
        return false;
    }

    // 3. Perform authenticated handshake; disconnect if verification fails
    if (!handle_handshake(false))
    {
        m_net->disconnect();
        return false;
    }

    return true;
}

// --internal handshake method-- //

bool Connection::handle_handshake(bool is_host)
{
    CryptoBytes my_id_pub = ContactBook::get().get_local_public_key();
    CryptoBytes my_id_priv = ContactBook::get().get_local_private_key();
    CryptoBytes my_eph_pub;
    CryptoBytes my_eph_priv;
    CryptoBytes peer_eph_pub;
    CryptoBytes peer_id_pub;
    CryptoBytes ecdh_secret;
    CryptoBytes transcript;
    CryptoBytes hs_key_vec;
    CryptoBytes chat_key_vec;
    CryptoBytes my_sig;
    CryptoBytes peer_sig;
    std::array<uint8_t, AES_KEY_BYTE_SIZE> hs_key_arr{};
    std::array<uint8_t, AES_KEY_BYTE_SIZE> chat_key_arr{};
    std::string received = "";
    std::string raw_auth = "";
    std::string enc_auth = "";
    std::string dec_auth = "";
    std::size_t i = 0;

    // Confirm local permanent identity is ready
    if (my_id_pub.empty() || my_id_priv.empty())
    {
        Logger::get().log(LogLevel::ERR, "Handshake aborted: local identity missing.");
        return false;
    }

    // Generate fresh temporary ECDH P-256 key pair for this session only
    if (!CryptoCNG::generate_ephemeral_keypair(my_eph_pub, my_eph_priv))
    {
        Logger::get().log(LogLevel::ERR, "Handshake aborted: failed to generate temporary keys.");
        return false;
    }

    if (is_host)
    {
        // Step 1 (Host -> Client): Send Host's temporary ECDH public key
        if (!m_net->send_data(std::string(HANDSHAKE_PREFIX_EPH) + CryptoCNG::bytes_to_hex(my_eph_pub)))
        {
            return false;
        }

        // Step 2 (Host <- Client): Receive Client's ephemeral key + encrypted identity & signature
        received = m_net->receive_data();
        if (received.length() != (HANDSHAKE_PREFIX_AUTH_LEN + P256_PUB_HEX_LEN + HANDSHAKE_SEP_LEN + AUTH_GCM_HEX_LEN))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: invalid AUTH packet length.");
            return false;
        }

        if (received.substr(0, HANDSHAKE_PREFIX_AUTH_LEN) != HANDSHAKE_PREFIX_AUTH)
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: missing AUTH prefix.");
            return false;
        }

        if (!CryptoCNG::hex_to_bytes(received.substr(HANDSHAKE_PREFIX_AUTH_LEN, P256_PUB_HEX_LEN), peer_eph_pub))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: malformed peer ephemeral key.");
            return false;
        }

        enc_auth = received.substr(HANDSHAKE_PREFIX_AUTH_LEN + P256_PUB_HEX_LEN + HANDSHAKE_SEP_LEN);

        // Compute ECDH shared secret and transcript (Eph_Host || Eph_Client)
        if (!CryptoCNG::compute_ecdh_secret(my_eph_priv, peer_eph_pub, ecdh_secret))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: ECDH secret agreement error.");
            return false;
        }

        transcript = my_eph_pub;
        for (i = 0; i < peer_eph_pub.size(); ++i)
        {
            transcript.push_back(peer_eph_pub[i]);
        }

        // Derive temporary handshake encryption key to decrypt Client's identity proof
        if (!CryptoCNG::derive_key(ecdh_secret, transcript, KDF_LABEL_HANDSHAKE, hs_key_vec))
        {
            return false;
        }

        for (i = 0; i < AES_KEY_BYTE_SIZE; ++i)
        {
            hs_key_arr[i] = hs_key_vec[i];
        }

        Encryption hs_crypto(hs_key_arr);
        dec_auth = hs_crypto.Decrypt(enc_auth);
        if (dec_auth.length() != AUTH_PAYLOAD_RAW_LEN)
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: invalid decrypted AUTH size.");
            return false;
        }

        peer_id_pub.assign(dec_auth.begin(), dec_auth.begin() + P256_PUBLIC_KEY_SIZE);
        peer_sig.assign(dec_auth.begin() + P256_PUBLIC_KEY_SIZE, dec_auth.end());

        // Verify Client actually holds the private key matching peer_id_pub
        if (!CryptoCNG::verify_signature(peer_id_pub, transcript, peer_sig))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: peer identity signature verification failed!");
            return false;
        }

        // Step 3 (Host -> Client): Sign transcript and send encrypted Host identity proof
        if (!CryptoCNG::sign_data(my_id_priv, transcript, my_sig))
        {
            return false;
        }

        raw_auth.reserve(AUTH_PAYLOAD_RAW_LEN);
        for (i = 0; i < my_id_pub.size(); ++i)
        {
            raw_auth.push_back(static_cast<char>(my_id_pub[i]));
        }

        for (i = 0; i < my_sig.size(); ++i)
        {
            raw_auth.push_back(static_cast<char>(my_sig[i]));
        }

        if (!m_net->send_data(std::string(HANDSHAKE_PREFIX_ID) + hs_crypto.Encrypt(raw_auth)))
        {
            return false;
        }
    }
    else
    {
        // Step 1 (Client <- Host): Receive Host's temporary ECDH public key
        received = m_net->receive_data();
        if (received.length() != (HANDSHAKE_PREFIX_EPH_LEN + P256_PUB_HEX_LEN) ||
            received.substr(0, HANDSHAKE_PREFIX_EPH_LEN) != HANDSHAKE_PREFIX_EPH)
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: invalid EPH packet from host.");
            return false;
        }

        if (!CryptoCNG::hex_to_bytes(received.substr(HANDSHAKE_PREFIX_EPH_LEN), peer_eph_pub))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: malformed host ephemeral key.");
            return false;
        }

        // Compute ECDH shared secret and transcript (Eph_Host || Eph_Client)
        if (!CryptoCNG::compute_ecdh_secret(my_eph_priv, peer_eph_pub, ecdh_secret))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: ECDH secret agreement error.");
            return false;
        }

        transcript = peer_eph_pub;
        for (i = 0; i < my_eph_pub.size(); ++i)
        {
            transcript.push_back(my_eph_pub[i]);
        }

        // Derive temporary handshake encryption key
        if (!CryptoCNG::derive_key(ecdh_secret, transcript, KDF_LABEL_HANDSHAKE, hs_key_vec))
        {
            return false;
        }

        for (i = 0; i < AES_KEY_BYTE_SIZE; ++i)
        {
            hs_key_arr[i] = hs_key_vec[i];
        }

        Encryption hs_crypto(hs_key_arr);

        // Step 2 (Client -> Host): Sign transcript and send ephemeral key + encrypted identity proof
        if (!CryptoCNG::sign_data(my_id_priv, transcript, my_sig))
        {
            return false;
        }

        raw_auth.reserve(AUTH_PAYLOAD_RAW_LEN);
        for (i = 0; i < my_id_pub.size(); ++i)
        {
            raw_auth.push_back(static_cast<char>(my_id_pub[i]));
        }

        for (i = 0; i < my_sig.size(); ++i)
        {
            raw_auth.push_back(static_cast<char>(my_sig[i]));
        }

        if (!m_net->send_data(std::string(HANDSHAKE_PREFIX_AUTH) + CryptoCNG::bytes_to_hex(my_eph_pub) + HANDSHAKE_FIELD_SEP + hs_crypto.Encrypt(raw_auth)))
        {
            return false;
        }

        // Step 3 (Client <- Host): Receive and verify Host's encrypted identity proof
        received = m_net->receive_data();
        if (received.length() != (HANDSHAKE_PREFIX_ID_LEN + AUTH_GCM_HEX_LEN) ||
            received.substr(0, HANDSHAKE_PREFIX_ID_LEN) != HANDSHAKE_PREFIX_ID)
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: invalid ID packet from host.");
            return false;
        }

        dec_auth = hs_crypto.Decrypt(received.substr(HANDSHAKE_PREFIX_ID_LEN));
        if (dec_auth.length() != AUTH_PAYLOAD_RAW_LEN)
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: invalid decrypted ID size.");
            return false;
        }

        peer_id_pub.assign(dec_auth.begin(), dec_auth.begin() + P256_PUBLIC_KEY_SIZE);
        peer_sig.assign(dec_auth.begin() + P256_PUBLIC_KEY_SIZE, dec_auth.end());

        if (!CryptoCNG::verify_signature(peer_id_pub, transcript, peer_sig))
        {
            Logger::get().log(LogLevel::ERR, "Handshake failed: host identity signature verification failed!");
            return false;
        }
    }

    // Bind both verified identities into the final transcript and derive the 256-bit chat key
    if (is_host)
    {
        for (i = 0; i < my_id_pub.size(); ++i)
        {
            transcript.push_back(my_id_pub[i]);
        }

        for (i = 0; i < peer_id_pub.size(); ++i)
        {
            transcript.push_back(peer_id_pub[i]);
        }
    }
    else
    {
        for (i = 0; i < peer_id_pub.size(); ++i)
        {
            transcript.push_back(peer_id_pub[i]);
        }

        for (i = 0; i < my_id_pub.size(); ++i)
        {
            transcript.push_back(my_id_pub[i]);
        }
    }

    if (!CryptoCNG::derive_key(ecdh_secret, transcript, KDF_LABEL_CHAT, chat_key_vec))
    {
        Logger::get().log(LogLevel::ERR, "Handshake failed: could not derive chat key.");
        return false;
    }

    for (i = 0; i < AES_KEY_BYTE_SIZE; ++i)
    {
        chat_key_arr[i] = chat_key_vec[i];
    }

    // Register verified peer in ContactBook and load the shared 256-bit session key
    // Record verified peer in RAM ContactBook and SQLite database
    std::string peer_ip = m_net->get_peer_ip();
    int peer_port = m_net->get_port();
    std::string now_ts = Logger::current_timestamp();
    DbContactRecord db_peer;

    m_peerPublicKey = peer_id_pub;
    ContactBook::get().add_or_update_contact(m_peerPublicKey, "", false, peer_ip, peer_port, now_ts);

    if (Database::get().is_open())
    {
        db_peer.public_key = m_peerPublicKey;
        db_peer.name = "";
        db_peer.is_saved = false;
        db_peer.last_ip = peer_ip;
        db_peer.last_port = peer_port;
        db_peer.last_seen = now_ts;
        Database::get().upsert_contact(db_peer);
    }

    m_crypto = std::make_unique<Encryption>(chat_key_arr);

    Logger::get().log(LogLevel::CRYPTO, "Mutual identity verified with " + ContactBook::get().get_display_name(m_peerPublicKey) + ". Chat key synchronized!");
    return true;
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
    else if (ciphertext.length() > (plaintext.length() * HEX_BYTE_WIDTH) + GCM_HEX_OVERHEAD)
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

