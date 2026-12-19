#include "bn_scores.h"
#include <stdio.h>

#define BASE        0x927Fu          /* REC_ASSINATURA */
#define OFF_POINTS  2u               /* REC_PONTOS #9281 */
#define OFF_NAMEPTR 18u              /* REC_NOMES  #9291 */
#define NAME_FIRST  0x92B1u          /* REC_NOMES[1] */
#define NAME_STRIDE 0x10u

/* The seven entries on the original disk, in LE_NOME's encoding. */
static const uint16_t default_points[BN_SCORES_SLOTS + 1u] = {
    0xFFFFu, 2900u, 1520u, 1083u, 355u, 349u, 257u, 217u
};
static const uint8_t default_len[BN_SCORES_SLOTS + 1u] = {
    0u, 7u, 5u, 3u, 10u, 5u, 3u, 7u
};
static const uint8_t default_name[BN_SCORES_SLOTS + 1u][BN_SCORES_NAME_CAP] = {
    { 0 },
    { 0xD4u,0xC6u,0xC8u,0xC6u,0x4Fu,0x4Eu,0x59u },
    { 0xCCu,0x4Fu,0x56u,0x45u,0x53u },
    { 0xCDu,0xD3u,0xD8u },
    { 0xCDu,0x55u,0x53u,0x49u,0x43u },
    { 0xC6u,0x4Fu,0x4Fu,0x44u },
    { 0x41u,0x4Eu,0x44u },
    { 0xC2u,0x4Fu,0x4Fu,0x42u,0x49u,0x45u,0x53u }
};

void bn_scores_defaults(BN_Scores *s)
{
    uint8_t i, j;

    if (!s) return;
    s->signature[0] = 0x31u;
    s->signature[1] = 0xD4u;
    for (i = 0u; i <= BN_SCORES_SLOTS; ++i) {
        s->points[i] = default_points[i];
        s->name_len[i] = default_len[i];
        for (j = 0u; j < BN_SCORES_NAME_CAP; ++j)
            s->name[i][j] = default_name[i][j];
    }
    /* What the original's own overrun left at REC_NOMES[0]. */
    s->points[BN_SCORES_SLOTS + 1u] = 196u;
}

int bn_scores_decode(BN_Scores *s, const uint8_t *f, unsigned len)
{
    uint8_t i, j;

    if (!s || !f || len < BN_SCORES_FILE) return 0;
    s->signature[0] = f[0];
    s->signature[1] = f[1];
    for (i = 0u; i <= BN_SCORES_SLOTS + 1u; ++i)
        s->points[i] = (uint16_t)(f[OFF_POINTS + 2u * i] |
                                 ((uint16_t)f[OFF_POINTS + 2u * i + 1u] << 8));
    /* Slot 0 holds no name: the table starts at 1 and the sentinel in
     * points[0] is what the insertion stops against. */
    s->name_len[0] = 0u;
    for (j = 0u; j < BN_SCORES_NAME_CAP; ++j) s->name[0][j] = 0u;
    for (i = 1u; i <= BN_SCORES_SLOTS; ++i) {
        unsigned off = (NAME_FIRST + NAME_STRIDE * (unsigned)(i - 1u)) - BASE;

        uint8_t n;
        if (off + 2u + BN_SCORES_NAME_CAP > len) return 0;
        n = f[off + 1u];
        if (n > BN_SCORES_NAME_CAP) n = BN_SCORES_NAME_CAP;
        s->name_len[i] = n;
        for (j = 0u; j < BN_SCORES_NAME_CAP; ++j) s->name[i][j] = f[off + 2u + j];
    }
    /* The sentinel is the one thing the table cannot do without. */
    s->points[0] = 0xFFFFu;
    return 1;
}

