#include "belt.hpp"
#include <array>
#include <vector>
#include <iostream>
#include <iomanip>
#include <cstdint>
#include <cstdio>
#include <cstring>

//табл нелинейно подстановки  для нелийнейнсости алгоритма
static const uint8_t H[256] = {
    0xB1,0x94,0xBA,0xC8,0x0A,0x08,0xF5,0x3B,0x36,0x6D,0x00,0x8E,0x58,0x4A,0x5D,0xE4,
    0x85,0x04,0xFA,0x9D,0x1B,0xB6,0xC7,0xAC,0x25,0x2E,0x72,0xC2,0x02,0xFD,0xCE,0x0D,
    0x5B,0xE3,0xD6,0x12,0x17,0xB9,0x61,0x81,0xFE,0x67,0x86,0xAD,0x71,0x6B,0x89,0x0B,
    0x5C,0xB0,0xC0,0xFF,0x33,0xC3,0x56,0xB8,0x35,0xC4,0x05,0xAE,0xD8,0xE0,0x7F,0x99,
    0xE1,0x2B,0xDC,0x1A,0xE2,0x82,0x57,0xEC,0x70,0x3F,0xCC,0xF0,0x95,0xEE,0x8D,0xF1,
    0xC1,0xAB,0x76,0x38,0x9F,0xE6,0x78,0xCA,0xF7,0xC6,0xF8,0x60,0xD5,0xBB,0x9C,0x4F,
    0xF3,0x3C,0x65,0x7B,0x63,0x7C,0x30,0x6A,0xDD,0x4E,0xA7,0x79,0x9E,0xB2,0x3D,0x31,
    0x3E,0x98,0xB5,0x6E,0x27,0xD3,0xBC,0xCF,0x59,0x1E,0x18,0x1F,0x4C,0x5A,0xB7,0x93,
    0xE9,0xDE,0xE7,0x2C,0x8F,0x0C,0x0F,0xA6,0x2D,0xDB,0x49,0xF4,0x6F,0x73,0x96,0x47,
    0x06,0x07,0x53,0x16,0xED,0x24,0x7A,0x37,0x39,0xCB,0xA3,0x83,0x03,0xA9,0x8B,0xF6,
    0x92,0xBD,0x9B,0x1C,0xE5,0xD1,0x41,0x01,0x54,0x45,0xFB,0xC9,0x5E,0x4D,0x0E,0xF2,
    0x68,0x20,0x80,0xAA,0x22,0x7D,0x64,0x2F,0x26,0x87,0xF9,0x34,0x90,0x40,0x55,0x11,
    0xBE,0x32,0x97,0x13,0x43,0xFC,0x9A,0x48,0xA0,0x2A,0x88,0x5F,0x19,0x4B,0x09,0xA1,
    0x7E,0xCD,0xA4,0xD0,0x15,0x44,0xAF,0x8C,0xA5,0x84,0x50,0xBF,0x66,0xD2,0xE8,0x8A,
    0xA2,0xD7,0x46,0x52,0x42,0xA8,0xDF,0xB3,0x69,0x74,0xC5,0x51,0xEB,0x23,0x29,0x21,
    0xD4,0xEF,0xD9,0xB4,0x3A,0x62,0x28,0x75,0x91,0x14,0x10,0xEA,0x77,0x6C,0xDA,0x1D
};

//сдвиг влево усиление диффузии 
static inline uint32_t rotl32(uint32_t x, int r) {
    return (x << r) | (x >> (32 - r));
}

//4 байта в 32 битное число little-endian
static uint32_t to_uint32_le(const uint8_t* b) {
    return (uint32_t(b[0]) << 0) | (uint32_t(b[1]) << 8) |
        (uint32_t(b[2]) << 16) | uint32_t(b[3]) << 24;
}
//обратно
static void from_uint32_le(uint32_t v, uint8_t* b) {
    b[0] = (v >> 0) & 0xFF;
    b[1] = (v >> 8) & 0xFF;
    b[2] = (v >> 16) & 0xFF;
    b[3] = (v >> 24) & 0xFF;
}
//сдвиги
static uint32_t G5(uint32_t u) {
    uint8_t u1 = (u >> 0) & 0xFF;
    uint8_t u2 = (u >> 8) & 0xFF;
    uint8_t u3 = (u >> 16) & 0xFF;
    uint8_t u4 = (u >> 24) & 0xFF;

    uint32_t v = (uint32_t(H[u1]) << 0) | (uint32_t(H[u2]) << 8) |
        (uint32_t(H[u3]) << 16) | uint32_t(H[u4]) << 24;

    return rotl32(v, 5);
}

