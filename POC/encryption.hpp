#pragma once

#include <array>
#include <string>
#include <cstdint>
#include <cstddef>
#include "aes256_gcm.hpp"    
#include "crypto_cng.hpp"
#include "hard_numbers.hpp" 
#include "logger.hpp"

// High-level message encryption wrapper backed by standard AES-256-GCM
class Encryption
{
public:
    // Generates a fresh 256-bit key using Windows CSPRNG
    Encryption();

    // Loads an existing 256-bit shared session key
    explicit Encryption(const std::array<uint8_t, AES_KEY_BYTE_SIZE>& sharedKey);

    // Exports the active 256-bit key
    std::array<uint8_t, AES_KEY_BYTE_SIZE> GetKey() const;

    // Encrypts plaintext with a fresh random 12-byte IV and returns hex(IV || Ciphertext || Tag)
    std::string Encrypt(const std::string& plaintext);

    // Verifies GCM authentication tag and decrypts hex(IV || Ciphertext || Tag)
    std::string Decrypt(const std::string& hexCiphertext);

private:
    std::array<uint8_t, AES_KEY_BYTE_SIZE> m_encryptionKey;
};





// --constructor and key accessor implementations-- //

Encryption::Encryption() : m_encryptionKey{}
{
    CryptoBytes random_bytes;
    std::size_t i = 0;

    // Fill 32-byte key from OS cryptographic random source
    if (CryptoCNG::random_bytes(random_bytes, AES_KEY_BYTE_SIZE))
    {
        for (i = 0; i < m_encryptionKey.size(); ++i)
        {
            m_encryptionKey[i] = random_bytes[i];
        }
    }
}

Encryption::Encryption(const std::array<uint8_t, AES_KEY_BYTE_SIZE>& sharedKey) : m_encryptionKey(sharedKey)
{
    // Use provided 256-bit key directly
}

std::array<uint8_t, AES_KEY_BYTE_SIZE> Encryption::GetKey() const
{
    return m_encryptionKey;
}





// --AES-256-GCM encrypt and decrypt implementations-- //

std::string Encryption::Encrypt(const std::string& plaintext)
{
    CryptoBytes iv_bytes;
    GcmIv iv{};
    GcmBytes plain_bytes;
    GcmBytes empty_aad;
    GcmBytes cipher_bytes;
    GcmTag tag{};
    CryptoBytes packet;
    Aes256Gcm gcm(m_encryptionKey);
    std::size_t i = 0;

    // 1. Generate a fresh random 12-byte IV per message
    if (!CryptoCNG::random_bytes(iv_bytes, GCM_IV_SIZE))
    {
        Logger::get().log(LogLevel::ERR, "Encryption failed: could not generate GCM IV.");
        return "";
    }

    for (i = 0; i < GCM_IV_SIZE; ++i)
    {
        iv[i] = iv_bytes[i];
    }

    // 2. Copy plaintext string bytes into byte vector
    plain_bytes.resize(plaintext.size());
    for (i = 0; i < plaintext.size(); ++i)
    {
        plain_bytes[i] = static_cast<uint8_t>(plaintext[i]);
    }

    // 3. Encrypt and compute 16-byte authentication tag
    if (!gcm.encrypt(iv, plain_bytes, empty_aad, cipher_bytes, tag))
    {
        Logger::get().log(LogLevel::ERR, "Encryption failed: AES-256-GCM error.");
        return "";
    }

    // 4. Pack IV (12B) || Ciphertext || Tag (16B) and encode as hex
    packet.reserve(GCM_IV_SIZE + cipher_bytes.size() + GCM_TAG_SIZE);
    for (i = 0; i < GCM_IV_SIZE; ++i)
    {
        packet.push_back(iv[i]);
    }

    for (i = 0; i < cipher_bytes.size(); ++i)
    {
        packet.push_back(cipher_bytes[i]);
    }

    for (i = 0; i < GCM_TAG_SIZE; ++i)
    {
        packet.push_back(tag[i]);
    }

    return CryptoCNG::bytes_to_hex(packet);
}

std::string Encryption::Decrypt(const std::string& hexCiphertext)
{
    CryptoBytes packet;
    GcmIv iv{};
    GcmBytes cipher_bytes;
    GcmBytes empty_aad;
    GcmBytes plain_bytes;
    GcmTag tag{};
    Aes256Gcm gcm(m_encryptionKey);
    std::size_t cipher_len = 0;
    std::size_t i = 0;
    std::string plaintext = "";

    // 1. Decode hexadecimal ciphertext packet back to raw bytes
    if (!CryptoCNG::hex_to_bytes(hexCiphertext, packet))
    {
        Logger::get().log(LogLevel::ERR, "Decryption failed: invalid ciphertext hex encoding.");
        return "";
    }

    // 2. Require at least IV (12B) + Tag (16B)
    if (packet.size() < (GCM_IV_SIZE + GCM_TAG_SIZE))
    {
        Logger::get().log(LogLevel::ERR, "Decryption failed: ciphertext packet too short.");
        return "";
    }

    // 3. Extract IV, ciphertext body, and 16-byte authentication tag
    for (i = 0; i < GCM_IV_SIZE; ++i)
    {
        iv[i] = packet[i];
    }

    cipher_len = packet.size() - GCM_IV_SIZE - GCM_TAG_SIZE;
    cipher_bytes.resize(cipher_len);
    for (i = 0; i < cipher_len; ++i)
    {
        cipher_bytes[i] = packet[GCM_IV_SIZE + i];
    }

    for (i = 0; i < GCM_TAG_SIZE; ++i)
    {
        tag[i] = packet[GCM_IV_SIZE + cipher_len + i];
    }

    // 4. Verify authentication tag and decrypt
    if (!gcm.decrypt(iv, cipher_bytes, empty_aad, tag, plain_bytes))
    {
        Logger::get().log(LogLevel::ERR, "Decryption failed: AES-256-GCM authentication tag mismatch!");
        return "";
    }

    // 5. Convert decrypted bytes back into std::string
    plaintext.reserve(plain_bytes.size());
    for (i = 0; i < plain_bytes.size(); ++i)
    {
        plaintext.push_back(static_cast<char>(plain_bytes[i]));
    }

    return plaintext;
}