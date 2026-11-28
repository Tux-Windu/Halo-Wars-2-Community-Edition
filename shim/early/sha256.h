/* sha256.h - small freestanding SHA-256 (used to derive the package publisher id) */
#ifndef UWPIDENT_SHA256_H
#define UWPIDENT_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct sha256_ctx
{
    uint32_t state[8];
    uint64_t bitlen;
    uint32_t datalen;
    unsigned char data[64];
} sha256_ctx;

void sha256_init(sha256_ctx *ctx);
void sha256_update(sha256_ctx *ctx, const void *data, size_t len);
void sha256_final(sha256_ctx *ctx, unsigned char out[32]);
void sha256(const void *data, size_t len, unsigned char out[32]);

#endif
