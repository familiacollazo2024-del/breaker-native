#ifndef BN_SCORES_H
#define BN_SCORES_H
/* The high score table of TELA_RECORDES (B121) and the SCORES.BRK file.
 *
 * REC_SALVA (9426) writes two blocks of 128 bytes straight from
 * REC_ASSINATURA (#927F), so the file is a 256-byte image of the
 * program's own memory:
 *
 *   offset  0  REC_ASSINATURA, two bytes
 *   offset  2  REC_PONTOS, nine 16-bit little-endian entries; [0] is the
 *              #FFFF the insertion walks up to, [1]..[7] are the table
 *   offset 18  REC_NOMES, eight 16-bit pointers into the same image
 *   offset 50  the seven name records, sixteen bytes apart: capacity,
 *              length, then the characters
 *
 * REC_PONTOS has only eight slots, so writing [8] lands on REC_NOMES[0].
 * The original does exactly that on every insertion that starts at slot 7,
 * and the disk's own SCORES.BRK carries the result: offset 18 holds 196,
 * the score that was last in the table, where a pointer should be. It is
 * never read back as one - the table is drawn from slots 1 to 7 - so this
 * port writes the same value there, and a file it saves is one the
 * original would load.
 *
 * Characters are stored the way LE_NOME (A4A1) leaves them, which is what
 * bn_font_text_code reads: a capital carries bit 7, anything else has had
 * #20 taken off. */
#include <stdint.h>

#define BN_SCORES_SLOTS     7u
#define BN_SCORES_NAME_CAP  14u    /* the capacity byte of every record */
#define BN_SCORES_NAME_MAX  12u    /* what TELA_RECORDES passes to LE_NOME */
#define BN_SCORES_FILE      256u
#define BN_SCORES_FILENAME  "SCORES.BRK"

typedef struct {
    uint8_t  signature[2];
    /* [0] is the sentinel, [1]..[7] the table, [8] the slot the original
     * overruns into. */
    uint16_t points[BN_SCORES_SLOTS + 2u];
    uint8_t  name_len[BN_SCORES_SLOTS + 1u];
    uint8_t  name[BN_SCORES_SLOTS + 1u][BN_SCORES_NAME_CAP];
} BN_Scores;

/* The table the original disk ships with. */
void bn_scores_defaults(BN_Scores *s);

/* Read a 256-byte SCORES.BRK. Returns 0 if it is not one. */
int  bn_scores_decode(BN_Scores *s, const uint8_t *file, unsigned len);

/* Write one, 256 bytes. */
void bn_scores_encode(const BN_Scores *s, uint8_t *file);

/* B168-B1FD: walk up from slot 7 while the new score beats what is there,
 * shifting entries down, and leave the new one in place with an empty
 * name. Returns the slot it took, or 0 when the score did not make the
 * table - which is what REC_POSICAO >= 8 means at B284. */
uint8_t bn_scores_insert(BN_Scores *s, uint16_t points);

/* A5(41)-A564: the case fold LE_NOME puts a typed key through. Capitals
 * A-Y gain #80; everything from #5A up loses #20; the rest is left alone.
 * 'Z' falls on the wrong side of that boundary in the original and comes
 * out as ':' - reproduced here, because it is what the game does. */
uint8_t bn_scores_fold_key(uint8_t key);

/* Read the file, or fall back to the table the disk ships when it is not
 * there or is not one. Returns 1 when the file was read. */
int bn_scores_load(BN_Scores *s, const char *path);

/* Write it. Returns 1 when all 256 bytes went down. */
int bn_scores_save(const BN_Scores *s, const char *path);

#endif
