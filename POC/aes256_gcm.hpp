#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include <cstddef>
#include "aes256.hpp"
#include "hard_numbers.hpp"

// Fixed-size types for standard 96-bit IV and 128-bit authentication tag
using GcmIv = std::array<uint8_t, GCM_IV_SIZE>;
using GcmTag = std::array<uint8_t, GCM_TAG_SIZE>;
using GcmBytes = std::vector<uint8_t>;

// Standard NIST SP 800-38D AES-256-GCM authenticated encryption
class Aes256Gcm
{
public:
    // Constructs GCM engine from a 32-byte key and precomputes hash subkey H
    explicit Aes256Gcm(const AesKey& key);

    // 2.8: Encrypts plaintext with 12-byte IV + optional AAD, producing ciphertext and 16-byte tag
    bool encrypt(const GcmIv& iv, const GcmBytes& plaintext, const GcmBytes& aad, GcmBytes& out_ciphertext, GcmTag& out_tag) const;

    // 2.8: Verifies 16-byte tag in constant time before decrypting ciphertext into plaintext
    bool decrypt(const GcmIv& iv, const GcmBytes& ciphertext, const GcmBytes& aad, const GcmTag& tag, GcmBytes& out_plaintext) const;

    // Verifies GCM against official NIST SP 800-38D Test Case 15 & Test Case 16
    static bool run_sp800_38d_self_test();

private:
    // 2.6: Builds the 16-byte initial counter block J_0 = IV || 0x00000001
    static void build_j0(const GcmIv& iv, AesBlock& out_j0);

    // 2.6: Increments the rightmost 32 bits of a counter block (big-endian mod 2^32)
    static void inc32(AesBlock& counter_block);

    // 2.6: Runs AES-256 CTR stream encryption/decryption starting at initial_counter
    void ctr_crypt(const AesBlock& initial_counter, const GcmBytes& input, GcmBytes& output) const;

    // 2.7: Multiplies two 128-bit blocks in GF(2^128) per NIST SP 800-38D Algorithm 1
    static void gf128_mul(const AesBlock& x, const AesBlock& y, AesBlock& out_z);

    // 2.7: Feeds arbitrary-length data into GHASH accumulator using zero-padded 16-byte blocks
    void ghash_update_padded(AesBlock& acc, const GcmBytes& data) const;

    // 2.7: Computes full GHASH(H, AAD, ciphertext) including 64-bit bit-length block
    void compute_ghash(const GcmBytes& aad, const GcmBytes& ciphertext, AesBlock& out_ghash) const;

    // Compares two 16-byte tags in constant time to prevent timing leaks
    static bool constant_time_equal(const GcmTag& a, const GcmTag& b);

    Aes256 m_aes;
    AesBlock m_hashSubkey;
};