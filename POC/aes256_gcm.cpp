#include "aes256_gcm.hpp"

// --constructor implementation-- //

Aes256Gcm::Aes256Gcm(const AesKey& key) : m_aes(key), m_hashSubkey{}
{
    AesBlock zero_block{};

    // Compute GCM hash subkey H = AES_K(0^128) once for this key
    m_aes.encrypt_block(zero_block, m_hashSubkey);
}

// --2.6 CTR mode and initial counter J_0-- //

void Aes256Gcm::build_j0(const GcmIv& iv, AesBlock& out_j0)
{
    std::size_t i = 0;

    // Zero entire 16-byte block first, then copy 12-byte IV into bytes 0..11
    out_j0.fill(0);
    for (i = 0; i < GCM_IV_SIZE; ++i)
    {
        out_j0[i] = iv[i];
    }

    // Standard 96-bit IV sets bytes 12..15 to 0x00000001
    out_j0[AES_BLOCK_SIZE - 1] = GCM_INITIAL_COUNTER_SUFFIX;
}

void Aes256Gcm::inc32(AesBlock& counter_block)
{
    std::size_t i = 0;

    // Increment only the rightmost 4 bytes (bytes 12..15) big-endian
    for (i = AES_BLOCK_SIZE - 1; i >= GCM_COUNTER_OFFSET; --i)
    {
        counter_block[i] = static_cast<uint8_t>(counter_block[i] + 1);
        if (counter_block[i] != 0)
        {
            break;
        }
    }
}

void Aes256Gcm::ctr_crypt(const AesBlock& initial_counter, const GcmBytes& input, GcmBytes& output) const
{
    AesBlock counter = initial_counter;
    AesBlock keystream{};
    std::size_t offset = 0;
    std::size_t chunk_len = 0;
    std::size_t i = 0;

    output.resize(input.size());

    // Process input in 16-byte chunks (handles partial last block with no padding)
    while (offset < input.size())
    {
        m_aes.encrypt_block(counter, keystream);

        chunk_len = input.size() - offset;
        if (chunk_len > AES_BLOCK_SIZE)
        {
            chunk_len = AES_BLOCK_SIZE;
        }

        for (i = 0; i < chunk_len; ++i)
        {
            output[offset + i] = static_cast<uint8_t>(input[offset + i] ^ keystream[i]);
        }

        offset += chunk_len;
        inc32(counter);
    }
}

// --2.7 GF(2^128) multiplication and GHASH authenticator-- //

void Aes256Gcm::gf128_mul(const AesBlock& x, const AesBlock& y, AesBlock& out_z)
{
    AesBlock z{};
    AesBlock v = y;
    std::size_t byte_idx = 0;
    std::size_t bit_idx = 0;
    std::size_t k = 0;
    uint8_t bit_mask = 0;
    bool lsb_set = false;

    // Scan X from MSB (byte 0, bit 7) to LSB (byte 15, bit 0)
    for (byte_idx = 0; byte_idx < AES_BLOCK_SIZE; ++byte_idx)
    {
        for (bit_idx = 0; bit_idx < BITS_PER_BYTE; ++bit_idx)
        {
            bit_mask = static_cast<uint8_t>(GCM_MSB_MASK >> bit_idx);
            if ((x[byte_idx] & bit_mask) != 0)
            {
                Aes256::xor_block(z.data(), v.data(), z.data());
            }

            // Capture least-significant bit of V before shifting right
            lsb_set = (v[AES_BLOCK_SIZE - 1] & 1) != 0;

            // Shift entire 128-bit V right by 1 bit
            for (k = AES_BLOCK_SIZE - 1; k >= 1; --k)
            {
                v[k] = static_cast<uint8_t>((v[k] >> 1) | ((v[k - 1] & 1) << GCM_MSB_SHIFT));
            }

            v[0] = static_cast<uint8_t>(v[0] >> 1);

            // Reduce with 0xE1 || 0^120 if shifted-out bit was 1
            if (lsb_set)
            {
                v[0] = static_cast<uint8_t>(v[0] ^ GCM_GHASH_R_BYTE);
            }
        }
    }

    out_z = z;
}

