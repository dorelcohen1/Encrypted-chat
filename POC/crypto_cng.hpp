#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <bcrypt.h>
#include <vector>
#include <string>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include "hard_numbers.hpp"
#include "logger.hpp"

#pragma comment(lib, "bcrypt.lib")

// Raw byte buffer type used across cryptographic operations
using CryptoBytes = std::vector<uint8_t>;

// Windows CNG wrapper providing CSPRNG, SHA-256, ECDSA P-256, and ECDH P-256
class CryptoCNG
{
public:
    // Fills a buffer with cryptographically secure OS random bytes
    static bool random_bytes(CryptoBytes& out_buffer, std::size_t byte_count);

    // Computes a 32-byte SHA-256 digest over input bytes
    static bool sha256(const CryptoBytes& input, CryptoBytes& out_digest);

    // Generates a permanent (per-run) ECDSA P-256 identity key pair
    static bool generate_identity_keypair(CryptoBytes& out_pub, CryptoBytes& out_priv);

    // Signs raw data with an ECDSA P-256 private key (64-byte signature)
    static bool sign_data(const CryptoBytes& priv_key, const CryptoBytes& data, CryptoBytes& out_signature);

    // Verifies an ECDSA P-256 signature using the peer's public key
    static bool verify_signature(const CryptoBytes& pub_key, const CryptoBytes& data, const CryptoBytes& signature);

    // Generates a temporary per-conversation ECDH P-256 key pair
    static bool generate_ephemeral_keypair(CryptoBytes& out_pub, CryptoBytes& out_priv);

    // Computes a 32-byte shared secret from our ECDH private key and peer's public key
    static bool compute_ecdh_secret(const CryptoBytes& my_priv, const CryptoBytes& peer_pub, CryptoBytes& out_secret);

    // Derives a 32-byte key by hashing raw secret + transcript + domain label
    static bool derive_key(const CryptoBytes& secret, const CryptoBytes& transcript, const std::string& label, CryptoBytes& out_key);

    // Encodes raw bytes as lowercase hexadecimal text
    static std::string bytes_to_hex(const CryptoBytes& bytes);

    // Decodes hexadecimal text back into raw bytes
    static bool hex_to_bytes(const std::string& hex, CryptoBytes& out_bytes);

    // Verifies CSPRNG, SHA-256 (NIST), ECDSA P-256 signing, and ECDH P-256 agreement
    static bool run_self_test();

private:
    // Shared ECC key pair generator for both ECDSA P-256 and ECDH P-256
    static bool generate_ecc_keypair(LPCWSTR alg_id, CryptoBytes& out_pub, CryptoBytes& out_priv);

    // Exports an ECC public or private key payload with the BLOB header stripped
    static bool export_ecc_blob(BCRYPT_KEY_HANDLE key_handle, LPCWSTR blob_type, std::size_t expected_raw_size, CryptoBytes& out_bytes);

    // Imports raw ECC bytes by prepending the matching BCRYPT_ECCKEY_BLOB header
    static bool import_ecc_blob(BCRYPT_ALG_HANDLE alg_handle, LPCWSTR blob_type, ULONG magic, const CryptoBytes& raw_bytes, BCRYPT_KEY_HANDLE& out_key);
};

// --randomness and hashing implementations-- //

bool CryptoCNG::random_bytes(CryptoBytes& out_buffer, std::size_t byte_count)
{
    NTSTATUS status = 0;

    // Allocate exact output buffer size
    out_buffer.assign(byte_count, 0);
    if (byte_count == 0)
    {
        return true;
    }

    // Pull random bytes from the Windows system-preferred CSPRNG
    status = BCryptGenRandom(nullptr, out_buffer.data(), static_cast<ULONG>(out_buffer.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status))
    {
        Logger::get().log(LogLevel::ERR, "BCryptGenRandom failed.");
        out_buffer.clear();
        return false;
    }

    return true;
}

