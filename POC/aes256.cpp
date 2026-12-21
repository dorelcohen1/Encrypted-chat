#include "aes256.hpp"

// --constructor implementation-- //

Aes256::Aes256(const AesKey& key) : m_sbox{}, m_invSbox{}, m_roundKeys{}
{
    // Generate S-Boxes mathematically and expand key into 240 bytes
    init_sboxes();
    expand_key(key);
}

// --2.1 GF(2^8) arithmetic and block XOR helpers-- //

void Aes256::xor_block(const uint8_t* a, const uint8_t* b, uint8_t* out)
{
    std::size_t i = 0;

    // -XOR each of the 16 bytes independently
    for (i = 0; i < AES_BLOCK_SIZE; ++i)
    {
        out[i] = static_cast<uint8_t>(a[i] ^ b[i]);
    }
}

uint8_t Aes256::gf_xtime(uint8_t x)
{
    uint8_t shifted = 0;

    // Shift left by 1 in GF(2^8) and reduce by 0x1B if bit 7 was set
    shifted = static_cast<uint8_t>(x << 1);
    if ((x & AES_GF_HIGH_BIT) != 0)
    {
        shifted = static_cast<uint8_t>(shifted ^ AES_GF_REDUCTION);
    }

    return shifted;
}

uint8_t Aes256::gf_mul(uint8_t a, uint8_t b)
{
    uint8_t result = 0;
    std::size_t bit_index = 0;

    // Russian peasant multiplication across all 8 bits
    for (bit_index = 0; bit_index < BITS_PER_BYTE; ++bit_index)
    {
        if ((b & 1) != 0)
        {
            result = static_cast<uint8_t>(result ^ a);
        }

        a = gf_xtime(a);
        b = static_cast<uint8_t>(b >> 1);
    }

    return result;
}

uint8_t Aes256::gf_inv(uint8_t a)
{
    uint8_t result = 1;
    uint8_t base = a;
    uint8_t exponent = AES_GF_INV_POWER;
    std::size_t bit_index = 0;

    // Zero has no multiplicative inverse; AES defines inv(0) = 0
    if (a == 0)
    {
        return 0;
    }

    // Compute a^254 via square-and-multiply in GF(2^8)
    for (bit_index = 0; bit_index < BITS_PER_BYTE; ++bit_index)
    {
        if ((exponent & 1) != 0)
        {
            result = gf_mul(result, base);
        }

        base = gf_mul(base, base);
        exponent = static_cast<uint8_t>(exponent >> 1);
    }

    return result;
}

uint8_t Aes256::rotl8(uint8_t value, uint8_t shift)
{
    return static_cast<uint8_t>((value << shift) | (value >> (BITS_PER_BYTE - shift)));
}

// --2.2 S-Box and Inverse S-Box generation-- //

void Aes256::init_sboxes()
{
    std::size_t i = 0;
    uint8_t inv = 0;
    uint8_t transformed = 0;

    // Compute each S-Box byte via GF(2^8) inverse + Rijndael affine transform
    for (i = 0; i < AES_SBOX_SIZE; ++i)
    {
        inv = gf_inv(static_cast<uint8_t>(i));
        transformed = static_cast<uint8_t>(
            inv ^
            rotl8(inv, AES_AFFINE_SHIFT_1) ^
            rotl8(inv, AES_AFFINE_SHIFT_2) ^
            rotl8(inv, AES_AFFINE_SHIFT_3) ^
            rotl8(inv, AES_AFFINE_SHIFT_4) ^
            AES_AFFINE_CONST
            );

        m_sbox[i] = transformed;
        m_invSbox[transformed] = static_cast<uint8_t>(i);
    }
}

// --2.3 AES-256 240-byte key schedule-- //

void Aes256::expand_key(const AesKey& key)
{
    std::size_t bytes_generated = 0;
    std::size_t j = 0;
    uint8_t rcon = AES_RCON_INITIAL;
    uint8_t rotated = 0;
    std::array<uint8_t, AES_WORD_SIZE> temp{};

    // Copy original 32-byte key into the start of the 240-byte schedule
    for (bytes_generated = 0; bytes_generated < AES_KEY_BYTE_SIZE; ++bytes_generated)
    {
        m_roundKeys[bytes_generated] = key[bytes_generated];
    }

    // Expand remaining words up to 240 bytes (15 round keys)
    while (bytes_generated < AES_EXPANDED_KEY_SIZE)
    {
        for (j = 0; j < AES_WORD_SIZE; ++j)
        {
            temp[j] = m_roundKeys[(bytes_generated - AES_WORD_SIZE) + j];
        }

        // Every 32 bytes (8 words): apply RotWord, SubWord, and Rcon
        if ((bytes_generated % AES_KEY_BYTE_SIZE) == 0)
        {
            rotated = temp[AES_COL_ROW_0];
            temp[AES_COL_ROW_0] = m_sbox[temp[AES_COL_ROW_1]];
            temp[AES_COL_ROW_1] = m_sbox[temp[AES_COL_ROW_2]];
            temp[AES_COL_ROW_2] = m_sbox[temp[AES_COL_ROW_3]];
            temp[AES_COL_ROW_3] = m_sbox[rotated];

            temp[AES_COL_ROW_0] = static_cast<uint8_t>(temp[AES_COL_ROW_0] ^ rcon);
            rcon = gf_xtime(rcon);
        }
        else if ((bytes_generated % AES_KEY_BYTE_SIZE) == AES_HALF_KEY_SIZE)
        {
            // AES-256 extra rule at word i mod 8 == 4: apply SubWord only
            for (j = 0; j < AES_WORD_SIZE; ++j)
            {
                temp[j] = m_sbox[temp[j]];
            }
        }

        // XOR with word 32 bytes earlier to produce the next 4-byte word
        for (j = 0; j < AES_WORD_SIZE; ++j)
        {
            m_roundKeys[bytes_generated + j] = static_cast<uint8_t>(m_roundKeys[(bytes_generated - AES_KEY_BYTE_SIZE) + j] ^ temp[j]);
        }

        bytes_generated += AES_WORD_SIZE;
    }
}