void Aes256Gcm::ghash_update_padded(AesBlock& acc, const GcmBytes& data) const
{
    AesBlock block{};
    std::size_t offset = 0;
    std::size_t chunk_len = 0;
    std::size_t i = 0;

    // Feed each 16-byte chunk (zero-padding the final partial block if needed)
    while (offset < data.size())
    {
        block.fill(0);
        chunk_len = data.size() - offset;
        if (chunk_len > AES_BLOCK_SIZE)
        {
            chunk_len = AES_BLOCK_SIZE;
        }

        for (i = 0; i < chunk_len; ++i)
        {
            block[i] = data[offset + i];
        }

        Aes256::xor_block(acc.data(), block.data(), acc.data());
        gf128_mul(acc, m_hashSubkey, acc);
        offset += chunk_len;
    }
}

void Aes256Gcm::compute_ghash(const GcmBytes& aad, const GcmBytes& ciphertext, AesBlock& out_ghash) const
{
    AesBlock acc{};
    AesBlock len_block{};
    uint64_t aad_bits = 0;
    uint64_t ct_bits = 0;
    std::size_t i = 0;
    std::size_t shift_bits = 0;

    // Authenticate AAD followed by ciphertext
    ghash_update_padded(acc, aad);
    ghash_update_padded(acc, ciphertext);

    // Append final 16-byte block: [64-bit BE bit-len(AAD) || 64-bit BE bit-len(Ciphertext)]
    aad_bits = static_cast<uint64_t>(aad.size()) * BITS_PER_BYTE;
    ct_bits = static_cast<uint64_t>(ciphertext.size()) * BITS_PER_BYTE;

    for (i = 0; i < GCM_LEN_FIELD_BYTES; ++i)
    {
        shift_bits = (GCM_LEN_FIELD_BYTES - 1 - i) * BITS_PER_BYTE;
        len_block[i] = static_cast<uint8_t>((aad_bits >> shift_bits) & 0xFF);
        len_block[GCM_LEN_FIELD_BYTES + i] = static_cast<uint8_t>((ct_bits >> shift_bits) & 0xFF);
    }

    Aes256::xor_block(acc.data(), len_block.data(), acc.data());
    gf128_mul(acc, m_hashSubkey, acc);
    out_ghash = acc;
}

bool Aes256Gcm::constant_time_equal(const GcmTag& a, const GcmTag& b)
{
    uint8_t diff = 0;
    std::size_t i = 0;

    // Inspect all 16 bytes unconditionally to prevent timing side-channels
    for (i = 0; i < GCM_TAG_SIZE; ++i)
    {
        diff = static_cast<uint8_t>(diff | (a[i] ^ b[i]));
    }

    return diff == 0;
}

// --2.8 complete AES-256-GCM encrypt and decrypt API-- //

bool Aes256Gcm::encrypt(const GcmIv& iv, const GcmBytes& plaintext, const GcmBytes& aad, GcmBytes& out_ciphertext, GcmTag& out_tag) const
{
    AesBlock j0{};
    AesBlock ctr_start{};
    AesBlock ghash_val{};
    AesBlock e_j0{};

    // 1. Build initial counter J_0 and increment once for CTR encryption
    build_j0(iv, j0);
    ctr_start = j0;
    inc32(ctr_start);

    // 2. Encrypt plaintext with CTR mode starting at inc32(J_0)
    ctr_crypt(ctr_start, plaintext, out_ciphertext);

    // 3. Compute GHASH(H, AAD, Ciphertext) and mask with E(K, J_0)
    compute_ghash(aad, out_ciphertext, ghash_val);
    m_aes.encrypt_block(j0, e_j0);
    Aes256::xor_block(ghash_val.data(), e_j0.data(), out_tag.data());

    return true;
}