static uint32_t G13(uint32_t u) {
    uint8_t u1 = (u >> 0) & 0xFF;
    uint8_t u2 = (u >> 8) & 0xFF;
    uint8_t u3 = (u >> 16) & 0xFF;
    uint8_t u4 = (u >> 24) & 0xFF;

    uint32_t v = (uint32_t(H[u1]) << 0) | (uint32_t(H[u2]) << 8) |
        (uint32_t(H[u3]) << 16) | uint32_t(H[u4]) << 24;

    return rotl32(v, 13);
}

static uint32_t G21(uint32_t u) {
    uint8_t u1 = (u >> 0) & 0xFF;
    uint8_t u2 = (u >> 8) & 0xFF;
    uint8_t u3 = (u >> 16) & 0xFF;
    uint8_t u4 = (u >> 24) & 0xFF;

    uint32_t v = (uint32_t(H[u1]) << 0) | (uint32_t(H[u2]) << 8) |
        (uint32_t(H[u3]) << 16) | uint32_t(H[u4]) << 24;

    return rotl32(v, 21);
}
//сложение и вычитание 32 битных чисел
static inline uint32_t add_mod32(uint32_t a, uint32_t b) {
    return a + b;
}

static inline uint32_t sub_mod32(uint32_t a, uint32_t b) {
    return a - b;
}
//иницилизация объекта шифра ключом
BeltCipher::BeltCipher(const uint8_t key[KEY_SIZE]) {
    std::memcpy(key_, key, KEY_SIZE);
}

bool BeltCipher::libraryReady() {
    return true;
}

void BeltCipher::encryptBlock(const uint8_t in[BLOCK_SIZE], uint8_t out[BLOCK_SIZE]) const {

    uint32_t X1 = to_uint32_le(in);
    uint32_t X2 = to_uint32_le(in + 4);
    uint32_t X3 = to_uint32_le(in + 8);
    uint32_t X4 = to_uint32_le(in + 12);

    uint32_t K[8];
    for (int i = 0; i < 8; i++) {
        K[i] = to_uint32_le(key_ + i * 4);
    }

    uint32_t k[57];
    for (int i = 1; i <= 56; i++) {
        k[i] = K[(i - 1) % 8];
    }

    uint32_t a = X1, b = X2, c = X3, d = X4;
    uint32_t e;

    for (int i = 1; i <= 8; i++) {

        b = b ^ G5(add_mod32(a, k[7 * i - 6]));

        c = c ^ G21(add_mod32(d, k[7 * i - 5]));

        a = sub_mod32(a, G13(add_mod32(b, k[7 * i - 4])));

        e = G21(add_mod32(add_mod32(b, c), k[7 * i - 3])) ^ i;

        b = add_mod32(b, e);

        c = sub_mod32(c, e);

        d = add_mod32(d, G13(add_mod32(c, k[7 * i - 2])));

        b = b ^ G21(add_mod32(a, k[7 * i - 1]));

        c = c ^ G5(add_mod32(d, k[7 * i]));

        std::swap(a, b);
        std::swap(c, d);
        std::swap(b, c);
    }

    from_uint32_le(b, out);
    from_uint32_le(d, out + 4);
    from_uint32_le(a, out + 8);
    from_uint32_le(c, out + 12);
}

