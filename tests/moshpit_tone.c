/* SPDX-License-Identifier: GPL-3.0-only */
/* MOSHPIT tone renders: every riff preset on a held E power chord (or E2 alone, mono) and on 16th chugs at 160 BPM,
 * with its INSERT and without:  build/host/moshpit_tone OUT_DIR   writes <preset>_<wet|dry>.wav (a listening and
 * analysis aid; tools/moshpit_tone.py measures them). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int32_t ob[2 * CTL];
static const char *RIFF[][2] = {{"ANALOG", "CHUG"}, {"ANALOG", "METAL LEAD"}, {"ANALOG", "DJENT"},
                                {"ANALOG", "DOOM"}, {"ANALOG", "TREMOLO"}, {"TRIO", "GROWL BASS"},
                                {"FM6", "FM GROWL"}};

static uint32_t eidx(const char *n)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 99;
}
static uint32_t pidx(uint32_t e, const char *n)
{
    uint32_t k;
    for (k = 0; k < ENGINES[e]->npresets; k++)
        if (str_eq(ENGINES[e]->presets[k].name, n))
            return k;
    return 999;
}
static void rblk(FILE *w, uint32_t n)
{
    uint32_t i;
    while (n--) {
        mix_block(ob, CTL);
        for (i = 0; i < CTL; i++)
            wav_put(w, ob[2 * i], ob[2 * i + 1]);
    }
}
static void reset(uint32_t e, uint32_t pi)
{
    uint32_t k;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    memset(&pf, 0, sizeof pf);
    memset(ins, 0, sizeof ins);
    for (k = 0; k < NTRK; k++)
        pf.mg[k] = 32768;
    lim_env = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    rng_state = 0x1234567u;
    song.playing = 0;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : e, k ? 0u : pi);
    song.sel = 0;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    uint32_t r, wet;
    for (r = 0; r < sizeof RIFF / sizeof RIFF[0]; r++)
        for (wet = 0; wet < 2; wet++) {
            uint32_t e = eidx(RIFF[r][0]), pi, k, blk16 = (FS * 60u / 160u / 4u) / CTL;
            char fn[512], nm[64];
            FILE *w;
            track_t *t = &trk[0];
            if (e == 99 || (pi = pidx(e, RIFF[r][1])) == 999) {
                printf("missing %s\n", RIFF[r][1]);
                return 1;
            }
            for (k = 0; RIFF[r][1][k]; k++)
                nm[k] = RIFF[r][1][k] == ' ' ? '_' : RIFF[r][1][k];
            nm[k] = 0;
            snprintf(fn, sizeof fn, "%s/%s_%s.wav", dir, nm, wet ? "wet" : "dry");
            w = fopen(fn, "wb");
            wav_hdr(w, (FS * 2u / CTL + 32u * blk16 + FS / 2u / CTL) * CTL);
            reset(e, pi);
            if (!wet)
                t->p[P_ITYPE] = 0;
            if (t->p[P_VOICE] == V_POLY) {
                trk_note_on(t, 40, 110);
                trk_note_on(t, 47, 110);
                trk_note_on(t, 52, 110);
            } else
                trk_note_on(t, 40, 110);
            rblk(w, FS * 2u / CTL);
            trk_note_off(t, 40);
            trk_note_off(t, 47);
            trk_note_off(t, 52);
            for (k = 0; k < 32u; k++) {                 /* 16th chugs, an accent and a fifth every bar */
                uint8_t n = (k % 16u == 14u) ? 47 : 40;
                trk_note_on(t, n, (k & 3u) ? 95 : 120);
                rblk(w, blk16 * 2u / 3u);
                trk_note_off(t, n);
                rblk(w, blk16 - blk16 * 2u / 3u);
            }
            rblk(w, FS / 2u / CTL);
            fclose(w);
        }
    printf("tone: ok\n");
    return 0;
}
