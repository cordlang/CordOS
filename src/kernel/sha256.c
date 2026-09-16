#include "sha256.h"
#include "string.h"

static u32 rotr(u32 x, u32 n)
{
    return (x >> n) | (x << (32u - n));
}

static u32 be32(const u8 *p)
{
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

static void put_be32(u8 *p, u32 v)
{
    p[0] = (u8)(v >> 24);
    p[1] = (u8)(v >> 16);
    p[2] = (u8)(v >> 8);
    p[3] = (u8)(v & 0xFFu);
}

static void put_be64(u8 *p, u64 v)
{
    put_be32(p, (u32)(v >> 32));
    put_be32(p + 4, (u32)v);
}

static const u32 K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static void sha256_compress(u32 state[8], const u8 block[64])
{
    u32 w[64];
    u32 a, b, c, d, e, f, g, h;
    u32 i;

    for (i = 0; i < 16u; ++i) {
        w[i] = be32(block + i * 4u);
    }
    for (i = 16; i < 64u; ++i) {
        u32 s0 = rotr(w[i - 15u], 7u) ^ rotr(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        u32 s1 = rotr(w[i - 2u], 17u) ^ rotr(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];

    for (i = 0; i < 64u; ++i) {
        u32 S1 = rotr(e, 6u) ^ rotr(e, 11u) ^ rotr(e, 25u);
        u32 ch = (e & f) ^ ((~e) & g);
        u32 t1 = h + S1 + ch + K[i] + w[i];
        u32 S0 = rotr(a, 2u) ^ rotr(a, 13u) ^ rotr(a, 22u);
        u32 maj = (a & b) ^ (a & c) ^ (b & c);
        u32 t2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

void sha256(const u8 *data, u32 len, u8 out[32])
{
    u32 state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    u8 block[64];
    u32 i;
    u64 bitlen = (u64)len * 8ull;

    while (len >= 64u) {
        sha256_compress(state, data);
        data += 64;
        len -= 64u;
    }

    memset(block, 0, 64);
    if (len != 0u) {
        memcpy(block, data, len);
    }
    block[len] = 0x80u;
    if (len >= 56u) {
        sha256_compress(state, block);
        memset(block, 0, 64);
    }
    put_be64(block + 56, bitlen);
    sha256_compress(state, block);

    for (i = 0; i < 8u; ++i) {
        put_be32(out + i * 4u, state[i]);
    }
}

void hmac_sha256(const u8 *key, u32 key_len, const u8 *data, u32 data_len,
                 u8 out[32])
{
    u8 k[64];
    u8 ipad[64];
    u8 opad[64];
    u8 inner[32];
    u8 blk[64 + 32];
    u32 i;

    memset(k, 0, sizeof(k));
    if (key_len > 64u) {
        sha256(key, key_len, k);
    } else if (key != NULL && key_len != 0u) {
        memcpy(k, key, key_len);
    }

    for (i = 0; i < 64u; ++i) {
        ipad[i] = (u8)(k[i] ^ 0x36u);
        opad[i] = (u8)(k[i] ^ 0x5cu);
    }

    /* H(ipad || data) without large stack alloc: compress ipad then stream. */
    {
        u32 st[8] = {
            0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
            0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
        };
        u8 pad[64];
        u32 rem;
        u64 bits;
        const u8 *p = data;

        sha256_compress(st, ipad);
        rem = data_len;
        while (rem >= 64u) {
            sha256_compress(st, p);
            p += 64;
            rem -= 64u;
        }
        memset(pad, 0, 64);
        if (rem != 0u) {
            memcpy(pad, p, rem);
        }
        pad[rem] = 0x80u;
        bits = (64ull + (u64)data_len) * 8ull;
        if (rem >= 56u) {
            sha256_compress(st, pad);
            memset(pad, 0, 64);
        }
        put_be64(pad + 56, bits);
        sha256_compress(st, pad);
        for (i = 0; i < 8u; ++i) {
            put_be32(inner + i * 4u, st[i]);
        }
    }

    memcpy(blk, opad, 64);
    memcpy(blk + 64, inner, 32);
    sha256(blk, 96, out);
}

void pbkdf2_hmac_sha256(const u8 *pass, u32 pass_len, const u8 *salt,
                        u32 salt_len, u32 iterations, u8 *out, u32 out_len)
{
    u8 u[32];
    u8 t[32];
    u8 msg[128];
    u32 block;
    u32 produced = 0;
    u32 i;
    u32 j;

    if (out == NULL || out_len == 0u) {
        return;
    }
    if (salt_len > 120u) {
        salt_len = 120u;
    }

    block = 1;
    while (produced < out_len) {
        u32 n;

        if (salt != NULL && salt_len != 0u) {
            memcpy(msg, salt, salt_len);
        }
        put_be32(msg + salt_len, block);
        hmac_sha256(pass, pass_len, msg, salt_len + 4u, u);
        memcpy(t, u, 32);
        for (i = 1; i < iterations; ++i) {
            hmac_sha256(pass, pass_len, u, 32, u);
            for (j = 0; j < 32u; ++j) {
                t[j] ^= u[j];
            }
        }
        n = out_len - produced;
        if (n > 32u) {
            n = 32u;
        }
        memcpy(out + produced, t, n);
        produced += n;
        ++block;
    }
}
