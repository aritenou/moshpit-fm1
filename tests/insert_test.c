/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the per-track INSERT (1.5, Discussions #78 and #177; src/fx.c track_insert), on the real sources:
 *   build/host/insert_test [DEMO_DIR]      (run_tests.sh builds and runs it; demos in build/insert_demo/)
 * 1. bit for bit: TYPE OFF with any A B C MIX, and MIX 0 of every type, render the phrases the defaults render (POLY,
 *    SPREAD, the sends' tails); MIX 100 % of every type changes them.
 * 2. each TYPE on a chord and on 8 loud voices, A B C at their corners: no DC (its mean against the input's), bounded,
 *    MIX 0 = the input bit for bit (nothing runs), MIX 100 % = the wet: MIX 50 % is exactly halfway between the dry
 *    and it (the effect's state does not depend on MIX).
 * 3. MIX glides (2.9 ms both ways), a TYPE change fades out, switches, fades in; MIX and TYPE as automation and as a
 *    step's lock on a playing pattern.
 * 4. stored: a project round trip (FUN10, 111 parameters with 1.5's TYPE and ESYNC, 114 with 1.8's AFTERTOUCH; 4 spare bytes left), a FUN10 of 104 (1.2 .. 1.4) loads the
 *    INSERT OFF; user presets of 111 and 104; the labels and values the pages show per TYPE; the page order.
 * 5. the cost per type and track (instructions / sample, host) against an 8-voice ANALOG part.
 * 6. demos (DEMO_DIR): each TYPE on a loop (acid line + drums), two bars dry, two bars with the INSERT. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif

static int bad;
static void ck(const char *what, int ok)
{
    printf("insert: %-82s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t out_buf[2 * CTL];
static uint64_t hash;
static void mixb(uint32_t n)
{
    uint32_t i, k;
    while (n--) {
        mix_block(out_buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            for (k = 0; k < 4u; k++) {
                hash ^= ((uint32_t)out_buf[i] >> (8u * k)) & 0xFFu;
                hash *= 0x100000001B3ull;
            }
    }
}

static uint32_t eng_by_name(const char *n)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 0;
}
static uint32_t preset_by_name(uint32_t e, const char *n)
{
    uint32_t k;
    for (k = 0; k < ENGINES[e]->npresets; k++)
        if (str_eq(ENGINES[e]->presets[k].name, n))
            return k;
    return 0;
}

static void fresh(uint32_t e, uint32_t pi)        /* the boot state (no FX tails), track 1 = engine e preset pi */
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
    perf_held = perf_latched = 0;
    lim_env = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    vage = 0;
    rng_state = 0x1234567u;
    mod_seed = 0x2545F491u;
    song.playing = 0;
    memset(trk, 0, sizeof trk);
    MOD_W_CLEAR();
    memset(sl, 0, sizeof sl);
    memset(&motion, 0, sizeof motion);
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : e, k ? 0u : pi);
    song.sel = 0;
    hash = 0xCBF29CE484222325ull;
}

static void set_ins(track_t *t, int32_t ty, int32_t a, int32_t b, int32_t c, int32_t mix)
{
    t->p[P_ITYPE] = (int16_t)ty;
    t->p[P_IA] = (int16_t)a;
    t->p[P_IB] = (int16_t)b;
    t->p[P_IC] = (int16_t)c;
    t->p[P_IMIX] = (int16_t)mix;
}

/* ------------------------------------------------------------------ 1 --- */
static int32_t ph_ty = -1, ph_a, ph_b, ph_c, ph_mix, ph_sprd;
/* the hash of a phrase on track 1 (ANALOG SOFT PAD, POLY, the preset's sends) in a fork()ed child: the INSERT as ph_*
 * says (ph_ty -1: the defaults), SPREAD ph_sprd */
static uint64_t phrase(void)
{
    int fd[2];
    uint64_t h = 0;
    pid_t pid;
    if (pipe(fd))
        return 0;
    fflush(stdout);
    if (!(pid = fork())) {
        track_t *t = &trk[0];
        fresh(0, preset_by_name(0, "SOFT PAD"));
        t->p[P_VOICE] = V_POLY;
        t->p[P_SPRD] = (int16_t)ph_sprd;
        if (ph_ty >= 0)
            set_ins(t, ph_ty, ph_a, ph_b, ph_c, ph_mix);
        trk_note_on(t, 48, 100);
        trk_note_on(t, 55, 70);
        trk_note_on(t, 64, 120);
        mixb(FS / 2u / CTL);
        trk_note_on(t, 72, 90);
        mixb(FS / 4u / CTL);
        trk_note_off(t, 48);
        trk_note_off(t, 55);
        trk_note_off(t, 64);
        trk_note_off(t, 72);
        mixb(FS / CTL);
        h = hash;
        if (write(fd[1], &h, sizeof h) != sizeof h)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != sizeof h)
        h = 0;
    close(fd[0]);
    waitpid(pid, 0, 0);
    return h;
}
static void test_identity(void)
{
    uint64_t h0, h;
    int32_t ty, sp;
    int ok0 = 1, okw = 1;
    for (sp = 0; sp <= 64; sp += 64) {
        ph_sprd = sp;
        ph_ty = -1;
        h0 = phrase();
        ph_ty = IT_OFF; ph_a = 1; ph_b = 2; ph_c = 3; ph_mix = 50;
        ck(sp ? "SPREAD 64: TYPE OFF with A B C MIX set renders the defaults' phrase bit for bit"
              : "TYPE OFF with A B C MIX set renders the defaults' phrase bit for bit", phrase() == h0);
        for (ty = 1; ty < IT_N; ty++) {
            ph_ty = ty; ph_a = 127; ph_b = 127; ph_c = 127; ph_mix = 0;
            ok0 &= phrase() == h0;
            ph_mix = 127;
            h = phrase();
            okw &= h != h0 && h;
        }
    }
    ck("MIX 0 of every TYPE (POLY, SPREAD 64): bit for bit the defaults (nothing runs)", ok0);
    ck("MIX 100 % of every TYPE: the phrase changes", okw);
    ph_sprd = 0;
    {   /* review 1.5: TYPE OFF while the part is silent (its tail run out) leaves no INSERT state for the next note */
        track_t *t = &trk[0];
        fresh(0, preset_by_name(0, "SOFT PAD"));
        set_ins(t, IT_FLANGER, 64, 64, 64, 127);
        trk_note_on(t, 60, 100);
        mixb(FS / 4u / CTL);
        trk_note_off(t, 60);
        mixb(4u * FS / CTL);                          /* silent, the tail run out */
        int stale = ins[0].w != 0 && t->ins_run;
        t->p[P_ITYPE] = IT_OFF;
        mixb(1);
        ck("TYPE OFF while silent: the INSERT at rest at once (no stale fade on the next note)",
           stale && !ins[0].w && !t->ins_run);
    }
}

/* ------------------------------------------------------------------ 2 --- */
#define NS (2u * FS / CTL * CTL)                      /* two seconds, whole blocks: the last FS samples are 1 s */
static int32_t sig_in[NS], sig_a[NS], sig_b[NS];
static void make_sig(uint32_t voices)             /* saws, 24000 each (a voice's level), a chord's pitches */
{
    static const double HZ[8] = {110.0, 139.0, 165.0, 220.0, 277.0, 330.0, 440.0, 554.0};
    uint32_t i, v;
    for (i = 0; i < NS; i++) {
        double s = 0;
        for (v = 0; v < voices; v++) {
            double ph = fmod(i * HZ[v] / FS + v * 0.37, 1.0);
            s += (ph * 2.0 - 1.0) * 24000.0;
        }
        sig_in[i] = (int32_t)s;
    }
}
/* the input through track 1's INSERT from rest into out */
static void run_ins(int32_t ty, int32_t a, int32_t b, int32_t c, int32_t mix, int32_t *out)
{
    track_t *t = &trk[0];
    uint32_t i;
    memset(ins, 0, sizeof ins);
    set_ins(t, ty, a, b, c, mix);
    memcpy(out, sig_in, sizeof sig_in);
    for (i = 0; i < NS; i += CTL)
        track_insert(t, out + i, CTL);
}
static void test_types(void)
{
    static const int16_t COR[3] = {0, 64, 127};
    uint32_t nv, ty, ia, ib, ic, i;
    printf("insert: the types on 3 and 8 saws (peak in 72000 / 192000), A B C at 0 64 127 (27 settings), MIX 100 %%:\n");
    for (ty = 1; ty < IT_N; ty++) {
        int32_t pk[2] = {0, 0};
        double dc[2] = {0, 0};
        int same0 = 1, lin = 1, diff = 0;
        for (nv = 3; nv <= 8; nv += 5) {
            uint32_t s = nv == 8;
            make_sig(nv);
            for (ia = 0; ia < 3u; ia++)
                for (ib = 0; ib < 3u; ib++)
                    for (ic = 0; ic < 3u; ic++) {
                        double sy = 0, sx = 0;
                        /* (CRUSH: against the input held at its RATE, as it samples it: the mean of 689 samples a
                         * second of the saws is not theirs, the held one's is the reference) */
                        uint32_t hold = ty == IT_CRUSH ? INS_HOLD[COR[ib] >> 3] : 1u;
                        run_ins((int32_t)ty, COR[ia], COR[ib], COR[ic], 127, sig_a);
                        for (i = 0; i < NS; i++) {
                            int32_t m = sig_a[i] < 0 ? -sig_a[i] : sig_a[i];
                            pk[s] = m > pk[s] ? m : pk[s];
                            diff |= sig_a[i] != sig_in[i];
                            if (i >= NS - FS) {
                                sy += sig_a[i];
                                sx += sig_in[i / hold * hold];
                            }
                        }
                        sy = fabs((sy - sx) / FS);
                        if (ty != IT_CRUSH || ia || ib)         /* (1 bit at 689 Hz: 689 coarse errors a second do */
                            dc[s] = sy > dc[s] ? sy : dc[s];    /* not average out in 1 s; the odd check below) */
                        if (ia == 1 && ic != 1) {           /* MIX 50 % halfway, MIX 0 the input */
                            run_ins((int32_t)ty, COR[ia], COR[ib], COR[ic], 64, sig_b);
                            for (i = SL_RAMP; i < NS; i++) {
                                int32_t want = sig_in[i] + mulq16(sig_a[i] - sig_in[i], 64u * 258u * 2u);
                                lin &= abs(sig_b[i] - want) <= 1;
                            }
                            run_ins((int32_t)ty, COR[ia], COR[ib], COR[ic], 0, sig_b);
                            same0 &= !memcmp(sig_b, sig_in, sizeof sig_in) && !ins[0].w;
                        }
                    }
        }
        printf("insert:   %-5s peak 3 saws %6d, 8 saws %6d; worst DC (mean against the input's) %5.1f / %5.1f\n",
               N_ITYPE[ty], pk[0], pk[1], dc[0], dc[1]);
        {
            char w[96];
            snprintf(w, sizeof w, "%s: no DC (< 0.5 %% of a voice's full scale), bounded (< 1.5 x the input, LEVEL +7.5 dB)",
                     N_ITYPE[ty]);
            ck(w, dc[0] < 164.0 && dc[1] < 164.0 && pk[0] < 120000 && pk[1] < 288000);
            snprintf(w, sizeof w, "%s: MIX 0 the input bit for bit, MIX 50 %% halfway to MIX 100 %% (the wet), it acts",
                     N_ITYPE[ty]);
            ck(w, same0 && lin && diff);
        }
    }
    {   /* CRUSH's steps are odd: -x gives minus what x gives (but at an exact half step, which rounds up), every BITS */
        int ok = 1;
        int32_t v, a;
        for (a = 0; a < 128; a += 8)
            for (v = -140000; v <= 140000; v += 7) {
                uint32_t sh = ins_bits_sh(a);
                int32_t half = sh && !((v + (1 << (sh - 1u))) & ((1 << sh) - 1));
                ok &= half || ins_shape(IT_CRUSH, -v, sh) == -ins_shape(IT_CRUSH, v, sh);
            }
        ck("CRUSH: its steps are odd (no offset) at every BITS", ok);
    }
}

/* ------------------------------------------------------------------ 3 --- */
static void test_glide(void)
{
    track_t *t = &trk[0];
    int32_t w1, w4, wm;
    uint32_t i;
    int ok;
    make_sig(3);
    fresh(0, 0);
    set_ins(t, IT_SOFT, 64, 96, 96, 127);
    memcpy(sig_a, sig_in, sizeof sig_in);
    track_insert(t, sig_a, CTL);
    w1 = ins[0].w;
    for (i = 1; i < 4u; i++)
        track_insert(t, sig_a + i * CTL, CTL);
    w4 = ins[0].w;
    ck("MIX 0 -> 100 %: the wet share glides in over 2.9 ms (128 samples)", w1 == CTL * SL_SLOPE && w4 == 32768);
    t->p[P_IMIX] = 0;
    track_insert(t, sig_a + 4u * CTL, CTL);
    wm = ins[0].w;
    for (i = 5; i < 9u; i++)
        track_insert(t, sig_a + i * CTL, CTL);
    ck("  and out again; then nothing runs (the input as it is)", wm == 32768 - CTL * SL_SLOPE && !ins[0].w &&
       !memcmp(sig_a + 8u * CTL, sig_in + 8u * CTL, CTL * sizeof(int32_t)));
    /* a TYPE change while it plays: SOFT fades out, FLANG fades in from rest */
    t->p[P_IMIX] = 127;
    for (i = 9; i < 16u; i++)
        track_insert(t, sig_a + i * CTL, CTL);
    t->p[P_ITYPE] = IT_FLANGER;
    ok = ins[0].type == IT_SOFT;
    for (i = 16; i < 20u; i++) {
        track_insert(t, sig_a + i * CTL, CTL);
        ok &= i < 19u ? ins[0].type == IT_SOFT && ins[0].w > 0 : 1;
    }
    track_insert(t, sig_a + 20u * CTL, CTL);
    ok &= ins[0].type == IT_FLANGER && ins[0].w == CTL * SL_SLOPE;
    for (i = 21; i < 24u; i++)
        track_insert(t, sig_a + i * CTL, CTL);
    {   /* no click: the largest step of the output over the change against the input's own */
        int32_t jmp = 0, jin = 0;
        for (i = 16u * CTL; i < 24u * CTL; i++) {
            if (i > 16u * CTL) {
                int32_t a = abs(sig_a[i] - sig_a[i - 1]), b = abs(sig_in[i] - sig_in[i - 1]);
                jmp = a > jmp ? a : jmp;
                jin = b > jin ? b : jin;
            }
        }
        ck("a TYPE change: the old one fades out, the new one starts from rest and fades in, no jump past the saws'",
           ok && jmp <= jin + jin / 4);
    }
}

/* MIX and TYPE on a playing pattern: MIX automation (0 at step 1, 100 % at step 9), a TYPE lock (CRUSH on step 5) */
static void test_motion(void)
{
    track_t *t = &trk[0];
    uint32_t i, k, step_s = 0;
    int ok_a = 1, ok_l = 1, seen_c = 0, seen_back = 0, seen_w = 0;
    static const uint8_t NOTE[1] = {48};
    fresh(0, preset_by_name(0, "SAW LEAD"));
    set_ins(t, IT_FOLD, 90, 96, 96, 0);
    for (i = 0; i < 16u; i++)
        put_step(t, i, 1, NOTE, ST_NOTE, 0);
    t->p[P_SLEN] = 16;
    t->seq_active = 1;
    ok_a &= !motion_set_event(t, 0, P_IMIX, 0) && !motion_set_event(t, 8, P_IMIX, 127);
    ok_l &= !motion_set_lock(t, 4, P_ITYPE, IT_CRUSH);
    seq_start();
    for (k = 0; k < 2750u; k++) {                       /* 16 steps of 172.3 blocks (1/16 at 120 BPM), not again */
        uint32_t idx;
        mixb(1);
        idx = t->seq_idx;
        if (idx < 8u)
            ok_a &= t->p[P_IMIX] == 0 && !ins[0].w;
        else if (idx < 16u && t->p[P_IMIX] == 127) {
            if (!step_s)
                step_s = k;
            if (k >= step_s + 4u)
                seen_w |= ins[0].w == 32768;
        }
        if (idx == 4u)
            seen_c |= t->p[P_ITYPE] == IT_CRUSH;
        if (idx == 5u)
            seen_back |= t->p[P_ITYPE] == IT_FOLD;
        ok_l &= idx == 4u || t->p[P_ITYPE] == IT_FOLD;
    }
    seq_stop();
    ck("MIX as automation: 0 on steps 1..8 (nothing runs), 100 % from step 9, the wet share there 4 blocks on",
       ok_a && step_s && seen_w);
    ck("TYPE as a step's lock: CRUSH on step 5 only, FOLD before and after", ok_l && seen_c && seen_back);
}

/* ------------------------------------------------------------------ 4 --- */
static void test_stored(void)
{
    static project_t a, b;
    static project_store_t st;
    up_rec_t r;
    int16_t v[P_COUNT], def[P_COUNT];
    uint32_t i, k;
    int ok;
    fresh(0, 0);
    for (k = 0; k < NTRK; k++)
        set_ins(&trk[k], (int32_t)(k * 2u + 1u), (int32_t)(10 + k), (int32_t)(20 + k), (int32_t)(30 + k), (int32_t)(100 + k));
    motion_set_event(&trk[1], 3, P_IMIX, 77);
    motion_set_lock(&trk[2], 5, P_IA, 9);
    project_capture(&a);
    ok = proj_pack(&st, &a) && st.raw[66] == P_COUNT && P_COUNT == 114u && proj_import(&b, &st, sizeof st) &&
         !memcmp(&a, &b, sizeof a);
    for (k = 0; k < NTRK; k++)
        ok &= b.t[k].p[P_ITYPE] == (int16_t)(k * 2u + 1u) && b.t[k].p[P_IMIX] == (int16_t)(100 + k) &&
              b.t[k].p[P_IC] == (int16_t)(30 + k);
    ok &= 68u + NTRK * (P_COUNT + 2u + NSTEP * 9u) + sizeof(chain_config_t) + sizeof(motion_store_t) + 4u == PROJ_FM6_OFF;
    ck("project: FUN10 round trip of the INSERT (114 parameters since 1.8, its motion), 4 spare bytes before the patches", ok);
    /* user presets: a record of 111 keeps them; one of 104 (1.2 .. 1.4) gets the INSERT OFF */
    memset(&r, 0, sizeof r);
    r.used = UP_USED; r.ver = UP_VER; r.engine = 0; r.np = P_COUNT;
    for (i = 0; i < P_COUNT; i++) { up_set_value(&r, i, trk[3].p[i]); def[i] = TP[i].def; }
    up_params(&r, v, def);
    ok = v[P_ITYPE] == 7 && v[P_IA] == 13 && v[P_IMIX] == 103;
    r.np = 104;
    for (i = 0; i < 96u; i++) up_set_value(&r, i, trk[3].p[i]);
    for (i = 0; i < 8u; i++) up_set_value(&r, 96u + i, (int16_t)(40 + i));
    up_params(&r, v, def);
    ok &= v[P_ITYPE] == 0 && v[P_IA] == 64 && v[P_IB] == 96 && v[P_IC] == 96 && v[P_IMIX] == 127 && v[P_SPRD] == trk[3].p[P_SPRD] &&
          v[P_E0] == 40 && v[P_E7] == 47;
    ck("user presets: 111 parameters kept; one of 104 (1.2 .. 1.4): the INSERT OFF, its engine values in place", ok);
    /* the pages: INSERT and INSERT 2 after SLICER, the labels and values per TYPE */
    {
        uint32_t p, ps = 0, pi = 0, pi2 = 0, pd = 0;
        char val[16];
        const char *u;
        track_t *t = &trk[0];
        for (p = 0; p < NPAGES; p++) {
            if (str_eq(PAGES[p].title, "SLICER")) ps = p;
            if (str_eq(PAGES[p].title, "INSERT")) pi = p;
            if (str_eq(PAGES[p].title, "INSERT 2")) pi2 = p;
            if (str_eq(PAGES[p].title, "DLY")) pd = p;
        }
        ok = pi == ps + 1u && pi2 == pi + 1u && pd == pi2 + 1u && PAGES[pi].fam == FAM_FX && PAGES[pi].id[0] == P_ITYPE &&
             PAGES[pi2].id[0] == P_IMIX;
        set_ins(t, IT_CRUSH, 64, 96, 96, 127);
        ok &= str_eq(track_desc(t, P_IA)->label, "BITS") && str_eq(track_desc(t, P_IB)->label, "RATE") &&
              str_eq(track_desc(t, P_IC)->label, "LPF");
        param_format(track_desc(t, P_IA), 64, val, &u);
        ok &= str_eq(val, "9");
        param_format(track_desc(t, P_IB), 96, val, &u);
        ok &= str_eq(val, "11k") && str_eq(u, "Hz");
        param_format(track_desc(t, P_IB), 127, val, &u);
        ok &= str_eq(val, "44k");
        t->p[P_ITYPE] = IT_HARD;
        ok &= str_eq(track_desc(t, P_IA)->label, "DRIVE") && str_eq(track_desc(t, P_IB)->label, "TONE") &&
              str_eq(track_desc(t, P_IC)->label, "LEVEL");
        t->p[P_ITYPE] = IT_PHASER;
        ok &= str_eq(track_desc(t, P_IA)->label, "RATE") && str_eq(track_desc(t, P_IB)->label, "DEPTH") &&
              str_eq(track_desc(t, P_IC)->label, "FDBK");
        t->p[P_ITYPE] = IT_OFF;
        ok &= str_eq(track_desc(t, P_IA)->label, "INS A") && str_eq(param_desc_of(0, P_IB)->label, "INS B");
        for (i = P_ITYPE; i <= P_IMIX; i++)
            ok &= motion_param(i) && !param_kept(i);
        ck("pages: SLICER, INSERT (TYPE A B C), INSERT 2 (MIX), DLY; A B C named by TYPE; recordable; part of the sound", ok);
    }
}

/* ------------------------------------------------------------------ 5 --- */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}
/* instructions per sample of ANALOG SOFT PAD POLY, 8 voices on track 1, with its INSERT ty (and MIX 50 %, mix) */
static double cost(int32_t ty, int32_t mix)
{
    static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    track_t *t = &trk[0];
    uint32_t i, rep;
    double best = 1e30;
    fresh(0, preset_by_name(0, "SOFT PAD"));
    t->p[P_VOICE] = V_POLY;
    t->p[P_SUS] = 127;
    set_ins(t, ty, 100, 100, 100, mix);
    for (i = 0; i < 8u; i++)
        trk_note_on(t, NOTES[i], 100);
    mixb(FS / 4u / CTL);
    for (rep = 0; rep < 3u; rep++) {
        uint64_t i0 = instr_now();
        double ipc;
        mixb(FS / 2u / CTL);
        ipc = (double)(instr_now() - i0) / (FS / 2u);
        best = ipc < best ? ipc : best;
    }
    return best;
}
static void test_cost(void)
{
    double c0, c, worst = 0;
    int32_t ty;
    if (!instr_now()) {
        printf("insert: cost: no instruction counter on this host (proc_pid_rusage), skipped\n");
        return;
    }
    c0 = cost(IT_OFF, 127);
    printf("insert: cost, ANALOG SOFT PAD 8 voices on track 1: OFF %.0f instructions / sample; the INSERT adds:\n", c0);
    for (ty = 1; ty < IT_N; ty++) {
        c = cost(ty, 127) - c0;
        printf("insert:   %-5s %+5.1f (%+.1f %%)", N_ITYPE[ty], c, c * 100 / c0);
        worst = c > worst ? c : worst;
        c = cost(ty, 64) - c0;
        printf(", MIX 50 %% %+5.1f\n", c);
        worst = c > worst ? c : worst;
    }
    c = cost(IT_PHASER, 0) - c0;
    printf("insert:   PHASR at MIX 0 %+5.1f (a test per block)\n", c);
    ck("cost: MIX 0 next to nothing; every TYPE a fixed cost per track below 10 % of an 8-voice part",
       worst < c0 * 0.10 && c < c0 * 0.005);
}

/* ------------------------------------------------------------------ 6 --- */
static FILE *demo_open(const char *dir, const char *name, uint32_t frames)
{
    char path[512];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.wav", dir, name);
    f = fopen(path, "wb");
    if (f)
        wav_hdr(f, frames);
    return f;
}
/* the loop: track 1 an acid line (ANALOG ACID .. its first preset as the factory sets it), track 2 DRUM (kick, snare,
 * hats); the INSERT on both from bar 3 */
static int demos(const char *dir)
{
    static const uint8_t LINE[16] = {36, 36, 48, 36, 0, 39, 36, 46, 36, 0, 48, 43, 36, 39, 0, 41};
    static const uint8_t SET[IT_N][4] = {{0}, {100, 90, 96, 127}, {90, 100, 92, 127}, {70, 110, 100, 127},
                                         {110, 80, 106, 127}, {40, 72, 90, 127}, {50, 127, 100, 127},
                                         {40, 127, 110, 127}, {60, 110, 30, 127},
                                         {110, 88, 88, 127}};   /* MOSHPIT: AMP */
    uint32_t ty, i, n = 0, bars = 4u, frames = bars * 4u * FS / 2u / CTL * CTL;   /* 120 BPM: a bar 2 s */
    for (ty = 1; ty < IT_N; ty++) {
        char name[32];
        FILE *f;
        uint32_t k;
        fresh(0, 0);
        host_preset(&trk[1], ENGI_DRUM, 0);
        for (i = 0; i < 16u; i++) {
            uint8_t nt = LINE[i];
            put_step(&trk[0], i, nt ? 1u : 0u, &nt, nt ? ST_NOTE : ST_REST, (i % 4u) == 2u ? SF_ACCENT : 0u);
            put_step(&trk[1], i, 0, 0, ST_NOTE, 0);
            trk[1].step[i].hit = (uint8_t)((i % 4u == 0u ? 1u : 0u) | (i % 8u == 4u ? 2u : 0u) | (i % 2u == 0u ? 8u : 0u));
            trk[1].step[i].vel = 100;
        }
        trk[0].p[P_SLEN] = trk[1].p[P_SLEN] = 16;
        trk[0].seq_active = trk[1].seq_active = 1;
        trk[0].p[P_REV] = trk[1].p[P_REV] = 20;
        snprintf(name, sizeof name, "%d_%s", ty, N_ITYPE[ty]);
        for (k = 0; name[k]; k++)
            name[k] = (char)(name[k] >= 'A' && name[k] <= 'Z' ? name[k] + 32 : name[k]);
        if (!(f = demo_open(dir, name, frames)))
            continue;
        seq_start();
        for (k = 0; k < frames / CTL; k++) {
            if (k == frames / CTL / 2u)
                for (i = 0; i < 2u; i++)
                    set_ins(&trk[i], (int32_t)ty, SET[ty][0], SET[ty][1], SET[ty][2], SET[ty][3]);
            mixb(1);
            for (i = 0; i < CTL; i++)
                wav_put(f, out_buf[2u * i], out_buf[2u * i + 1u]);
        }
        seq_stop();
        fclose(f);
        n++;
    }
    return (int)n;
}

/* MOSHPIT: AMP's one-table curve against its two stages computed in full, over the whole driven range */
static void test_amp_table(void)
{
    int32_t v, worst = 0, b0 = softclip(6000);
    amp_build();
    for (v = -300000; v <= 300000; v += 7) {
        int32_t y = softclip(v), d;
        y = softclip(y * 3 + 6000) - b0;
        y -= y >> 2;
        d = amp_curve(v) - y;
        d = d < 0 ? -d : d;
        worst = d > worst ? d : worst;
    }
    printf("insert:   AMP table vs the two stages: worst %d LSB\n", (int)worst);
    ck("AMP: the one-table curve within 4 LSB of the two stages (the same sound, a third of the work)", worst <= 4);
}

/* MOSHPIT KICK DUCK: a kick (drum_kicks) takes about 4 dB off AMP's sound at once, back within ~0.3 s; no kick, no
 * change; another TYPE never ducks */
static double rms_at(const int32_t *b, uint32_t from, uint32_t len)
{
    double e = 0;
    uint32_t i;
    for (i = from; i < from + len; i++)
        e += (double)b[i] * b[i];
    return sqrt(e / len);
}
static void test_kick_duck(void)
{
    track_t *t = &trk[0];
    uint32_t i, k0 = FS / CTL / 2u, win = 441u;          /* the kick half a second in; 10 ms windows */
    double pre, dip, after, soft_pre, soft_dip;
    make_sig(3);
    fresh(0, 0);
    set_ins(t, IT_AMP, 100, 88, 88, 127);
    memcpy(sig_a, sig_in, sizeof sig_in);
    for (i = 0; i < NS / CTL; i++) {
        if (i == k0)
            drum_kicks++;
        track_insert(t, sig_a + i * CTL, CTL);
    }
    pre = rms_at(sig_a, k0 * CTL - win, win);
    dip = rms_at(sig_a, k0 * CTL + CTL, win);
    after = rms_at(sig_a, k0 * CTL + FS / 3u, win);
    printf("insert:   KICK DUCK: %.1f dB just after the kick, %.1f dB 0.33 s later\n", 20 * log10(dip / pre),
           20 * log10(after / pre));
    fresh(0, 0);
    set_ins(t, IT_SOFT, 100, 88, 88, 127);
    memcpy(sig_b, sig_in, sizeof sig_in);
    for (i = 0; i < NS / CTL; i++) {
        if (i == k0)
            drum_kicks++;
        track_insert(t, sig_b + i * CTL, CTL);
    }
    soft_pre = rms_at(sig_b, k0 * CTL - win, win);
    soft_dip = rms_at(sig_b, k0 * CTL + CTL, win);
    ck("KICK DUCK: AMP dips 3..5 dB on a kick, back within 1 dB after 0.33 s; SOFT does not duck",
       20 * log10(dip / pre) < -3.0 && 20 * log10(dip / pre) > -5.0 && fabs(20 * log10(after / pre)) < 1.0 &&
       fabs(20 * log10(soft_dip / soft_pre)) < 0.5);
}

/* MOSHPIT GLUE (MENU > AUDIO > GLUE): below -14 dBFS only the +3 dB makeup; 4 dB over it, 2:1 takes 2 dB and the
 * makeup gives 3 back (+1 dB); OFF, the master as before (gain 0 dB) */
static double glue_run(int on, double dbfs)
{
    static int32_t o[FS];
    uint32_t i, b;
    double amp = 32768.0 * pow(10.0, dbfs / 20.0), ein = 0, eout = 0;
    fx_glue = (uint8_t)on;
    glue_env = 0;
    glue_g14 = 16384;
    for (b = 0; b < FS / CTL; b++) {
        if (fx_glue)
            glue_gain();
        for (i = 0; i < CTL; i++) {
            uint32_t k = b * CTL + i;
            int32_t x = (int32_t)(amp * sin(2.0 * 3.14159265358979 * 220.0 * k / FS)), l = x, r = x;
            master_out(&l, &r);
            o[k] = l;
            if (k >= FS * 3u / 4u) {
                ein += (double)x * x;
                eout += (double)l * l;
            }
        }
    }
    fx_glue = 0;
    return 10.0 * log10(eout / ein);
}
static void test_glue(void)
{
    double lo = glue_run(1, -26.0), hi = glue_run(1, -10.0), off = glue_run(0, -10.0);
    printf("insert:   GLUE: %+.2f dB at -26 dBFS, %+.2f dB at -10 dBFS; OFF %+.2f dB\n", lo, hi, off);
    ck("GLUE: +3 dB below -14 dBFS (makeup), about +1 dB 4 dB above (2:1), OFF as before",
       fabs(lo - 3.0) < 0.5 && fabs(hi - 1.0) < 1.0 && fabs(off) < 0.3);
}

/* MOSHPIT: the riff bank (ANALOG CHUG .. TREMOLO, TRIO GROWL BASS) loads with AMP on its INSERT at full MIX, its
 * GAIN TONE LEVEL as the preset has them; a preset without one leaves the INSERT OFF */
static void test_preset_amp(void)
{
    uint32_t e, pi, with = 0, ok = 1;
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; ENGINES[e] && pi < ENGINES[e]->npresets; pi++) {
            const preset_t *p = &ENGINES[e]->presets[pi];
            fresh(e, pi);
            if (p->ins[0]) {
                with++;
                ok &= trk[0].p[P_ITYPE] == IT_AMP && trk[0].p[P_IA] == p->ins[1] && trk[0].p[P_IB] == p->ins[2] &&
                      trk[0].p[P_IC] == p->ins[3] && trk[0].p[P_IMIX] == 127;
            } else
                ok &= trk[0].p[P_ITYPE] == IT_OFF;
        }
    printf("insert:   %u presets with AMP on their INSERT\n", (unsigned)with);
    ck("presets: the riff bank loads AMP (its GAIN TONE LEVEL, MIX full); the others leave the INSERT OFF",
       ok && with >= 7u);
}

/* MOSHPIT demos: the riff bank, the METAL KIT and BEAT's library together, a WAV each (the test-renders artifact) */
static const tl_beat_t *beat_named(const char *n)
{
    uint32_t k;
    for (k = 0; k < NELEM(TL_BEATS); k++)
        if (str_eq(TL_BEATS[k].name, n))
            return &TL_BEATS[k];
    return &TL_BEATS[0];
}
static void drums_from(track_t *d, const tl_beat_t *b, const uint16_t *kick)
{
    static const uint8_t LANE[6] = {DV_KICK, DV_SNARE, DV_HATC, DV_HATO, DV_TOM, DV_BELL};
    uint32_t i, k;
    for (i = 0; i < 16u; i++) {
        const uint16_t m[6] = {kick ? *kick : b->kick, b->snare, b->hatc, b->hato, b->tom, b->crash};
        uint32_t bit = 1u << i;
        put_step(d, i, 0, 0, ST_NOTE, 0);
        d->step[i].hit = 0;
        d->step[i].acc = 0;
        d->step[i].vel = 110;
        for (k = 0; k < 6u; k++)
            if (m[k] & bit) {
                d->step[i].hit |= (uint8_t)(1u << LANE[k]);
                if ((b->acc & bit) && k < 2u)
                    d->step[i].acc |= (uint8_t)(1u << LANE[k]);
            }
    }
    d->p[P_SLEN] = 16;
    d->seq_active = 1;
}
static int moshpit_demos(const char *dir)
{
    static const struct {
        const char *file, *eng, *preset, *beat;
        int16_t bpm, root;                              /* root: the riff's lowest note */
        uint16_t gate, acc;                             /* the riff's 16 steps: a note on bit k; accented */
        uint8_t chord, kick_follows;                    /* power chords (root, fifth, octave); the kick on the riff */
    } D[] = {
        {"moshpit_1_chug_gallop", "ANALOG", "CHUG", "GALLOP", 180, 40, 0xDDDD, 0x1111, 1, 0},
        {"moshpit_2_djent_riff_kick", "ANALOG", "DJENT", "RIFF KICK", 130, 35, 0x4B4B, 0x0808, 1, 1},
        {"moshpit_3_lead_blast", "ANALOG", "METAL LEAD", "BLAST BEAT", 220, 52, 0xFFFF, 0x1111, 0, 0},
        {"moshpit_4_doom_breakdown", "ANALOG", "DOOM", "BREAKDOWN", 90, 33, 0x0CCD, 0x0101, 1, 0},
        {"moshpit_5_tremolo_dbeat", "ANALOG", "TREMOLO", "D-BEAT", 200, 52, 0xFFFF, 0x0000, 0, 0},
        {"moshpit_6_growl_double_bass", "TRIO", "GROWL BASS", "DOUBLE BASS", 170, 28, 0x5555, 0x1111, 0, 0},
    };
    static const int8_t LEAD[16] = {0, 1, 4, 5, 7, 5, 4, 1, 0, 1, 4, 7, 8, 7, 5, 4};   /* E Phrygian dominant */
    uint32_t n = 0, k;
    for (k = 0; k < NELEM(D); k++) {
        char path[512];
        FILE *f;
        uint32_t e = eng_by_name(D[k].eng), i, bars = 4u, frames, b;
        track_t *r = &trk[0], *d = &trk[1];
        fresh(e, preset_by_name(e, D[k].preset));
        host_preset(d, ENGI_DRUM, preset_by_name(ENGI_DRUM, "METAL KIT"));
        song.g[G_BPM] = D[k].bpm;
        for (i = 0; i < 16u; i++) {
            uint8_t nt[3];
            uint32_t on = (D[k].gate >> i) & 1u;
            nt[0] = (uint8_t)(D[k].root + (D[k].chord ? 0 : LEAD[i]));
            nt[1] = (uint8_t)(nt[0] + 7);
            nt[2] = (uint8_t)(nt[0] + 12);
            put_step(r, i, on ? (D[k].chord ? 3u : 1u) : 0u, nt, on ? ST_NOTE : ST_REST,
                     ((D[k].acc >> i) & 1u) ? SF_ACCENT : 0u);
        }
        r->p[P_SLEN] = 16;
        r->seq_active = 1;
        drums_from(d, beat_named(D[k].beat), D[k].kick_follows ? &D[k].gate : 0);
        frames = bars * 16u * ((uint32_t)FS * 60u / (uint32_t)D[k].bpm / 4u);
        snprintf(path, sizeof path, "%s/%s.wav", dir, D[k].file);
        if (!(f = fopen(path, "wb")))
            continue;
        wav_hdr(f, frames / CTL * CTL);
        seq_start();
        {
            double e = 0, pk = 0;
            uint32_t clip = 0;
            for (b = 0; b < frames / CTL; b++) {
                mixb(1);
                for (i = 0; i < CTL; i++) {
                    int32_t l = out_buf[2u * i], rr = out_buf[2u * i + 1u];
                    double m = fabs((double)l) > fabs((double)rr) ? fabs((double)l) : fabs((double)rr);
                    wav_put(f, l, rr);
                    e += (double)l * l + (double)rr * rr;
                    pk = m > pk ? m : pk;
                    clip += m >= 32767.0;
                }
            }
            e = sqrt(e / (2.0 * (frames / CTL * CTL)));
            printf("insert:   %-28s %3d BPM: RMS %5.1f dBFS, peak %5.1f dBFS, %u clipped samples\n", D[k].file + 8,
                   D[k].bpm, 20 * log10(e / 32768.0 + 1e-9), 20 * log10(pk / 32768.0 + 1e-9), (unsigned)clip);
        }
        seq_stop();
        fclose(f);
        n++;
    }
    return (int)n;
}

/* MOSHPIT DEMO (ui_tools.c moshpit_demo, a new unit's first power-on): its tracks, sounds and steps, and that it plays
 * (rendered to moshpit_0_demo_song.wav with the other demos) */
static void test_demo_song(const char *dir)
{
    uint32_t i, b, frames, notes = 0;
    double pk = 0, e = 0;
    FILE *f = 0;
    int ok;
    fresh(0, 0);
    moshpit_demo();
    ok = str_eq(ENGINES[trk[0].eng_req]->presets[trk[0].preset].name, "CHUG") &&
         str_eq(ENGINES[trk[1].eng_req]->presets[trk[1].preset].name, "GROWL BASS") &&
         str_eq(ENGINES[trk[2].eng_req]->presets[trk[2].preset].name, "METAL LEAD") &&
         str_eq(ENGINES[trk[3].eng_req]->presets[trk[3].preset].name, "METAL KIT") && song.g[G_BPM] == 170 &&
         trk[0].p[P_ITYPE] == IT_AMP && trk[2].p[P_SCALE] == 16;
    for (i = 0; i < 16u; i++)
        notes += trk[0].step[i].n + trk[1].step[i].n + trk[2].step[i].n + (trk[3].step[i].hit != 0);
    if (dir) {
        char path[512];
        snprintf(path, sizeof path, "%s/moshpit_0_demo_song.wav", dir);
        f = fopen(path, "wb");
    }
    frames = 4u * 16u * ((uint32_t)FS * 60u / 170u / 4u) / CTL * CTL;
    if (f)
        wav_hdr(f, frames);
    seq_start();
    for (b = 0; b < frames / CTL; b++) {
        mixb(1);
        for (i = 0; i < CTL; i++) {
            double m = fabs((double)out_buf[2u * i]);
            pk = m > pk ? m : pk;
            e += m * m;
            if (f)
                wav_put(f, out_buf[2u * i], out_buf[2u * i + 1u]);
        }
    }
    seq_stop();
    if (f)
        fclose(f);
    e = sqrt(e / frames);
    printf("insert:   DEMO song: %u notes and hits a bar, RMS %.1f dBFS, peak %.1f dBFS\n", (unsigned)notes,
           20 * log10(e / 32768.0 + 1e-9), 20 * log10(pk / 32768.0 + 1e-9));
    ck("DEMO: T1 CHUG, T2 GROWL BASS, T3 METAL LEAD (PHDOM), T4 METAL KIT, 170 BPM; it plays (RMS above -30 dBFS, no full-scale peak)",
       ok && notes > 30u && e > 32768.0 * 0.0316 && pk < 32767.0);
}

/* MOSHPIT PALM MUTE (MENU > AUDIO): on an AMP track a note below 112 dies away at once; an accent rings; OFF, or
 * without AMP, as before. Returns the level 0.25 .. 0.35 s after the note, dB re full scale */
static double palm_run(int on, uint32_t vel, uint32_t preset)
{
    uint32_t b, i, from = (uint32_t)FS / 4u / CTL, to = (uint32_t)FS * 7u / 20u / CTL;
    double e = 0;
    fresh(0, preset);
    fx_palm = (uint8_t)on;
    trk_note_on(&trk[0], 40, vel);
    for (b = 0; b < to; b++) {
        mixb(1);
        if (b >= from)
            for (i = 0; i < CTL; i++)
                e += (double)out_buf[2u * i] * out_buf[2u * i];
    }
    trk_note_off(&trk[0], 40);
    fx_palm = 0;
    return 10 * log10(e / ((to - from) * CTL) / (32768.0 * 32768.0) + 1e-12);
}
static void test_palm_unison(void)
{
    uint32_t i, open = 1, muted = 1, drum = 1;
    fresh(0, preset_by_name(0, "CHUG"));
    trk[0].p[P_VOICE] = V_UNISON;
    fx_palm = 1;
    trk_note_on(&trk[0], 40, 127);
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].gate)
            open &= !palm_v[0][i];
    trk_note_off(&trk[0], 40);
    trk_note_on(&trk[0], 40, 96);
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].gate)
            muted &= palm_v[0][i];
    fresh(0, 0);
    host_preset(&trk[3], ENGI_DRUM, preset_by_name(ENGI_DRUM, "METAL KIT"));
    trk[3].p[P_ITYPE] = IT_AMP;
    mixb(8);
    trk_note_on(&trk[3], 38, 96);
    for (i = 0; i < NVOICE; i++)
        if (trk[3].v[i].gate)
            drum &= !palm_v[3][i];
    fx_palm = 0;
    ck("PALM MUTE: a UNISON accent stays open and a soft note is muted; a DRUM track on AMP is never muted",
       open && muted && drum);
}
static void test_palm_mute(void)
{
    uint32_t chug = preset_by_name(0, "CHUG"), saw = 0;
    double off = palm_run(0, 96, chug), muted = palm_run(1, 96, chug), acc = palm_run(1, 127, chug),
           acc_off = palm_run(0, 127, chug), dry_off = palm_run(0, 96, saw), dry_on = palm_run(1, 96, saw);
    printf("insert:   PALM MUTE at 0.25 s: off %.1f, muted %.1f, accent %.1f (off %.1f); no AMP %.1f / %.1f dBFS\n", off,
           muted, acc, acc_off, dry_off, dry_on);
    ck("PALM MUTE: a soft note on AMP is 20 dB down after 0.25 s; accents and tracks without AMP as before",
       off - muted > 20.0 && fabs(acc - acc_off) < 1.0 && fabs(dry_on - dry_off) < 0.1);
}