bool CryptoCNG::sha256(const CryptoBytes& input, CryptoBytes& out_digest)
{
    BCRYPT_ALG_HANDLE alg_handle = nullptr;
    BCRYPT_HASH_HANDLE hash_handle = nullptr;
    NTSTATUS status = 0;
    DWORD obj_len = 0;
    DWORD hash_len = 0;
    DWORD cb_data = 0;
    CryptoBytes hash_obj;
    bool ok = false;

    // Open SHA-256 algorithm provider
    status = BCryptOpenAlgorithmProvider(&alg_handle, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptGetProperty(alg_handle, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&obj_len), sizeof(DWORD), &cb_data, 0);
    }

    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptGetProperty(alg_handle, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hash_len), sizeof(DWORD), &cb_data, 0);
    }

    if (BCRYPT_SUCCESS(status))
    {
        // Allocate hash state object and output digest buffer
        hash_obj.assign(obj_len, 0);
        out_digest.assign(hash_len, 0);
        status = BCryptCreateHash(alg_handle, &hash_handle, hash_obj.data(), obj_len, nullptr, 0, 0);
    }

    if (BCRYPT_SUCCESS(status) && !input.empty())
    {
        status = BCryptHashData(hash_handle, const_cast<PUCHAR>(input.data()), static_cast<ULONG>(input.size()), 0);
    }

    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptFinishHash(hash_handle, out_digest.data(), hash_len, 0);
        if (BCRYPT_SUCCESS(status))
        {
            ok = true;
        }
    }

    // Release CNG handles regardless of outcome
    if (hash_handle != nullptr)
    {
        BCryptDestroyHash(hash_handle);
    }

    if (alg_handle != nullptr)
    {
        BCryptCloseAlgorithmProvider(alg_handle, 0);
    }

    if (!ok)
    {
        out_digest.clear();
    }

    return ok;
}

// --identity and ephemeral key pair implementations-- //

bool CryptoCNG::generate_identity_keypair(CryptoBytes& out_pub, CryptoBytes& out_priv)
{
    return generate_ecc_keypair(BCRYPT_ECDSA_P256_ALGORITHM, out_pub, out_priv);
}

bool CryptoCNG::generate_ephemeral_keypair(CryptoBytes& out_pub, CryptoBytes& out_priv)
{
    return generate_ecc_keypair(BCRYPT_ECDH_P256_ALGORITHM, out_pub, out_priv);
}

