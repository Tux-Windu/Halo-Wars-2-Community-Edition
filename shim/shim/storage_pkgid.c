/* uwpshim - package publisher id (the "8wekyb3d8bbwe" part of a package family
 * name): SHA-256 over the UTF-16LE bytes of the publisher string, first 8 bytes
 * (64 bits) plus one zero bit, encoded as 13 base32 characters with the
 * alphabet 0123456789abcdefghjkmnpqrstvwxyz.
 *
 * Plain portable C without Windows headers so the same code can be checked on
 * the host (see storage_TESTING.md). */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "storage_pkgid.h"

static const uint32_t sha256_k[64] =
{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_block(uint32_t state[8], const unsigned char block[64])
{
    uint32_t w[64], a, b, c, d, e, f, g, h;
    int i;

    for (i = 0; i < 16; i++)
        w[i] = ((uint32_t)block[4 * i] << 24) | ((uint32_t)block[4 * i + 1] << 16) | ((uint32_t)block[4 * i + 2] << 8)
               | block[4 * i + 3];
    for (; i < 64; i++)
    {
        uint32_t s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = state[0]; b = state[1]; c = state[2]; d = state[3];
    e = state[4]; f = state[5]; g = state[6]; h = state[7];
    for (i = 0; i < 64; i++)
    {
        uint32_t s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + sha256_k[i] + w[i];
        uint32_t s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

void uwpshim_sha256(const void *data, size_t len, unsigned char out[32])
{
    uint32_t state[8] =
    {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    const unsigned char *p = data;
    unsigned char block[64];
    uint64_t bits = (uint64_t)len * 8;
    size_t rest;
    int i;

    while (len >= 64)
    {
        sha256_block(state, p);
        p += 64;
        len -= 64;
    }
    rest = len;
    memcpy(block, p, rest);
    block[rest++] = 0x80;
    if (rest > 56)
    {
        memset(block + rest, 0, 64 - rest);
        sha256_block(state, block);
        rest = 0;
    }
    memset(block + rest, 0, 56 - rest);
    for (i = 0; i < 8; i++) block[56 + i] = (unsigned char)(bits >> (56 - 8 * i));
    sha256_block(state, block);
    for (i = 0; i < 8; i++)
    {
        out[4 * i] = (unsigned char)(state[i] >> 24);
        out[4 * i + 1] = (unsigned char)(state[i] >> 16);
        out[4 * i + 2] = (unsigned char)(state[i] >> 8);
        out[4 * i + 3] = (unsigned char)state[i];
    }
}

void uwpshim_publisher_id(const uint16_t *publisher, size_t chars, char out[14])
{
    static const char alphabet[] = "0123456789abcdefghjkmnpqrstvwxyz";
    unsigned char utf16le[2048], hash[32];
    size_t i;
    int bit;

    if (chars > sizeof(utf16le) / 2) chars = sizeof(utf16le) / 2;
    for (i = 0; i < chars; i++)
    {
        utf16le[2 * i] = (unsigned char)(publisher[i] & 0xff);
        utf16le[2 * i + 1] = (unsigned char)(publisher[i] >> 8);
    }
    uwpshim_sha256(utf16le, chars * 2, hash);

    /* 64 bits of hash + one trailing zero bit = 65 bits = 13 groups of 5, MSB first */
    for (i = 0; i < 13; i++)
    {
        unsigned int value = 0;
        for (bit = 0; bit < 5; bit++)
        {
            size_t index = i * 5 + bit;
            unsigned int b = index < 64 ? (hash[index / 8] >> (7 - index % 8)) & 1 : 0;
            value = (value << 1) | b;
        }
        out[i] = alphabet[value];
    }
    out[13] = 0;
}