void BeltCipher::decryptBlock(const uint8_t in[BLOCK_SIZE], uint8_t out[BLOCK_SIZE]) const {

    uint32_t Y1 = to_uint32_le(in);
    uint32_t Y2 = to_uint32_le(in + 4);
    uint32_t Y3 = to_uint32_le(in + 8);
    uint32_t Y4 = to_uint32_le(in + 12);

    uint32_t a = Y3, b = Y1, c = Y4, d = Y2;

    uint32_t K[8];
    for (int i = 0; i < 8; i++) {
        K[i] = to_uint32_le(key_ + i * 4);
    }

    uint32_t k[57]; //7 подключей на 8 раундов
    for (int i = 1; i <= 56; i++) {
        k[i] = K[(i - 1) % 8];
    }

    uint32_t e;

    for (int i = 8; i >= 1; i--) {
        std::swap(b, c);
        std::swap(c, d);
        std::swap(a, b);

        c = c ^ G5(add_mod32(d, k[7 * i]));

        b = b ^ G21(add_mod32(a, k[7 * i - 1]));

        d = sub_mod32(d, G13(add_mod32(c, k[7 * i - 2])));

        e = G21(add_mod32(add_mod32(b, c), k[7 * i - 3])) ^ i;

        c = add_mod32(c, e);

        b = sub_mod32(b, e);

        a = add_mod32(a, G13(add_mod32(b, k[7 * i - 4])));

        c = c ^ G21(add_mod32(d, k[7 * i - 5]));

        b = b ^ G5(add_mod32(a, k[7 * i - 6]));
    }

    from_uint32_le(a, out);
    from_uint32_le(b, out + 4);
    from_uint32_le(c, out + 8);
    from_uint32_le(d, out + 12);
}

int BeltCipher::encryptECB(const uint8_t* in, size_t in_len, std::vector<uint8_t>& out) const {
    if (in_len < BLOCK_SIZE) {
        return -1;
    }

    size_t n = (in_len + BLOCK_SIZE - 1) / BLOCK_SIZE;
    size_t last_block_len = in_len % BLOCK_SIZE;

    out.resize(in_len);

    if (last_block_len == 0) {
        for (size_t i = 0; i < n; i++) {
            encryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);
        }
    }
    else {
        for (size_t i = 0; i < n - 2; i++) {
            encryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);
        }

        uint8_t encrypted_block[BLOCK_SIZE];
        encryptBlock(in + (n - 2) * BLOCK_SIZE, encrypted_block);

        std::memcpy(out.data() + (n - 1) * BLOCK_SIZE,
            encrypted_block,
            last_block_len);

        uint8_t combined_block[BLOCK_SIZE];
        std::memcpy(combined_block,
            in + (n - 1) * BLOCK_SIZE,
            last_block_len);
        std::memcpy(combined_block + last_block_len,
            encrypted_block + last_block_len,
            BLOCK_SIZE - last_block_len);

        encryptBlock(combined_block, out.data() + (n - 2) * BLOCK_SIZE);
    }

    return 0;
}

int BeltCipher::decryptECB(const uint8_t* in, size_t in_len, std::vector<uint8_t>& out) const {
    if (in_len < BLOCK_SIZE) {
        return -1;
    }

    size_t n = (in_len + BLOCK_SIZE - 1) / BLOCK_SIZE;
    size_t last_block_len = in_len % BLOCK_SIZE;

    out.resize(in_len);

    if (last_block_len == 0) {
        for (size_t i = 0; i < n; i++) {
            decryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);
        }
    }
    else {

        for (size_t i = 0; i < n - 2; i++) {
            decryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);
        }

        uint8_t decrypted_block[BLOCK_SIZE];
        decryptBlock(in + (n - 2) * BLOCK_SIZE, decrypted_block);

        std::memcpy(out.data() + (n - 1) * BLOCK_SIZE,
            decrypted_block,
            last_block_len);

        uint8_t combined_block[BLOCK_SIZE];
        std::memcpy(combined_block,
            in + (n - 1) * BLOCK_SIZE,
            last_block_len);
        std::memcpy(combined_block + last_block_len,
            decrypted_block + last_block_len,
            BLOCK_SIZE - last_block_len);

        decryptBlock(combined_block, out.data() + (n - 2) * BLOCK_SIZE);
    }

    return 0;
}

