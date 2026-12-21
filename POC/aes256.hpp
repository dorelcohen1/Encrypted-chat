#pragma once

#include <array>
#include <cstdint>
#include <cstddef>
#include "hard_numbers.hpp"

// Fixed-size types for standard AES-256 keys and 16-byte blocks
using AesKey = std::array<uint8_t, AES_KEY_BYTE_SIZE>;
using AesBlock = std::array<uint8_t, AES_BLOCK_SIZE>;

// Standard NIST FIPS 197 AES-256 block cipher (no unsafe ECB wrapper)
class Aes256
{
public:
    // Constructs cipher and expands the 32-byte key into 240 bytes once
    explicit Aes256(const AesKey& key);

    // 2.5: Encrypts one 16-byte block using 14-round AES-256
    void encrypt_block(const AesBlock& input, AesBlock& output) const;

    // 2.5: Decrypts one 16-byte block using 14-round AES-256
    void decrypt_block(const AesBlock& input, AesBlock& output) const;

    // 2.1: XORs two 16-byte blocks together (out = a ^ b)
    static void xor_block(const uint8_t* a, const uint8_t* b, uint8_t* out);

    // 2.1: Multiplies a byte by x (2) in GF(2^8)
    static uint8_t gf_xtime(uint8_t x);

    // 2.1: Multiplies two bytes in GF(2^8) modulo 0x11B
    static uint8_t gf_mul(uint8_t a, uint8_t b);

    // 2.1: Computes multiplicative inverse in GF(2^8) (0 maps to 0)
    static uint8_t gf_inv(uint8_t a);

    // Verifies encrypt_block and decrypt_block against NIST FIPS 197 Appendix C.3
    static bool run_fips197_self_test();

private:
    // 2.2: Generates standard AES S-Box and Inverse S-Box from GF(2^8) math
    void init_sboxes();

    // 2.3: Expands the 32-byte key into the 240-byte round key schedule
    void expand_key(const AesKey& key);

    // 2.4: Single encryption and decryption round helpers
    void aes_round(AesBlock& state, std::size_t round) const;
    void aes_inv_round(AesBlock& state, std::size_t round) const;

    // Individual AES state transformations
    void add_round_key(AesBlock& state, std::size_t round) const;
    void sub_bytes(AesBlock& state) const;
    void inv_sub_bytes(AesBlock& state) const;
    void shift_rows(AesBlock& state) const;
    void inv_shift_rows(AesBlock& state) const;
    void mix_columns(AesBlock& state) const;
    void inv_mix_columns(AesBlock& state) const;

    // Rotates an 8-bit value left by shift bits
    static uint8_t rotl8(uint8_t value, uint8_t shift);

    std::array<uint8_t, AES_SBOX_SIZE> m_sbox;
    std::array<uint8_t, AES_SBOX_SIZE> m_invSbox;
    std::array<uint8_t, AES_EXPANDED_KEY_SIZE> m_roundKeys;
};