/* MOSHPIT: only a kick that is heard ducks; the METAL kit's unaccented hits vary; BEAT's two fills */
static uint32_t drum_vel_of(track_t *t, uint32_t note)
{
    uint32_t i, best = 0, age = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].note == note && t->v[i].age >= age)
            age = t->v[i].age, best = t->v[i].vel;
    return best;
}
static void test_drums_moshpit(void)
{
    track_t *t = &trk[3];
    uint32_t k0, i, lo = 127, hi = 0, acc_ok = 1, p, fills = 0;
    int ok;
    fresh(0, 0);
    host_preset(t, ENGI_DRUM, preset_by_name(ENGI_DRUM, "METAL KIT"));
    mixb(8);
    k0 = drum_kicks;
    trk_note_on(t, 36, 96);
    ok = drum_kicks == k0 + 1u;
    drum_mute[3] = 1u << DV_KICK;
    trk_note_on(t, 36, 96);
    drum_mute[3] = 0;
    drum_quiet = 1u << 3;
    trk_note_on(t, 36, 96);
    drum_quiet = 0;
    p = (uint32_t)t->p[P_LEVEL];
    t->p[P_LEVEL] = 0;
    trk_note_on(t, 36, 96);
    t->p[P_LEVEL] = (int16_t)p;
    ck("KICK DUCK: a heard kick counts; a muted lane, a muted track and LEVEL 0 do not", ok && drum_kicks == k0 + 1u);
    for (i = 0; i < 64u; i++) {
        uint32_t v;
        trk_note_on(t, 38, 96);
        v = drum_vel_of(t, 38);
        lo = v < lo ? v : lo;
        hi = v > hi ? v : hi;
        trk_note_on(t, 38, 127);
        acc_ok &= drum_vel_of(t, 38) == 127u;
    }
    printf("insert:   METAL hits at velocity 96: %u .. %u\n", (unsigned)lo, (unsigned)hi);
    ck("METAL: unaccented hits vary within 81 .. 96, accents stay at 127", lo >= 81u && hi <= 96u && lo < hi && acc_ok);
    t->p[P_SLEN] = 32;
    for (p = 0; p < NELEM(TL_BEATS); p++) {
        uint32_t lane, hits = 0, body = 0;
        if (!TL_BEATS[p].fill)
            continue;
        tl_beat_k = (uint8_t)p;
        tl_do(t, TL_BEAT, 0);
        lane = TL_BEATS[p].fill == 1u ? DV_TOM : DV_SNARE;
        for (i = 28; i < 32u; i++)
            hits += tl_lane(&t->step[i], lane);
        for (i = 12; i < 16u; i++)
            body += tl_lane(&t->step[i], DV_TOM);
        fills += hits == 4u && !body;
    }
    ck("BEAT: TOM FILL and SNARE ROLL fill only the last beat of LEN", fills == 2u);
}

int main(int argc, char **argv)
{
    test_palm_mute();
    test_palm_unison();
    test_drums_moshpit();
    test_amp_table();
    test_preset_amp();
    test_kick_duck();
    test_glue();
    test_identity();
    test_types();
    test_glide();
    test_motion();
    test_stored();
    test_cost();
    if (argc > 1) {
        printf("insert: %d demos in %s (each TYPE on a loop: two bars dry, two with it)\n", demos(argv[1]), argv[1]);
        printf("insert: %d MOSHPIT demos in %s (the riff bank, METAL KIT, BEAT's library)\n", moshpit_demos(argv[1]), argv[1]);
    }
    test_demo_song(argc > 1 ? argv[1] : 0);           /* (last: it sets the tempo and all four tracks) */
    if (bad) {
        printf("INSERT TEST FAILED (%d)\n", bad);
        return 1;
    }
    printf("insert: all ok\n");
    return 0;
}