int BeltCipher::encryptCBC(const uint8_t* in, size_t in_len, const uint8_t iv[BLOCK_SIZE], std::vector<uint8_t>& out) const {
    if (in_len < BLOCK_SIZE) {
        return -1;
    }

    size_t n = (in_len + BLOCK_SIZE - 1) / BLOCK_SIZE;
    size_t last_block_len = in_len % BLOCK_SIZE;

    out.resize(in_len);

    uint8_t prev_block[BLOCK_SIZE];
    std::memcpy(prev_block, iv, BLOCK_SIZE);

    if (last_block_len == 0) {
        for (size_t i = 0; i < n; i++) {
            uint8_t xored[BLOCK_SIZE];
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                xored[j] = in[i * BLOCK_SIZE + j] ^ prev_block[j];
            }
            encryptBlock(xored, out.data() + i * BLOCK_SIZE);
            std::memcpy(prev_block, out.data() + i * BLOCK_SIZE, BLOCK_SIZE);
        }
    }
    else {
        for (size_t i = 0; i < n - 2; i++) {
            uint8_t xored[BLOCK_SIZE];
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                xored[j] = in[i * BLOCK_SIZE + j] ^ prev_block[j];
            }
            encryptBlock(xored, out.data() + i * BLOCK_SIZE);
            std::memcpy(prev_block, out.data() + i * BLOCK_SIZE, BLOCK_SIZE);
        }

        uint8_t xored_penultimate[BLOCK_SIZE];
        for (size_t j = 0; j < BLOCK_SIZE; j++) {
            xored_penultimate[j] = in[(n - 2) * BLOCK_SIZE + j] ^ prev_block[j];
        }

        uint8_t encrypted_penultimate[BLOCK_SIZE];
        encryptBlock(xored_penultimate, encrypted_penultimate);

        std::memcpy(out.data() + (n - 1) * BLOCK_SIZE,
            encrypted_penultimate,
            last_block_len);

        std::vector<uint8_t> r(BLOCK_SIZE - last_block_len);
        std::memcpy(r.data(), encrypted_penultimate + last_block_len, BLOCK_SIZE - last_block_len);

        uint8_t combined_block[BLOCK_SIZE];
        for (size_t j = 0; j < last_block_len; j++) {
            combined_block[j] = in[(n - 1) * BLOCK_SIZE + j] ^ encrypted_penultimate[j];
        }
        std::memcpy(combined_block + last_block_len, r.data(), BLOCK_SIZE - last_block_len);

        encryptBlock(combined_block, out.data() + (n - 2) * BLOCK_SIZE);
    }

    return 0;
}

int BeltCipher::decryptCBC(const uint8_t* in, size_t in_len, const uint8_t iv[BLOCK_SIZE], std::vector<uint8_t>& out) const {
    if (in_len < BLOCK_SIZE) {
        return -1;
    }

    size_t n = (in_len + BLOCK_SIZE - 1) / BLOCK_SIZE;
    size_t last_block_len = in_len % BLOCK_SIZE;
    size_t m = last_block_len;

    out.resize(in_len);

    uint8_t prev_block[BLOCK_SIZE];
    std::memcpy(prev_block, iv, BLOCK_SIZE);

    if (last_block_len == 0) {
        for (size_t i = 0; i < n; i++) {
            uint8_t temp[BLOCK_SIZE];
            std::memcpy(temp, in + i * BLOCK_SIZE, BLOCK_SIZE);

            decryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);

            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                out[i * BLOCK_SIZE + j] ^= prev_block[j];
            }

            std::memcpy(prev_block, temp, BLOCK_SIZE);
        }
    }
    else {
        for (size_t i = 0; i < n - 2; i++) {
            uint8_t temp[BLOCK_SIZE];
            std::memcpy(temp, in + i * BLOCK_SIZE, BLOCK_SIZE);

            decryptBlock(in + i * BLOCK_SIZE, out.data() + i * BLOCK_SIZE);

            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                out[i * BLOCK_SIZE + j] ^= prev_block[j];
            }

            std::memcpy(prev_block, temp, BLOCK_SIZE);
        }

        uint8_t Y_n_minus_2[BLOCK_SIZE];
        std::memcpy(Y_n_minus_2, prev_block, BLOCK_SIZE);

        uint8_t decrypted_n_minus_1[BLOCK_SIZE];
        decryptBlock(in + (n - 2) * BLOCK_SIZE, decrypted_n_minus_1);

        uint8_t Y_n_padded[BLOCK_SIZE] = { 0 };
        std::memcpy(Y_n_padded, in + (n - 1) * BLOCK_SIZE, m);

        uint8_t X_n_and_r[BLOCK_SIZE];
        for (size_t j = 0; j < BLOCK_SIZE; j++) {
            X_n_and_r[j] = decrypted_n_minus_1[j] ^ Y_n_padded[j];
        }

        std::memcpy(out.data() + (n - 1) * BLOCK_SIZE, X_n_and_r, m);

        std::vector<uint8_t> r(BLOCK_SIZE - m);
        std::memcpy(r.data(), X_n_and_r + m, BLOCK_SIZE - m);

        uint8_t combined_block[BLOCK_SIZE];
        std::memcpy(combined_block, in + (n - 1) * BLOCK_SIZE, m);
        std::memcpy(combined_block + m, r.data(), BLOCK_SIZE - m);

        uint8_t decrypted_combined[BLOCK_SIZE];
        decryptBlock(combined_block, decrypted_combined);

        for (size_t j = 0; j < BLOCK_SIZE; j++) {
            out[(n - 2) * BLOCK_SIZE + j] = decrypted_combined[j] ^ Y_n_minus_2[j];
        }
    }

    return 0;
}