// --2.4 round layer and single-round helpers-- //

void Aes256::add_round_key(AesBlock& state, std::size_t round) const
{
    const uint8_t* round_key_ptr = nullptr;

    // Point to the 16-byte slice for the current round and XOR with state
    round_key_ptr = &m_roundKeys[round * AES_BLOCK_SIZE];
    xor_block(state.data(), round_key_ptr, state.data());
}

void Aes256::sub_bytes(AesBlock& state) const
{
    std::size_t i = 0;

    for (i = 0; i < AES_BLOCK_SIZE; ++i)
    {
        state[i] = m_sbox[state[i]];
    }
}

void Aes256::inv_sub_bytes(AesBlock& state) const
{
    std::size_t i = 0;

    for (i = 0; i < AES_BLOCK_SIZE; ++i)
    {
        state[i] = m_invSbox[state[i]];
    }
}

void Aes256::shift_rows(AesBlock& state) const
{
    std::size_t row = 0;
    std::size_t col = 0;
    std::array<uint8_t, AES_COL_STRIDE> shifted_row{};

    // Shift row r cyclically left by r positions (row 0 does not shift)
    for (row = 1; row < AES_COL_STRIDE; ++row)
    {
        for (col = 0; col < AES_COL_STRIDE; ++col)
        {
            shifted_row[col] = state[row + (AES_COL_STRIDE * ((col + row) % AES_COL_STRIDE))];
        }

        for (col = 0; col < AES_COL_STRIDE; ++col)
        {
            state[row + (AES_COL_STRIDE * col)] = shifted_row[col];
        }
    }
}

void Aes256::inv_shift_rows(AesBlock& state) const
{
    std::size_t row = 0;
    std::size_t col = 0;
    std::array<uint8_t, AES_COL_STRIDE> shifted_row{};

    // Shift row r cyclically right by r positions (row 0 does not shift)
    for (row = 1; row < AES_COL_STRIDE; ++row)
    {
        for (col = 0; col < AES_COL_STRIDE; ++col)
        {
            shifted_row[col] = state[row + (AES_COL_STRIDE * ((col + AES_COL_STRIDE - row) % AES_COL_STRIDE))];
        }

        for (col = 0; col < AES_COL_STRIDE; ++col)
        {
            state[row + (AES_COL_STRIDE * col)] = shifted_row[col];
        }
    }
}

void Aes256::mix_columns(AesBlock& state) const
{
    std::size_t col = 0;
    std::size_t base = 0;
    uint8_t s0 = 0;
    uint8_t s1 = 0;
    uint8_t s2 = 0;
    uint8_t s3 = 0;

    // Multiply each 4-byte column by the standard MixColumns matrix in GF(2^8)
    for (col = 0; col < AES_COL_STRIDE; ++col)
    {
        base = col * AES_COL_STRIDE;
        s0 = state[base + AES_COL_ROW_0];
        s1 = state[base + AES_COL_ROW_1];
        s2 = state[base + AES_COL_ROW_2];
        s3 = state[base + AES_COL_ROW_3];

        state[base + AES_COL_ROW_0] = static_cast<uint8_t>(gf_mul(s0, AES_MC_MUL_2) ^ gf_mul(s1, AES_MC_MUL_3) ^ s2 ^ s3);
        state[base + AES_COL_ROW_1] = static_cast<uint8_t>(s0 ^ gf_mul(s1, AES_MC_MUL_2) ^ gf_mul(s2, AES_MC_MUL_3) ^ s3);
        state[base + AES_COL_ROW_2] = static_cast<uint8_t>(s0 ^ s1 ^ gf_mul(s2, AES_MC_MUL_2) ^ gf_mul(s3, AES_MC_MUL_3));
        state[base + AES_COL_ROW_3] = static_cast<uint8_t>(gf_mul(s0, AES_MC_MUL_3) ^ s1 ^ s2 ^ gf_mul(s3, AES_MC_MUL_2));
    }
}