void bn_scores_encode(const BN_Scores *s, uint8_t *f)
{
    uint8_t i, j;
    unsigned k;

    if (!s || !f) return;
    for (k = 0u; k < BN_SCORES_FILE; ++k) f[k] = 0u;
    f[0] = s->signature[0];
    f[1] = s->signature[1];
    for (i = 0u; i <= BN_SCORES_SLOTS + 1u; ++i) {
        f[OFF_POINTS + 2u * i] = (uint8_t)(s->points[i] & 0xFFu);
        f[OFF_POINTS + 2u * i + 1u] = (uint8_t)(s->points[i] >> 8);
    }
    /* points[8] has already been written over REC_NOMES[0], as the
     * original leaves it; the pointers that matter follow it. There are
     * eight name records all the same, starting one stride before
     * REC_NOMES[1] - slot 0's is empty and never shown, but the disk's
     * file has it, capacity byte and all. */
    for (i = 0u; i <= BN_SCORES_SLOTS; ++i) {
        unsigned ptr = NAME_FIRST + NAME_STRIDE * (unsigned)i - NAME_STRIDE;
        unsigned off = ptr - BASE;
        if (i != 0u) {
            f[OFF_NAMEPTR + 2u * i] = (uint8_t)(ptr & 0xFFu);
            f[OFF_NAMEPTR + 2u * i + 1u] = (uint8_t)(ptr >> 8);
        }
        f[off] = (uint8_t)BN_SCORES_NAME_CAP;
        f[off + 1u] = s->name_len[i];
        for (j = 0u; j < BN_SCORES_NAME_CAP; ++j)
            f[off + 2u + j] = s->name[i][j];
    }
}

uint8_t bn_scores_insert(BN_Scores *s, uint16_t points)
{
    int pos;

    if (!s) return 0u;
    s->points[0] = 0xFFFFu;          /* B157-B165 */
    for (pos = (int)BN_SCORES_SLOTS; points > s->points[pos]; --pos) {
        uint8_t j;
        s->points[pos + 1] = s->points[pos];     /* B183-B1A1 */
        s->points[pos] = points;                 /* B1A4-B1B3 */
        if (pos + 1 <= (int)BN_SCORES_SLOTS) {   /* B1B6-B1DA */
            s->name_len[pos + 1] = s->name_len[pos];
            for (j = 0u; j < BN_SCORES_NAME_CAP; ++j)
                s->name[pos + 1][j] = s->name[pos][j];
        }
        s->name_len[pos] = 0u;                   /* B1DD-B1F0 */
        for (j = 0u; j < BN_SCORES_NAME_CAP; ++j) s->name[pos][j] = 0u;
        if (pos == 0) break;
    }
    ++pos;                                       /* B1FA */
    return (pos >= 1 && pos <= (int)BN_SCORES_SLOTS) ? (uint8_t)pos : 0u;
}

uint8_t bn_scores_fold_key(uint8_t key)
{
    /* A544: the test is "key >= #5A", so 'Z' itself takes the lower
     * branch and loses #20, coming out as ':'. The original has always
     * done this; it is kept. */
    if (key >= 0x5Au) return (uint8_t)(key - 0x20u);
    if (key >= 0x41u) return (uint8_t)(key + 0x80u);
    return key;
}

int bn_scores_load(BN_Scores *s, const char *path)
{
    unsigned char buf[BN_SCORES_FILE];
    FILE *f;
    size_t n;

    if (!s) return 0;
    bn_scores_defaults(s);
    if (!path) return 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    n = fread(buf, 1u, sizeof buf, f);
    fclose(f);
    if (n != sizeof buf) return 0;
    if (!bn_scores_decode(s, buf, (unsigned)n)) {
        bn_scores_defaults(s);
        return 0;
    }
    return 1;
}

int bn_scores_save(const BN_Scores *s, const char *path)
{
    unsigned char buf[BN_SCORES_FILE];
    FILE *f;
    size_t n;

    if (!s || !path) return 0;
    bn_scores_encode(s, buf);
    f = fopen(path, "wb");
    if (!f) return 0;
    n = fwrite(buf, 1u, sizeof buf, f);
    fclose(f);
    return n == sizeof buf;
}