int BeltCipher::computeMAC(const uint8_t* in, size_t len, uint8_t out_mac[MAC_SIZE]) const {

    auto phi1 = [](const uint8_t u[BLOCK_SIZE])->std::array<uint8_t, BLOCK_SIZE> {
        std::array<uint8_t, BLOCK_SIZE> result;
        uint32_t u1 = to_uint32_le(u);
        uint32_t u2 = to_uint32_le(u + 4);
        uint32_t u3 = to_uint32_le(u + 8);
        uint32_t u4 = to_uint32_le(u + 12);

        from_uint32_le(u2, result.data());
        from_uint32_le(u3, result.data() + 4);
        from_uint32_le(u4, result.data() + 8);
        from_uint32_le(u1^ u2, result.data() + 12);
        return result;
    };

    auto phi2 = [](const uint8_t u[BLOCK_SIZE])->std::array<uint8_t, BLOCK_SIZE> {
        std::array<uint8_t, BLOCK_SIZE> result;
        uint32_t u1 = to_uint32_le(u);
        uint32_t u2 = to_uint32_le(u + 4);
        uint32_t u3 = to_uint32_le(u + 8);
        uint32_t u4 = to_uint32_le(u + 12);

        from_uint32_le(u1^ u4, result.data());
        from_uint32_le(u1, result.data() + 4);
        from_uint32_le(u2, result.data() + 8);
        from_uint32_le(u3, result.data() + 12);
        return result;
    };

    auto psi = [](const uint8_t* data, size_t data_len)->std::array<uint8_t, BLOCK_SIZE> {
        std::array<uint8_t, BLOCK_SIZE> result = { 0 };
        if (data_len > 0) {
            std::memcpy(result.data(), data, data_len);
        }
        if (data_len < BLOCK_SIZE) {
            result[data_len] = 0x80;
        }
        return result;
    };

    std::vector<std::vector<uint8_t>> blocks;
    if (len == 0) {
        blocks.push_back(std::vector<uint8_t>());
    }
    else {
        size_t pos = 0;
        while (pos < len) {
            size_t block_size = std::min(BLOCK_SIZE, len - pos);
            std::vector<uint8_t> block(block_size);
            std::memcpy(block.data(), in + pos, block_size);
            blocks.push_back(block);
            pos += block_size;
        }
    }

    size_t n = blocks.size();

    uint8_t s[BLOCK_SIZE] = { 0 };
    uint8_t r[BLOCK_SIZE];
    encryptBlock(s, r);

    for (size_t i = 0; i < n - 1; i++) {
        const auto& block = blocks[i];
        uint8_t full_block[BLOCK_SIZE] = { 0 };
        std::memcpy(full_block, block.data(), block.size());

        for (size_t j = 0; j < BLOCK_SIZE; j++) {
            s[j] ^= full_block[j];
        }

        encryptBlock(s, s);
    }

    if (n > 0) {
        const auto& last_block = blocks[n - 1];

        if (last_block.size() == BLOCK_SIZE) {
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                s[j] ^= last_block[j];
            }

            auto phi1_r = phi1(r);
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                s[j] ^= phi1_r[j];
            }
        }
        else {
            auto psi_block = psi(last_block.data(), last_block.size());
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                s[j] ^= psi_block[j];
            }

            auto phi2_r = phi2(r);
            for (size_t j = 0; j < BLOCK_SIZE; j++) {
                s[j] ^= phi2_r[j];
            }
        }
    }
    else {
        auto phi1_r = phi1(r);
        for (size_t j = 0; j < BLOCK_SIZE; j++) {
            s[j] ^= phi1_r[j];
        }
    }

    uint8_t final_block[BLOCK_SIZE];
    encryptBlock(s, final_block);

    std::memcpy(out_mac, final_block, 8);

    return 0;
}