void Aes256::inv_mix_columns(AesBlock& state) const
{
    std::size_t col = 0;
    std::size_t base = 0;
    uint8_t s0 = 0;
    uint8_t s1 = 0;
    uint8_t s2 = 0;
    uint8_t s3 = 0;

    // Multiply each 4-byte column by the InvMixColumns matrix in GF(2^8)
    for (col = 0; col < AES_COL_STRIDE; ++col)
    {
        base = col * AES_COL_STRIDE;
        s0 = state[base + AES_COL_ROW_0];
        s1 = state[base + AES_COL_ROW_1];
        s2 = state[base + AES_COL_ROW_2];
        s3 = state[base + AES_COL_ROW_3];

        state[base + AES_COL_ROW_0] = static_cast<uint8_t>(gf_mul(s0, AES_INV_MC_MUL_14) ^ gf_mul(s1, AES_INV_MC_MUL_11) ^ gf_mul(s2, AES_INV_MC_MUL_13) ^ gf_mul(s3, AES_INV_MC_MUL_9));
        state[base + AES_COL_ROW_1] = static_cast<uint8_t>(gf_mul(s0, AES_INV_MC_MUL_9) ^ gf_mul(s1, AES_INV_MC_MUL_14) ^ gf_mul(s2, AES_INV_MC_MUL_11) ^ gf_mul(s3, AES_INV_MC_MUL_13));
        state[base + AES_COL_ROW_2] = static_cast<uint8_t>(gf_mul(s0, AES_INV_MC_MUL_13) ^ gf_mul(s1, AES_INV_MC_MUL_9) ^ gf_mul(s2, AES_INV_MC_MUL_14) ^ gf_mul(s3, AES_INV_MC_MUL_11));
        state[base + AES_COL_ROW_3] = static_cast<uint8_t>(gf_mul(s0, AES_INV_MC_MUL_11) ^ gf_mul(s1, AES_INV_MC_MUL_13) ^ gf_mul(s2, AES_INV_MC_MUL_9) ^ gf_mul(s3, AES_INV_MC_MUL_14));
    }
}

void Aes256::aes_round(AesBlock& state, std::size_t round) const
{
    sub_bytes(state);
    shift_rows(state);
    mix_columns(state);
    add_round_key(state, round);
}

void Aes256::aes_inv_round(AesBlock& state, std::size_t round) const
{
    inv_shift_rows(state);
    inv_sub_bytes(state);
    add_round_key(state, round);
    inv_mix_columns(state);
}

// --2.5 full AES-256 block encrypt and decrypt-- //

void Aes256::encrypt_block(const AesBlock& input, AesBlock& output) const
{
    AesBlock state = input;
    std::size_t round = 0;

    // Initial AddRoundKey (Round 0)
    add_round_key(state, 0);

    // Execute standard Rounds 1..13
    for (round = 1; round < AES_NUM_ROUNDS; ++round)
    {
        aes_round(state, round);
    }

    // Final Round 14 (no MixColumns)
    sub_bytes(state);
    shift_rows(state);
    add_round_key(state, AES_NUM_ROUNDS);

    output = state;
}

void Aes256::decrypt_block(const AesBlock& input, AesBlock& output) const
{
    AesBlock state = input;
    std::size_t round = 0;

    // Start from Round 14 key
    add_round_key(state, AES_NUM_ROUNDS);

    // Execute inverse Rounds 13..1
    for (round = AES_NUM_ROUNDS - 1; round >= 1; --round)
    {
        aes_inv_round(state, round);
    }

    // Final inverse Round 0 (no InvMixColumns)
    inv_shift_rows(state);
    inv_sub_bytes(state);
    add_round_key(state, 0);

    output = state;
}

// --NIST FIPS 197 Appendix C.3 verification-- //

bool Aes256::run_fips197_self_test()
{
    // Official NIST FIPS 197 Appendix C.3 AES-256 test vector
    constexpr AesKey nist_key =
    {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
        0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F
    };

    constexpr AesBlock nist_plaintext =
    {
        0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
        0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF
    };

    constexpr AesBlock nist_expected_ciphertext =
    {
        0x8E, 0xA2, 0xB7, 0xCA, 0x51, 0x67, 0x45, 0xBF,
        0xEA, 0xFC, 0x49, 0x90, 0x4B, 0x49, 0x60, 0x89
    };

    Aes256 cipher(nist_key);
    AesBlock ciphertext{};
    AesBlock decrypted{};

    // Encrypt and verify exact match with FIPS 197 output
    cipher.encrypt_block(nist_plaintext, ciphertext);
    if (ciphertext != nist_expected_ciphertext)
    {
        return false;
    }

    // Decrypt back and verify exact match with original plaintext
    cipher.decrypt_block(ciphertext, decrypted);
    if (decrypted != nist_plaintext)
    {
        return false;
    }

    return true;
}