bool Aes256Gcm::decrypt(const GcmIv& iv, const GcmBytes& ciphertext, const GcmBytes& aad, const GcmTag& tag, GcmBytes& out_plaintext) const
{
    AesBlock j0{};
    AesBlock ctr_start{};
    AesBlock ghash_val{};
    AesBlock e_j0{};
    GcmTag expected_tag{};

    // 1. Recompute expected authentication tag first
    build_j0(iv, j0);
    compute_ghash(aad, ciphertext, ghash_val);
    m_aes.encrypt_block(j0, e_j0);
    Aes256::xor_block(ghash_val.data(), e_j0.data(), expected_tag.data());

    // 2. Reject tampered or wrong-key data before decrypting
    if (!constant_time_equal(tag, expected_tag))
    {
        out_plaintext.clear();
        return false;
    }

    // 3. Tag verified: decrypt ciphertext using CTR starting at inc32(J_0)
    ctr_start = j0;
    inc32(ctr_start);
    ctr_crypt(ctr_start, ciphertext, out_plaintext);

    return true;
}

// --NIST SP 800-38D AES-256-GCM verification-- //

bool Aes256Gcm::run_sp800_38d_self_test()
{
    // Shared NIST SP 800-38D Test Case 15 & 16 key and 12-byte IV
    constexpr AesKey nist_key =
    {
        0xFE, 0xFF, 0xE9, 0x92, 0x86, 0x65, 0x73, 0x1C,
        0x6D, 0x6A, 0x8F, 0x94, 0x67, 0x30, 0x83, 0x08,
        0xFE, 0xFF, 0xE9, 0x92, 0x86, 0x65, 0x73, 0x1C,
        0x6D, 0x6A, 0x8F, 0x94, 0x67, 0x30, 0x83, 0x08
    };

    constexpr GcmIv nist_iv =
    {
        0xCA, 0xFE, 0xBA, 0xBE, 0xFA, 0xCE,
        0xDB, 0xAD, 0xDE, 0xCA, 0xF8, 0x88
    };

    // Test Case 15 (64-byte plaintext, empty AAD)
    const GcmBytes tc15_plain =
    {
        0xD9, 0x31, 0x32, 0x25, 0xF8, 0x84, 0x06, 0xE5, 0xA5, 0x59, 0x09, 0xC5, 0xAF, 0xF5, 0x26, 0x9A,
        0x86, 0xA7, 0xA9, 0x53, 0x15, 0x34, 0xF7, 0xDA, 0x2E, 0x4C, 0x30, 0x3D, 0x8A, 0x31, 0x8A, 0x72,
        0x1C, 0x3C, 0x0C, 0x95, 0x95, 0x68, 0x09, 0x53, 0x2F, 0xCF, 0x0E, 0x24, 0x49, 0xA6, 0xB5, 0x25,
        0xB1, 0x6A, 0xED, 0xF5, 0xAA, 0x0D, 0xE6, 0x57, 0xBA, 0x63, 0x7B, 0x39, 0x1A, 0xAF, 0xD2, 0x55
    };

    const GcmBytes tc15_expected_ct =
    {
        0x52, 0x2D, 0xC1, 0xF0, 0x99, 0x56, 0x7D, 0x07, 0xF4, 0x7F, 0x37, 0xA3, 0x2A, 0x84, 0x42, 0x7D,
        0x64, 0x3A, 0x8C, 0xDC, 0xBF, 0xE5, 0xC0, 0xC9, 0x75, 0x98, 0xA2, 0xBD, 0x25, 0x55, 0xD1, 0xAA,
        0x8C, 0xB0, 0x8E, 0x48, 0x59, 0x0D, 0xBB, 0x3D, 0xA7, 0xB0, 0x8B, 0x10, 0x56, 0x82, 0x88, 0x38,
        0xC5, 0xF6, 0x1E, 0x63, 0x93, 0xBA, 0x7A, 0x0A, 0xBC, 0xC9, 0xF6, 0x62, 0x89, 0x80, 0x15, 0xAD
    };

    constexpr GcmTag tc15_expected_tag =
    {
        0xB0, 0x94, 0xDA, 0xC5, 0xD9, 0x34, 0x71, 0xBD,
        0xEC, 0x1A, 0x50, 0x22, 0x70, 0xE3, 0xCC, 0x6C
    };

    // Test Case 16 (60-byte partial-block plaintext + 20-byte partial-block AAD)
    const GcmBytes tc16_plain =
    {
        0xD9, 0x31, 0x32, 0x25, 0xF8, 0x84, 0x06, 0xE5, 0xA5, 0x59, 0x09, 0xC5, 0xAF, 0xF5, 0x26, 0x9A,
        0x86, 0xA7, 0xA9, 0x53, 0x15, 0x34, 0xF7, 0xDA, 0x2E, 0x4C, 0x30, 0x3D, 0x8A, 0x31, 0x8A, 0x72,
        0x1C, 0x3C, 0x0C, 0x95, 0x95, 0x68, 0x09, 0x53, 0x2F, 0xCF, 0x0E, 0x24, 0x49, 0xA6, 0xB5, 0x25,
        0xB1, 0x6A, 0xED, 0xF5, 0xAA, 0x0D, 0xE6, 0x57, 0xBA, 0x63, 0x7B, 0x39
    };

    const GcmBytes tc16_aad =
    {
        0xFE, 0xED, 0xFA, 0xCE, 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED,
        0xFA, 0xCE, 0xDE, 0xAD, 0xBE, 0xEF, 0xAB, 0xAD, 0xDA, 0xD2
    };

    const GcmBytes tc16_expected_ct =
    {
        0x52, 0x2D, 0xC1, 0xF0, 0x99, 0x56, 0x7D, 0x07, 0xF4, 0x7F, 0x37, 0xA3, 0x2A, 0x84, 0x42, 0x7D,
        0x64, 0x3A, 0x8C, 0xDC, 0xBF, 0xE5, 0xC0, 0xC9, 0x75, 0x98, 0xA2, 0xBD, 0x25, 0x55, 0xD1, 0xAA,
        0x8C, 0xB0, 0x8E, 0x48, 0x59, 0x0D, 0xBB, 0x3D, 0xA7, 0xB0, 0x8B, 0x10, 0x56, 0x82, 0x88, 0x38,
        0xC5, 0xF6, 0x1E, 0x63, 0x93, 0xBA, 0x7A, 0x0A, 0xBC, 0xC9, 0xF6, 0x62
    };

    constexpr GcmTag tc16_expected_tag =
    {
        0x76, 0xFC, 0x6E, 0xCE, 0x0F, 0x4E, 0x17, 0x68,
        0xCD, 0xDF, 0x88, 0x53, 0xBB, 0x2D, 0x55, 0x1B
    };

    Aes256Gcm gcm(nist_key);
    GcmBytes empty_aad;
    GcmBytes ct;
    GcmBytes pt;
    GcmTag tag{};

    // Verify Test Case 15 (no AAD)
    if (!gcm.encrypt(nist_iv, tc15_plain, empty_aad, ct, tag) ||
        ct != tc15_expected_ct || tag != tc15_expected_tag)
    {
        return false;
    }

    if (!gcm.decrypt(nist_iv, ct, empty_aad, tag, pt) || pt != tc15_plain)
    {
        return false;
    }

    // Negative tamper test: flipping 1 bit in ciphertext must fail authentication
    ct[0] = static_cast<uint8_t>(ct[0] ^ GCM_TAMPER_TEST_FLIP);
    if (gcm.decrypt(nist_iv, ct, empty_aad, tag, pt))
    {
        return false;
    }

    // Verify Test Case 16 (partial ciphertext block + partial AAD block)
    if (!gcm.encrypt(nist_iv, tc16_plain, tc16_aad, ct, tag) ||
        ct != tc16_expected_ct || tag != tc16_expected_tag)
    {
        return false;
    }

    if (!gcm.decrypt(nist_iv, ct, tc16_aad, tag, pt) || pt != tc16_plain)
    {
        return false;
    }

    return true;
}