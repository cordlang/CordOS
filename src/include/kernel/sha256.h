#ifndef CORDOS_SHA256_H
#define CORDOS_SHA256_H

#include "types.h"

void sha256(const u8 *data, u32 len, u8 out[32]);
void hmac_sha256(const u8 *key, u32 key_len, const u8 *data, u32 data_len,
                 u8 out[32]);
/* PBKDF2-HMAC-SHA256; out_len <= 32 for our use. */
void pbkdf2_hmac_sha256(const u8 *pass, u32 pass_len, const u8 *salt,
                        u32 salt_len, u32 iterations, u8 *out, u32 out_len);

#endif