bool CryptoCNG::sign_data(const CryptoBytes& priv_key, const CryptoBytes& data, CryptoBytes& out_signature)
{
    BCRYPT_ALG_HANDLE alg_handle = nullptr;
    BCRYPT_KEY_HANDLE key_handle = nullptr;
    CryptoBytes digest;
    NTSTATUS status = 0;
    ULONG sig_len = 0;
    bool ok = false;

    // Validate private key size and hash the payload first
    if (priv_key.size() != P256_PRIVATE_KEY_SIZE)
    {
        return false;
    }

    if (!sha256(data, digest))
    {
        return false;
    }

    // Open ECDSA P-256 provider and import our private key
    status = BCryptOpenAlgorithmProvider(&alg_handle, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (BCRYPT_SUCCESS(status))
    {
        if (import_ecc_blob(alg_handle, BCRYPT_ECCPRIVATE_BLOB, BCRYPT_ECDSA_PRIVATE_P256_MAGIC, priv_key, key_handle))
        {
            // Query exact signature size and generate the ECDSA signature
            status = BCryptSignHash(key_handle, nullptr, digest.data(), static_cast<ULONG>(digest.size()), nullptr, 0, &sig_len, 0);
            if (BCRYPT_SUCCESS(status) && sig_len == ECDSA_P256_SIGNATURE_SIZE)
            {
                out_signature.assign(sig_len, 0);
                status = BCryptSignHash(key_handle, nullptr, digest.data(), static_cast<ULONG>(digest.size()), out_signature.data(), sig_len, &sig_len, 0);
                if (BCRYPT_SUCCESS(status))
                {
                    ok = true;
                }
            }
        }
    }

    // Release CNG handles
    if (key_handle != nullptr)
    {
        BCryptDestroyKey(key_handle);
    }

    if (alg_handle != nullptr)
    {
        BCryptCloseAlgorithmProvider(alg_handle, 0);
    }

    if (!ok)
    {
        out_signature.clear();
    }

    return ok;
}

bool CryptoCNG::verify_signature(const CryptoBytes& pub_key, const CryptoBytes& data, const CryptoBytes& signature)
{
    BCRYPT_ALG_HANDLE alg_handle = nullptr;
    BCRYPT_KEY_HANDLE key_handle = nullptr;
    CryptoBytes digest;
    NTSTATUS status = 0;
    bool is_valid = false;

    // Check expected P-256 public key and signature lengths
    if (pub_key.size() != P256_PUBLIC_KEY_SIZE || signature.size() != ECDSA_P256_SIGNATURE_SIZE)
    {
        return false;
    }

    if (!sha256(data, digest))
    {
        return false;
    }

    // Open ECDSA P-256 provider and import peer's public key
    status = BCryptOpenAlgorithmProvider(&alg_handle, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (BCRYPT_SUCCESS(status))
    {
        if (import_ecc_blob(alg_handle, BCRYPT_ECCPUBLIC_BLOB, BCRYPT_ECDSA_PUBLIC_P256_MAGIC, pub_key, key_handle))
        {
            // Verify signature matches SHA-256 digest of the data
            status = BCryptVerifySignature(key_handle, nullptr, digest.data(), static_cast<ULONG>(digest.size()), const_cast<PUCHAR>(signature.data()), static_cast<ULONG>(signature.size()), 0);
            if (BCRYPT_SUCCESS(status))
            {
                is_valid = true;
            }
        }
    }

    // Release CNG handles
    if (key_handle != nullptr)
    {
        BCryptDestroyKey(key_handle);
    }

    if (alg_handle != nullptr)
    {
        BCryptCloseAlgorithmProvider(alg_handle, 0);
    }

    return is_valid;
}

bool CryptoCNG::compute_ecdh_secret(const CryptoBytes& my_priv, const CryptoBytes& peer_pub, CryptoBytes& out_secret)
{
    BCRYPT_ALG_HANDLE alg_handle = nullptr;
    BCRYPT_KEY_HANDLE priv_handle = nullptr;
    BCRYPT_KEY_HANDLE pub_handle = nullptr;
    BCRYPT_SECRET_HANDLE secret_handle = nullptr;
    NTSTATUS status = 0;
    wchar_t hash_alg_name[] = BCRYPT_SHA256_ALGORITHM;
    BCryptBuffer kdf_buffer = {};
    BCryptBufferDesc kdf_params = {};
    ULONG derived_len = 0;
    bool ok = false;

    // Validate both ECDH P-256 key lengths
    if (my_priv.size() != P256_PRIVATE_KEY_SIZE || peer_pub.size() != P256_PUBLIC_KEY_SIZE)
    {
        return false;
    }

    status = BCryptOpenAlgorithmProvider(&alg_handle, BCRYPT_ECDH_P256_ALGORITHM, nullptr, 0);
    if (BCRYPT_SUCCESS(status))
    {
        if (import_ecc_blob(alg_handle, BCRYPT_ECCPRIVATE_BLOB, BCRYPT_ECDH_PRIVATE_P256_MAGIC, my_priv, priv_handle) &&
            import_ecc_blob(alg_handle, BCRYPT_ECCPUBLIC_BLOB, BCRYPT_ECDH_PUBLIC_P256_MAGIC, peer_pub, pub_handle))
        {
            // Perform Diffie-Hellman key agreement
            status = BCryptSecretAgreement(priv_handle, pub_handle, &secret_handle, 0);
            if (BCRYPT_SUCCESS(status))
            {
                // Derive 32 bytes from shared secret using SHA-256 KDF
                kdf_buffer.BufferType = KDF_HASH_ALGORITHM;
                kdf_buffer.cbBuffer = sizeof(hash_alg_name);
                kdf_buffer.pvBuffer = hash_alg_name;

                kdf_params.ulVersion = BCRYPTBUFFER_VERSION;
                kdf_params.cBuffers = KDF_PARAM_BUFFER_COUNT;
                kdf_params.pBuffers = &kdf_buffer;

                status = BCryptDeriveKey(secret_handle, BCRYPT_KDF_HASH, &kdf_params, nullptr, 0, &derived_len, 0);
                if (BCRYPT_SUCCESS(status) && derived_len == SHA256_DIGEST_SIZE)
                {
                    out_secret.assign(derived_len, 0);
                    status = BCryptDeriveKey(secret_handle, BCRYPT_KDF_HASH, &kdf_params, out_secret.data(), derived_len, &derived_len, 0);
                    if (BCRYPT_SUCCESS(status))
                    {
                        ok = true;
                    }
                }
            }
        }
    }

    // Release secret, key, and provider handles
    if (secret_handle != nullptr)
    {
        BCryptDestroySecret(secret_handle);
    }

    if (pub_handle != nullptr)
    {
        BCryptDestroyKey(pub_handle);
    }

    if (priv_handle != nullptr)
    {
        BCryptDestroyKey(priv_handle);
    }

    if (alg_handle != nullptr)
    {
        BCryptCloseAlgorithmProvider(alg_handle, 0);
    }

    if (!ok)
    {
        out_secret.clear();
    }

    return ok;
}

bool CryptoCNG::derive_key(const CryptoBytes& secret, const CryptoBytes& transcript, const std::string& label, CryptoBytes& out_key)
{
    CryptoBytes combined;
    std::size_t i = 0;

    // Concatenate shared secret, handshake transcript, and domain label
    combined.reserve(secret.size() + transcript.size() + label.size());
    for (i = 0; i < secret.size(); ++i)
    {
        combined.push_back(secret[i]);
    }

    for (i = 0; i < transcript.size(); ++i)
    {
        combined.push_back(transcript[i]);
    }

    for (i = 0; i < label.size(); ++i)
    {
        combined.push_back(static_cast<uint8_t>(label[i]));
    }

    // Hash everything together to produce an independent 32-byte key
    return sha256(combined, out_key);
}

// --hex conversion helpers-- //

std::string CryptoCNG::bytes_to_hex(const CryptoBytes& bytes)
{
    std::ostringstream hex_stream;
    std::size_t i = 0;

    // Convert each byte to a fixed 2-character lowercase hex value
    for (i = 0; i < bytes.size(); ++i)
    {
        hex_stream << std::hex << std::setw(HEX_BYTE_WIDTH) << std::setfill('0') << static_cast<int>(bytes[i]);
    }

    return hex_stream.str();
}

bool CryptoCNG::hex_to_bytes(const std::string& hex, CryptoBytes& out_bytes)
{
    std::size_t i = 0;
    std::string byte_str = "";
    char* end_ptr = nullptr;
    long parsed_val = 0;

    // Hex string must have an even number of characters
    if (hex.empty() || (hex.length() % HEX_BYTE_WIDTH) != 0)
    {
        return false;
    }

    out_bytes.clear();
    out_bytes.reserve(hex.length() / HEX_BYTE_WIDTH);

    // Parse every 2 hex characters into a single byte
    for (i = 0; i < hex.length(); i += HEX_BYTE_WIDTH)
    {
        byte_str = hex.substr(i, HEX_BYTE_WIDTH);
        end_ptr = nullptr;
        parsed_val = std::strtol(byte_str.c_str(), &end_ptr, HEX_RADIX);

        if (end_ptr == nullptr || *end_ptr != '\0')
        {
            out_bytes.clear();
            return false;
        }

        out_bytes.push_back(static_cast<uint8_t>(parsed_val));
    }

    return true;
}

// --internal CNG blob helpers-- //

bool CryptoCNG::generate_ecc_keypair(LPCWSTR alg_id, CryptoBytes& out_pub, CryptoBytes& out_priv)
{
    BCRYPT_ALG_HANDLE alg_handle = nullptr;
    BCRYPT_KEY_HANDLE key_handle = nullptr;
    NTSTATUS status = 0;
    bool ok = false;

    // Open ECC provider and generate + finalize a 256-bit key pair
    status = BCryptOpenAlgorithmProvider(&alg_handle, alg_id, nullptr, 0);
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptGenerateKeyPair(alg_handle, &key_handle, P256_KEY_BITS, 0);
        if (BCRYPT_SUCCESS(status))
        {
            status = BCryptFinalizeKeyPair(key_handle, 0);
            if (BCRYPT_SUCCESS(status))
            {
                // Export raw public (64B) and private (96B) coordinate payloads
                if (export_ecc_blob(key_handle, BCRYPT_ECCPUBLIC_BLOB, P256_PUBLIC_KEY_SIZE, out_pub) &&
                    export_ecc_blob(key_handle, BCRYPT_ECCPRIVATE_BLOB, P256_PRIVATE_KEY_SIZE, out_priv))
                {
                    ok = true;
                }
            }
        }
    }

    if (key_handle != nullptr)
    {
        BCryptDestroyKey(key_handle);
    }

    if (alg_handle != nullptr)
    {
        BCryptCloseAlgorithmProvider(alg_handle, 0);
    }

    if (!ok)
    {
        out_pub.clear();
        out_priv.clear();
    }

    return ok;
}

bool CryptoCNG::export_ecc_blob(BCRYPT_KEY_HANDLE key_handle, LPCWSTR blob_type, std::size_t expected_raw_size, CryptoBytes& out_bytes)
{
    ULONG blob_size = 0;
    NTSTATUS status = 0;
    CryptoBytes blob;
    std::size_t header_size = sizeof(BCRYPT_ECCKEY_BLOB);
    std::size_t i = 0;

    // Query required BLOB size first
    status = BCryptExportKey(key_handle, nullptr, blob_type, nullptr, 0, &blob_size, 0);
    if (!BCRYPT_SUCCESS(status) || blob_size < (header_size + expected_raw_size))
    {
        return false;
    }

    // Export full BLOB and copy raw key coordinates without header
    blob.assign(blob_size, 0);
    status = BCryptExportKey(key_handle, nullptr, blob_type, blob.data(), blob_size, &blob_size, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return false;
    }

    out_bytes.assign(expected_raw_size, 0);
    for (i = 0; i < expected_raw_size; ++i)
    {
        out_bytes[i] = blob[header_size + i];
    }

    return true;
}

bool CryptoCNG::import_ecc_blob(BCRYPT_ALG_HANDLE alg_handle, LPCWSTR blob_type, ULONG magic, const CryptoBytes& raw_bytes, BCRYPT_KEY_HANDLE& out_key)
{
    CryptoBytes blob;
    BCRYPT_ECCKEY_BLOB header = {};
    std::size_t header_size = sizeof(BCRYPT_ECCKEY_BLOB);
    std::size_t i = 0;
    NTSTATUS status = 0;

    // Build BCRYPT_ECCKEY_BLOB header followed by raw coordinate bytes
    header.dwMagic = magic;
    header.cbKey = static_cast<ULONG>(P256_COORD_SIZE);

    blob.assign(header_size + raw_bytes.size(), 0);
    std::memcpy(blob.data(), &header, header_size);

    for (i = 0; i < raw_bytes.size(); ++i)
    {
        blob[header_size + i] = raw_bytes[i];
    }

    status = BCryptImportKeyPair(alg_handle, nullptr, blob_type, &out_key, blob.data(), static_cast<ULONG>(blob.size()), 0);
    return BCRYPT_SUCCESS(status);
}

// --startup self-test for Windows CNG primitives-- //

bool CryptoCNG::run_self_test()
{
    // Official NIST FIPS 180-4 SHA-256 test vector for "abc"
    const CryptoBytes sha_input = { 'a', 'b', 'c' };
    const CryptoBytes sha_expected =
    {
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA,
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23,
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C,
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD
    };

    const CryptoBytes sample_msg = { 'p', '2', 'p', '-', 's', 'e', 'l', 'f', '-', 't', 'e', 's', 't' };
    CryptoBytes sha_digest;
    CryptoBytes rng_a;
    CryptoBytes rng_b;
    CryptoBytes id_pub;
    CryptoBytes id_priv;
    CryptoBytes sig;
    CryptoBytes eph_a_pub;
    CryptoBytes eph_a_priv;
    CryptoBytes eph_b_pub;
    CryptoBytes eph_b_priv;
    CryptoBytes secret_ab;
    CryptoBytes secret_ba;

    // 1. Verify SHA-256 matches official NIST vector
    if (!sha256(sha_input, sha_digest) || sha_digest != sha_expected)
    {
        return false;
    }

    // 2. Verify CSPRNG produces distinct 256-bit buffers
    if (!random_bytes(rng_a, AES_KEY_BYTE_SIZE) ||
        !random_bytes(rng_b, AES_KEY_BYTE_SIZE) ||
        rng_a == rng_b)
    {
        return false;
    }

    // 3. Verify ECDSA P-256 key generation, signing, verification, and tamper rejection
    if (!generate_identity_keypair(id_pub, id_priv) ||
        !sign_data(id_priv, sample_msg, sig) ||
        !verify_signature(id_pub, sample_msg, sig))
    {
        return false;
    }

    sig[0] = static_cast<uint8_t>(sig[0] ^ GCM_TAMPER_TEST_FLIP);
    if (verify_signature(id_pub, sample_msg, sig))
    {
        return false;
    }

    // 4. Verify ECDH P-256 key agreement produces identical 32-byte secrets on both sides
    if (!generate_ephemeral_keypair(eph_a_pub, eph_a_priv) ||
        !generate_ephemeral_keypair(eph_b_pub, eph_b_priv) ||
        !compute_ecdh_secret(eph_a_priv, eph_b_pub, secret_ab) ||
        !compute_ecdh_secret(eph_b_priv, eph_a_pub, secret_ba) ||
        secret_ab.size() != SHA256_DIGEST_SIZE ||
        secret_ab != secret_ba)
    {
        return false;
    }

    return true;
}

