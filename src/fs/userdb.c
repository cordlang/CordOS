#include "userdb.h"
#include "nosfs.h"
#include "serial.h"
#include "sha256.h"
#include "string.h"

#define USERS_FILE "users.db"

static struct user_rec s_users[USERDB_MAX];
static u32 s_count;
static u32 s_cur;

#define PASS_TAG_H1     "h1"
#define PASS_TAG_H2     "h2"
#define PASS_TAG_LEN    2u
#define PASS_H1_HEX_LEN 16u
#define PASS_H1_STORED  19u
#define PASS_SALT_LEN   8u
#define PASS_SALT_HEX   16u
#define PASS_DK_LEN     32u
#define PASS_DK_HEX     64u
#define PASS_H2_STORED  83u /* tag + salt hex + dk hex + NUL */
#define PASS_ITERS      2048u
#define PASS_PEPPER     "CordOS.userdb.v1"

static const char hexdig[] = "0123456789abcdef";

static int ct_eq_n(const char *a, const char *b, u32 n)
{
    u32 i;
    u8 d = 0;

    if (a == NULL || b == NULL) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        d |= (u8)a[i] ^ (u8)b[i];
    }
    return d == 0;
}

static int streq(const char *a, const char *b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static void copy_z(char *dst, u32 max, const char *src)
{
    u32 i = 0;

    if (dst == NULL || max == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i + 1u < max) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

static u32 cstrlen(const char *s)
{
    u32 n = 0;

    if (s == NULL) {
        return 0;
    }
    while (s[n] != '\0') {
        ++n;
    }
    return n;
}

static u64 fnv1a64_pass(const char *slug, const char *pass)
{
    static const char pepper[] = PASS_PEPPER;
    u64 h = 14695981039346656037ull;
    const char *p;

    for (p = slug; p != NULL && *p != '\0'; ++p) {
        h ^= (u8)*p;
        h *= 1099511628211ull;
    }
    h ^= 0xFFu;
    h *= 1099511628211ull;
    for (p = pass; p != NULL && *p != '\0'; ++p) {
        h ^= (u8)*p;
        h *= 1099511628211ull;
    }
    for (p = pepper; *p != '\0'; ++p) {
        h ^= (u8)*p;
        h *= 1099511628211ull;
    }
    return h;
}

static void bytes_to_hex(char *dst, const u8 *src, u32 n)
{
    u32 i;

    for (i = 0; i < n; ++i) {
        dst[i * 2u] = hexdig[(src[i] >> 4) & 0xFu];
        dst[i * 2u + 1u] = hexdig[src[i] & 0xFu];
    }
}

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') {
        return (int)(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return (int)(c - 'a' + 10);
    }
    if (c >= 'A' && c <= 'F') {
        return (int)(c - 'A' + 10);
    }
    return -1;
}

static int is_hex_run(const char *s, u32 n)
{
    u32 i;

    for (i = 0; i < n; ++i) {
        if (hex_nibble(s[i]) < 0) {
            return 0;
        }
    }
    return 1;
}

static int pass_is_h1(const char *s)
{
    if (s == NULL || s[0] != PASS_TAG_H1[0] || s[1] != PASS_TAG_H1[1]) {
        return 0;
    }
    if (!is_hex_run(s + PASS_TAG_LEN, PASS_H1_HEX_LEN)) {
        return 0;
    }
    return s[PASS_TAG_LEN + PASS_H1_HEX_LEN] == '\0';
}

static int pass_is_h2(const char *s)
{
    if (s == NULL || s[0] != PASS_TAG_H2[0] || s[1] != PASS_TAG_H2[1]) {
        return 0;
    }
    if (!is_hex_run(s + PASS_TAG_LEN, PASS_SALT_HEX + PASS_DK_HEX)) {
        return 0;
    }
    return s[PASS_TAG_LEN + PASS_SALT_HEX + PASS_DK_HEX] == '\0';
}

static int pass_is_hash(const char *s)
{
    return pass_is_h1(s) || pass_is_h2(s);
}

/* Deterministic salt: first 8 bytes of SHA-256(pepper || slug). */
static void derive_salt(u8 salt[PASS_SALT_LEN], const char *slug)
{
    static const char pepper[] = PASS_PEPPER;
    u8 msg[64];
    u8 dig[32];
    u32 o = 0;
    u32 i;

    for (i = 0; pepper[i] != '\0' && o < sizeof(msg); ++i) {
        msg[o++] = (u8)pepper[i];
    }
    for (i = 0; slug != NULL && slug[i] != '\0' && o < sizeof(msg); ++i) {
        msg[o++] = (u8)slug[i];
    }
    sha256(msg, o, dig);
    memcpy(salt, dig, PASS_SALT_LEN);
}

static void pass_store(char *dst, u32 max, const char *pass, const char *slug)
{
    u8 salt[PASS_SALT_LEN];
    u8 dk[PASS_DK_LEN];

    if (dst == NULL || max < PASS_H2_STORED || pass == NULL) {
        return;
    }
    derive_salt(salt, slug);
    pbkdf2_hmac_sha256((const u8 *)pass, cstrlen(pass), salt, PASS_SALT_LEN,
                       PASS_ITERS, dk, PASS_DK_LEN);
    dst[0] = PASS_TAG_H2[0];
    dst[1] = PASS_TAG_H2[1];
    bytes_to_hex(dst + PASS_TAG_LEN, salt, PASS_SALT_LEN);
    bytes_to_hex(dst + PASS_TAG_LEN + PASS_SALT_HEX, dk, PASS_DK_LEN);
    dst[PASS_TAG_LEN + PASS_SALT_HEX + PASS_DK_HEX] = '\0';
}

static void pass_store_h1(char *dst, u32 max, const char *pass, const char *slug)
{
    u64 h = fnv1a64_pass(slug, pass);
    u32 i;

    if (dst == NULL || max < PASS_H1_STORED) {
        return;
    }
    dst[0] = PASS_TAG_H1[0];
    dst[1] = PASS_TAG_H1[1];
    for (i = 0; i < PASS_H1_HEX_LEN; ++i) {
        dst[PASS_TAG_LEN + i] = hexdig[(h >> (60u - 4u * i)) & 0xFu];
    }
    dst[PASS_TAG_LEN + PASS_H1_HEX_LEN] = '\0';
}

static int pass_verify(const char *stored, const char *pass, const char *slug)
{
    if (stored == NULL || pass == NULL) {
        return 0;
    }
    if (pass_is_h2(stored)) {
        char computed[PASS_H2_STORED];

        pass_store(computed, sizeof(computed), pass, slug);
        return ct_eq_n(computed, stored, PASS_H2_STORED - 1u);
    }
    if (pass_is_h1(stored)) {
        char computed[PASS_H1_STORED];

        pass_store_h1(computed, sizeof(computed), pass, slug);
        return ct_eq_n(computed, stored, PASS_H1_STORED - 1u);
    }
    {
        char plain[USERDB_PASS_MAX];

        memset(plain, 0, sizeof(plain));
        copy_z(plain, sizeof(plain), pass);
        return ct_eq_n(plain, stored, USERDB_PASS_MAX);
    }
}

static void make_slug(char *out, u32 max, const char *name)
{
    u32 i;
    u32 o = 0;

    if (out == NULL || max == 0) {
        return;
    }
    for (i = 0; name != NULL && name[i] != '\0' && o + 1u < max; ++i) {
        char c = name[i];

        if (c >= 'A' && c <= 'Z') {
            c = (char)(c + 32);
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[o++] = c;
        }
    }
    if (o == 0) {
        copy_z(out, max, "user");
        return;
    }
    out[o] = '\0';
}

static void uniquify_slug(char *slug, u32 max)
{
    char base[USERDB_SLUG_MAX];
    u32 n;
    u32 k;

    copy_z(base, sizeof(base), slug);
    for (n = 0; n < 20u; ++n) {
        int clash = 0;
        for (k = 0; k < s_count; ++k) {
            if (streq(s_users[k].slug, slug)) {
                clash = 1;
                break;
            }
        }
        if (!clash) {
            return;
        }
        copy_z(slug, max, base);
        {
            u32 len = 0;
            while (slug[len] != '\0') {
                ++len;
            }
            if (len + 2u < max) {
                slug[len] = (char)('0' + (n % 10u));
                slug[len + 1u] = '\0';
            }
        }
    }
}

static int save_db(void)
{
    char buf[USERDB_MAX * (USERDB_NAME_MAX + USERDB_PASS_MAX + 4u)];
    u32 i;
    u32 o = 0;

    memset(buf, 0, sizeof(buf));
    for (i = 0; i < s_count; ++i) {
        const char *p;
        p = s_users[i].name;
        while (*p != '\0' && o + 3u < sizeof(buf)) {
            buf[o++] = *p++;
        }
        buf[o++] = '\n';
        p = s_users[i].pass;
        while (*p != '\0' && o + 3u < sizeof(buf)) {
            buf[o++] = *p++;
        }
        buf[o++] = '\n';
    }
    if (!nosfs_disk_ready()) {
        return -1;
    }
    return nosfs_disk_put(USERS_FILE, buf, o);
}

static void create_home(const char *slug, const char *name)
{
    char fname[32];
    char body[96];
    u32 o;
    const char *p;

    if (!nosfs_disk_ready() || slug == NULL || slug[0] == '\0') {
        return;
    }

    copy_z(fname, sizeof(fname), slug);
    o = 0;
    while (fname[o] != '\0') {
        ++o;
    }
    copy_z(fname + o, sizeof(fname) - o, "_home.txt");

    o = 0;
    p = name != NULL ? name : slug;
    while (*p != '\0' && o + 16u < sizeof(body)) {
        body[o++] = *p++;
    }
    body[o++] = '\n';
    p = "/home/";
    while (*p != '\0' && o + 2u < sizeof(body)) {
        body[o++] = *p++;
    }
    p = slug;
    while (*p != '\0' && o + 2u < sizeof(body)) {
        body[o++] = *p++;
    }
    body[o++] = '\n';
    body[o] = '\0';
    (void)nosfs_disk_put(fname, body, o);

    copy_z(fname, sizeof(fname), slug);
    o = 0;
    while (fname[o] != '\0') {
        ++o;
    }
    copy_z(fname + o, sizeof(fname) - o, "_docs.txt");
    copy_z(body, sizeof(body), "docs\n");
    (void)nosfs_disk_put(fname, body, 5u);
}

void userdb_load(void)
{
    char buf[2048];
    int n;
    u32 i;
    int want_name = 1;
    char line[USERDB_PASS_MAX];
    u32 lp;

    s_count = 0;
    s_cur = 0;
    memset(s_users, 0, sizeof(s_users));

    if (!nosfs_disk_ready()) {
        serial_write("userdb: no writable disk (accounts will not survive reboot)\n");
        return;
    }
    n = nosfs_disk_read(USERS_FILE, 0, buf, sizeof(buf) - 1);
    if (n <= 0) {
        serial_write("userdb: empty\n");
        return;
    }
    buf[n] = '\0';
    lp = 0;
    line[0] = '\0';
    {
        int migrated = 0;

        for (i = 0; i <= (u32)n && s_count < USERDB_MAX; ++i) {
            char c = (i == (u32)n) ? '\n' : buf[i];

            if (c == '\n' || c == '\r') {
                line[lp] = '\0';
                if (lp == 0) {
                    continue;
                }
                if (want_name) {
                    copy_z(s_users[s_count].name, USERDB_NAME_MAX, line);
                    make_slug(s_users[s_count].slug, USERDB_SLUG_MAX, line);
                    want_name = 0;
                } else {
                    copy_z(s_users[s_count].pass, USERDB_PASS_MAX, line);
                    if (!pass_is_hash(s_users[s_count].pass)) {
                        char plain[USERDB_PASS_MAX];

                        copy_z(plain, sizeof(plain), s_users[s_count].pass);
                        pass_store(s_users[s_count].pass, USERDB_PASS_MAX, plain,
                                   s_users[s_count].slug);
                        migrated = 1;
                    }
                    want_name = 1;
                    s_count++;
                }
                lp = 0;
                continue;
            }
            if (lp + 1u < sizeof(line)) {
                line[lp++] = c;
            }
        }
        if (migrated) {
            (void)save_db();
        }
    }
    serial_write("userdb: loaded ");
    serial_print_u32(s_count);
    serial_write("\n");
}

u32 userdb_count(void)
{
    return s_count;
}

const struct user_rec *userdb_get(u32 index)
{
    if (index >= s_count) {
        return NULL;
    }
    return &s_users[index];
}

const struct user_rec *userdb_current(void)
{
    return userdb_get(s_cur);
}

u32 userdb_current_index(void)
{
    return s_cur;
}

void userdb_select(u32 index)
{
    if (s_count == 0) {
        s_cur = 0;
        return;
    }
    s_cur = index % s_count;
}

void userdb_select_next(void)
{
    if (s_count == 0) {
        return;
    }
    s_cur = (s_cur + 1u) % s_count;
}

int userdb_add(const char *name, const char *pass)
{
    struct user_rec *u;

    if (name == NULL || name[0] == '\0' || pass == NULL || pass[0] == '\0') {
        return -1;
    }
    if (s_count >= USERDB_MAX) {
        return -1;
    }
    u = &s_users[s_count];
    memset(u, 0, sizeof(*u));
    copy_z(u->name, USERDB_NAME_MAX, name);
    make_slug(u->slug, USERDB_SLUG_MAX, name);
    uniquify_slug(u->slug, USERDB_SLUG_MAX);
    pass_store(u->pass, USERDB_PASS_MAX, pass, u->slug);
    s_count++;
    s_cur = s_count - 1u;
    create_home(u->slug, u->name);
    if (save_db() < 0) {
        serial_write("userdb: ram only (no disk)\n");
    } else {
        serial_write("userdb: saved ");
        serial_write(u->slug);
        serial_write("\n");
    }
    return 0;
}

int userdb_auth(const char *name, const char *pass)
{
    u32 i;

    if (name == NULL || pass == NULL) {
        return 0;
    }
    for (i = 0; i < s_count; ++i) {
        if (!(streq(name, s_users[i].name) || streq(name, s_users[i].slug))) {
            continue;
        }
        if (!pass_verify(s_users[i].pass, pass, s_users[i].slug)) {
            return 0;
        }
        /* Migrate plaintext to h2; h1 remains verify-only until rewrite. */
        if (!pass_is_hash(s_users[i].pass)) {
            pass_store(s_users[i].pass, USERDB_PASS_MAX, pass, s_users[i].slug);
            (void)save_db();
        }
        s_cur = i;
        return 1;
    }
    return 0;
}

int userdb_auth_current(const char *pass)
{
    struct user_rec *u;

    if (s_cur >= s_count || pass == NULL) {
        return 0;
    }
    u = &s_users[s_cur];
    if (!pass_verify(u->pass, pass, u->slug)) {
        return 0;
    }
    if (!pass_is_hash(u->pass)) {
        pass_store(u->pass, USERDB_PASS_MAX, pass, u->slug);
        (void)save_db();
    }
    return 1;
}
