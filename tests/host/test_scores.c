/* The high score table of TELA_RECORDES (B121) and the SCORES.BRK the
 * original disk ships, byte for byte. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_scores.h"
#include "bn_font_text.h"

/* analysis/reference/original_disk/SCORES.BRK */
static const unsigned char disk_file[BN_SCORES_FILE] = {
#include "scores_brk.inc"
};

static void name_of(const BN_Scores *s, unsigned slot, char *out)
{
    unsigned i;
    for (i = 0; i < s->name_len[slot] && i < BN_SCORES_NAME_CAP; ++i)
        out[i] = (char)bn_font_text_code(s->name[slot][i]);
    out[i] = '\0';
}

int main(void)
{
    BN_Scores s, t;
    unsigned char out[BN_SCORES_FILE];
    char name[BN_SCORES_NAME_CAP + 1];
    uint8_t slot;
    unsigned i;

    /* The disk's own file decodes to the table it shows. */
    assert(bn_scores_decode(&s, disk_file, sizeof disk_file));
    assert(s.signature[0] == 0x31u && s.signature[1] == 0xD4u);
    assert(s.points[0] == 0xFFFFu);
    assert(s.points[1] == 2900u);   /* 29000 on screen: the scores are /10 */
    assert(s.points[2] == 1520u);
    assert(s.points[3] == 1083u);
    assert(s.points[4] == 355u);
    assert(s.points[5] == 349u);
    assert(s.points[6] == 257u);
    assert(s.points[7] == 217u);

    name_of(&s, 2, name); assert(strcmp(name, "Loves") == 0);
    name_of(&s, 3, name); assert(strcmp(name, "MSX") == 0);
    name_of(&s, 6, name); assert(strcmp(name, "and") == 0);
    name_of(&s, 7, name); assert(strcmp(name, "Boobies") == 0);

    /* And re-encodes to the same 256 bytes, the overrun at REC_NOMES[0]
     * included - offset 18 holds 196, the score that fell off the table,
     * not a pointer. */
    bn_scores_encode(&s, out);
    assert(out[18] == 0xC4u && out[19] == 0x00u);
    for (i = 0; i < BN_SCORES_FILE; ++i)
        assert(out[i] == disk_file[i]);

    /* The table the port starts from is that same file. */
    bn_scores_defaults(&t);
    bn_scores_encode(&t, out);
    for (i = 0; i < BN_SCORES_FILE; ++i)
        assert(out[i] == disk_file[i]);

    /* A score below the last one does not make the table. */
    bn_scores_defaults(&s);
    assert(bn_scores_insert(&s, 100u) == 0u);
    assert(s.points[7] == 217u);

    /* One between two entries takes its place and pushes the rest down,
     * and arrives with no name. */
    bn_scores_defaults(&s);
    slot = bn_scores_insert(&s, 400u);
    assert(slot == 4u);
    assert(s.points[3] == 1083u);
    assert(s.points[4] == 400u);
    assert(s.points[5] == 355u);
    assert(s.points[6] == 349u);
    assert(s.points[7] == 257u);
    assert(s.name_len[4] == 0u);
    name_of(&s, 5, name); assert(strcmp(name, "Music") == 0);
    name_of(&s, 3, name); assert(strcmp(name, "MSX") == 0);

    /* The best score of all takes slot 1 and the old leader slides to 2. */
    bn_scores_defaults(&s);
    slot = bn_scores_insert(&s, 9999u);
    assert(slot == 1u);
    assert(s.points[1] == 9999u);
    assert(s.points[2] == 2900u);
    name_of(&s, 2, name); assert(strcmp(name, "TFHFony") == 0);
    assert(s.name_len[1] == 0u);

    /* Equal to the last entry is not better than it. */
    bn_scores_defaults(&s);
    assert(bn_scores_insert(&s, 217u) == 0u);

    /* LE_NOME's case fold, and the letter it gets wrong. */
    assert(bn_scores_fold_key('A') == 0xC1u);
    assert(bn_font_text_code(bn_scores_fold_key('A')) == 'A');
    assert(bn_font_text_code(bn_scores_fold_key('Y')) == 'Y');
    assert(bn_font_text_code(bn_scores_fold_key('a')) == 'a');
    assert(bn_font_text_code(bn_scores_fold_key('z')) == 'z');
    assert(bn_font_text_code(bn_scores_fold_key('5')) == '5');
    assert(bn_font_text_code(bn_scores_fold_key(' ')) == ' ');
    /* 'Z' is #5A, and A544 tests ">= #5A" before the capital branch. */
    assert(bn_font_text_code(bn_scores_fold_key('Z')) == ':');

    /* A name survives a save and a load. */
    bn_scores_defaults(&s);
    slot = bn_scores_insert(&s, 5000u);
    s.name_len[slot] = 3u;
    s.name[slot][0] = bn_scores_fold_key('A');
    s.name[slot][1] = bn_scores_fold_key('n');
    s.name[slot][2] = bn_scores_fold_key('a');
    bn_scores_encode(&s, out);
    assert(bn_scores_decode(&t, out, sizeof out));
    assert(t.points[slot] == 5000u);
    name_of(&t, slot, name);
    assert(strcmp(name, "Ana") == 0);

    printf("test_scores                       ok\n");
    return 0;
}
