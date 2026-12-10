/* ARIA: the engine's tests, a CPU check and the demo sounds (WAV files). cc -O2 demo.c ../dsp/aria.c ../dsp/params.c ../dsp/params_data.c -lm */
#include "../dsp/aria.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xmmintrin.h>

#define SR 48000
static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } else printf("ok:   %s\n", msg); } while (0)

typedef struct { float t, dur; int note; float vel; } ev_t;

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    int bytes = n * 4;
    fwrite("RIFF", 1, 4, f); int x = 36 + bytes; fwrite(&x, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    x = 16; fwrite(&x, 4, 1, f); short s = 1; fwrite(&s, 2, 1, f); s = 2; fwrite(&s, 2, 1, f);
    x = SR; fwrite(&x, 4, 1, f); x = SR * 4; fwrite(&x, 4, 1, f); s = 4; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    for (int i = 0; i < n; i++) {
        short o[2] = { (short)lrintf(fmaxf(-1, fminf(1, l[i])) * 32000), (short)lrintf(fmaxf(-1, fminf(1, r[i])) * 32000) };
        fwrite(o, 2, 2, f);
    }
    fclose(f);
}

/* plays the events, returns the peak; writes the wav if path */
static float play(aria_t *a, const ev_t *ev, int nev, float secs, const char *path, int *bad)
{
    int n = (int)(secs * SR);
    float *l = malloc(sizeof(float) * n), *r = malloc(sizeof(float) * n);
    int on[64] = { 0 };
    float peak = 0;
    for (int pos = 0; pos < n; pos += 64) {
        float t = (float)pos / SR;
        for (int e = 0; e < nev; e++) {
            if (!on[e] && t >= ev[e].t) { aria_note_on(a, e, ev[e].note, ev[e].vel); on[e] = 1; }
            if (on[e] == 1 && t >= ev[e].t + ev[e].dur) { aria_note_off(a, e); on[e] = 2; }
        }
        int m = n - pos < 64 ? n - pos : 64;
        aria_render(a, l + pos, r + pos, m);
    }
    for (int i = 0; i < n; i++) {
        if (!isfinite(l[i]) || !isfinite(r[i])) { (*bad)++; l[i] = r[i] = 0; }
        peak = fmaxf(peak, fmaxf(fabsf(l[i]), fabsf(r[i])));
    }
    if (path) {                              /* (to -1 dBFS for listening) */
        float g = peak > 0 ? 0.89f / peak : 1;
        for (int i = 0; i < n; i++) { l[i] *= g; r[i] *= g; }
        wav(path, l, r, n);
    }
    free(l); free(r);
    return peak;
}

#define SET(p, v) aria_param(a, (p), (v))
#define A(p) TP(0, p)
#define Bt(p) TP(1, p)

int main(void)
{
    CHECK(ARIA_NPRESETS == 4 && strcmp(ARIA_PRESETS[0].name, "INIT PATCH") == 0, "factory: INIT + 3 SIGNATURE");
    _mm_setcsr(_mm_getcsr() | 0x8040);       /* flush denormals (the plugin does the same) */
    aria_t *a = aria_new(SR);
    int bad = 0;

    /* ---- chord memory ---- */
    SET(GP_CH_ON, 1);
    aria_chord_learn(a);
    aria_note_on(a, 1, 60, 1); aria_note_on(a, 2, 63, 1); aria_note_on(a, 3, 67, 1);
    aria_note_off(a, 1); aria_note_off(a, 2); aria_note_off(a, 3);
    aria_chord_learn(a);
    CHECK(aria_chord_learning(a) == 0, "chord: learned (C minor)");
    aria_panic(a);
    aria_note_on(a, 10, 62, 1);
    float tmp[256], tmp2[256]; aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 3, "chord: one key plays three voices");
    aria_note_off(a, 10); aria_panic(a);
    SET(GP_CH_KEY, 1); SET(GP_CH_MAP, 2);
    aria_chord_learn(a);
    aria_note_on(a, 1, 50, 1); aria_note_on(a, 2, 57, 1); aria_note_on(a, 3, 60, 1); aria_note_on(a, 4, 64, 1);
    aria_chord_learn(a);
    CHECK(aria_chord_learning(a) == 2, "chord KEY: waits for the key");
    aria_all_off(a); aria_panic(a);
    aria_note_on(a, 5, 48, 1);
    CHECK(aria_chord_learning(a) == 0, "chord KEY: key 48 took the chord");
    aria_panic(a);
    aria_note_on(a, 6, 48, 1); aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 4, "chord KEY: key 48 plays its 4 notes");
    aria_panic(a);
    aria_note_on(a, 7, 49, 1); aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 1, "chord KEY: a key without a chord plays its note");
    aria_panic(a);
    SET(GP_CH_MAP, 3); aria_note_on(a, 8, 48, 1); aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 1, "chord KEY: another key map is empty");
    {
        int sz = aria_chord_state_size(); uint8_t *blob = malloc(sz);
        aria_chord_save(a, blob);
        aria_t *b = aria_new(SR);
        CHECK(aria_chord_load(b, blob, sz), "chord: state saved and loaded");
        aria_param(b, GP_CH_ON, 1); aria_param(b, GP_CH_KEY, 1); aria_param(b, GP_CH_MAP, 2);
        aria_note_on(b, 1, 48, 1); aria_render(b, tmp, tmp2, 256);
        CHECK(aria_voices_active(b) == 4, "chord: the loaded key map plays");
        aria_free(b); free(blob);
    }
    aria_panic(a); aria_defaults(a);

    /* ---- the keys held, for the chord screen ---- */
    {
        int8_t hn[16];
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 64, 64, 1); aria_note_on(a, 67, 67, 1);
        CHECK(aria_held_notes(a, hn) == 3 && hn[0] == 60 && hn[2] == 67, "held: three keys, three notes");
        aria_note_off(a, 64);
        CHECK(aria_held_notes(a, hn) == 2, "held: one let go, two left");
        aria_panic(a);
        aria_param(a, GP_CH_ON, 1); aria_param(a, GP_CH_KEY, 1); aria_param(a, GP_CH_MAP, 2);
        aria_note_on(a, 48, 48, 1); aria_note_on(a, 30, 30, 1);
        CHECK(aria_held_notes(a, hn) == 5, "held: a key's chord (4) and a plain key (1)");
        aria_panic(a); aria_defaults(a);
    }

    /* ---- the arpeggiator ---- */
    {
        aria_param(a, GP_ARP_ON, 1); aria_param(a, GP_ARP_DIV, DIV_16); aria_param(a, GP_ARP_GATE, 0.5f);
        aria_transport(a, 120.0f, 0.0, 0);
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 67, 67, 1); aria_note_on(a, 64, 64, 1);
        int seq[64], ns = 0, last = -2, offs = 0;
        float buf[16], buf2[16];
        for (int i = 0; i < SR / 16; i++) {          /* one second */
            aria_render(a, buf, buf2, 16);
            int nn = aria_arp_note(a);
            if (nn != last) { if (nn >= 0 && ns < 64) seq[ns++] = nn; else if (nn < 0) offs++; last = nn; }
        }
        CHECK(ns == 8, "arp: 1/16 at 120 BPM, eight notes a second");
        CHECK(ns >= 4 && seq[0] == 60 && seq[1] == 64 && seq[2] == 67 && seq[3] == 60, "arp UP: low to high, again");
        CHECK(offs >= 7, "arp GATE 50%: each note stops before the next");
        aria_param(a, GP_ARP_OCT, 1); aria_param(a, GP_ARP_MODE, ARP_UPDOWN);
        aria_note_off(a, 60); aria_note_off(a, 64); aria_note_off(a, 67);
        for (int i = 0; i < 100; i++) aria_render(a, buf, buf2, 16);
        CHECK(aria_arp_note(a) == -1, "arp: keys let go, the arp stops");
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 64, 64, 1);
        ns = 0; last = -2;
        for (int i = 0; i < SR / 16; i++) {
            aria_render(a, buf, buf2, 16);
            int nn = aria_arp_note(a);
            if (nn != last) { if (nn >= 0 && ns < 64) seq[ns++] = nn; last = nn; }
        }
        CHECK(ns == 8 && seq[0] == 60 && seq[1] == 64 && seq[2] == 72 && seq[3] == 76 && seq[4] == 72 && seq[5] == 64,
              "arp UP-DN over 2 octaves: 60 64 72 76 72 64 ...");
        aria_param(a, GP_ARP_LATCH, 1);
        aria_note_off(a, 60); aria_note_off(a, 64);
        int played = 0;
        for (int i = 0; i < 600; i++) { aria_render(a, buf, buf2, 16); if (aria_arp_note(a) >= 0) played++; }
        CHECK(played > 100, "arp LATCH: plays on after the keys are let go");
        aria_note_on(a, 50, 50, 1); aria_note_off(a, 50);
        ns = 0; last = -2;
        for (int i = 0; i < SR / 32; i++) {
            aria_render(a, buf, buf2, 16);
            int nn = aria_arp_note(a);
            if (nn != last) { if (nn >= 0 && ns < 64) seq[ns++] = nn; last = nn; }
        }
        int only50 = ns > 0;
        for (int i = 0; i < ns; i++) if (seq[i] % 12 != 2) only50 = 0;
        CHECK(only50, "arp LATCH: a new key after letting go starts a new chord");
        /* the pattern: four steps, the second a rest: three notes in four steps, none skipped */
        aria_panic(a); aria_param(a, GP_ARP_LATCH, 0); aria_param(a, GP_ARP_OCT, 0); aria_param(a, GP_ARP_MODE, ARP_UP);
        aria_param(a, GP_ARP_LEN, 3); aria_param(a, GP_ARP_STEP1 + 1, 0);
        aria_transport(a, 120.0f, 0.0, 0);
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 62, 62, 1); aria_note_on(a, 64, 64, 1); aria_note_on(a, 65, 65, 1);
        ns = 0; last = -2;
        for (int i = 0; i < SR / 16; i++) {
            aria_render(a, buf, buf2, 16);
            int nn = aria_arp_note(a);
            if (nn != last) { if (nn >= 0 && ns < 64) seq[ns++] = nn; last = nn; }
        }
        CHECK(ns == 6 && seq[0] == 60 && seq[1] == 62 && seq[2] == 64 && seq[3] == 65 && seq[4] == 60,
              "arp pattern: a rest every 4 steps, 6 notes a second, none skipped");
        aria_param(a, GP_ARP_LEN, 15); aria_param(a, GP_ARP_STEP1 + 1, 1);
        /* the host's grid: playing from beat 1.1, the steps fall on the 16ths */
        aria_panic(a); aria_param(a, GP_ARP_LATCH, 0); aria_param(a, GP_ARP_OCT, 0); aria_param(a, GP_ARP_MODE, ARP_UP);
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 62, 62, 1);
        int trig = 0; double first = -1; last = aria_arp_note(a);
        for (int blk = 0; blk < 40; blk++) {
            double ppq = 1.1 + blk * 512.0 * 2.0 / SR;   /* 120 BPM: 2 quarters a second */
            aria_transport(a, 120.0f, ppq, 1);
            for (int i = 0; i < 32; i++) {
                aria_render(a, buf, buf2, 16);
                int nn = aria_arp_note(a);
                if (nn >= 0 && nn != last) { trig++; if (first < 0 && trig == 2) first = ppq + (i + 1) * 16.0 * 2.0 / SR; }
                last = nn;
            }
        }
        CHECK(first > 0 && fabs(first - 1.25) < 0.01, "arp with the host: the next step on the 16th (1.25)");
        aria_transport(a, 120.0f, 0, 0);
        aria_panic(a); aria_defaults(a);
    }

    /* ---- LOW SPLIT (as the PROPHET 67's) ---- */
    {
        int8_t hn[16];
        float b1[512], b2[512];
        aria_panic(a); aria_defaults(a);
        aria_param(a, GP_LS_SPLIT, 1);                       /* -1 OCT below C4 */
        aria_param(a, GP_LS_POINT, 36.0f / 72.0f);           /* (POINT C4; its default is C3) */
        aria_note_on(a, 48, 48, 1);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 36, "LOW SPLIT -1 OCT: C3 below the point plays C2");
        aria_note_on(a, 72, 72, 1);
        CHECK(aria_held_notes(a, hn) == 2 && hn[1] == 72, "LOW SPLIT: C5 above the point plays as it is");
        aria_panic(a);
        aria_param(a, GP_LS_SCALE_R, 2); aria_param(a, GP_LS_FOLLOW, LSF_KEY); aria_param(a, GP_LS_KEY, 0);   /* MINOR on C */
        aria_note_on(a, 64, 64, 1);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 63, "LOW SPLIT SCALE R C MINOR: E plays E flat");
        aria_panic(a);
        aria_param(a, GP_LS_FOLLOW, LSF_ROOT);
        aria_note_on(a, 45, 45, 1);                          /* A2 on the left: A minor on the right */
        aria_note_on(a, 61, 61, 1);
        CHECK(aria_held_notes(a, hn) == 2 && hn[1] == 60, "LOW SPLIT FOLLOW ROOT: the left hand's A minor, C# plays C");
        aria_panic(a);
        aria_param(a, GP_LS_SCALE_R, 0); aria_param(a, GP_LS_BALANCE, 1.0f);   /* all to the right */
        for (int i = 0; i < 40; i++) aria_render(a, b1, b2, 512);
        aria_note_on(a, 40, 40, 1);
        double e = 0;
        for (int i = 0; i < 20; i++) { aria_render(a, b1, b2, 512); for (int k = 0; k < 512; k++) e += b1[k] * b1[k]; }
        CHECK(e < 1e-6, "LOW SPLIT BALANCE all right: the left hand silent");
        aria_panic(a); aria_param(a, GP_LS_BALANCE, 0.5f);
        aria_param(a, GP_LS_HOLD, 1);
        aria_note_on(a, 48, 48, 1); aria_note_off(a, 48);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 36, "LOW HOLD: the left note stays after its key");
        aria_note_on(a, 50, 50, 1);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 38, "LOW HOLD: a new left note replaces it");
        aria_note_off(a, 50);
        aria_param(a, GP_LS_HOLD, 0);
        CHECK(aria_held_notes(a, hn) == 0, "LOW HOLD off: what it held lets go");
        aria_panic(a); aria_defaults(a);
    }
    /* ---- HOLD ---- */
    {
        int8_t hn[16];
        float b1[512], b2[512];
        aria_param(a, GP_HOLD, 1);
        aria_note_on(a, 60, 60, 1); aria_note_on(a, 64, 64, 1);
        aria_note_off(a, 60); aria_note_off(a, 64);
        for (int i = 0; i < 20; i++) aria_render(a, b1, b2, 512);
        CHECK(aria_held_notes(a, hn) == 2 && aria_voices_active(a) == 2, "HOLD: a chord stays after the keys let go");
        aria_note_on(a, 67, 67, 1);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 67, "HOLD: a new key after letting go replaces the chord");
        aria_note_on(a, 71, 71, 1);
        CHECK(aria_held_notes(a, hn) == 2, "HOLD: keys added while one is down join it");
        aria_note_off(a, 71);
        aria_param(a, GP_HOLD, 0);
        CHECK(aria_held_notes(a, hn) == 1 && hn[0] == 67, "HOLD off: the held notes go, the key still down stays");
        aria_note_off(a, 67);
        for (int i = 0; i < 200; i++) aria_render(a, b1, b2, 512);
        CHECK(aria_voices_active(a) == 0, "HOLD: no stuck notes");
        aria_panic(a); aria_defaults(a);
    }

    /* ---- voices ---- */
    for (int i = 0; i < 10; i++) aria_note_on(a, 20 + i, 48 + i, 1);
    aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 8, "8 voices, no more");
    aria_panic(a);
    SET(GP_VC_MODE, VC_SPLIT); SET(GP_VC_VOICES_A, 3);   /* A: 4 voices below C4, B: 4 above */
    for (int i = 0; i < 6; i++) aria_note_on(a, 40 + i, 40 + i, 1);
    aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 4, "split: timbre A keeps to its 4 voices");
    aria_panic(a);
    SET(GP_VC_MODE, VC_STACK);
    aria_note_on(a, 1, 60, 1); aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 2, "stack: one key, a voice of A and one of B");
    aria_panic(a); aria_defaults(a);
    SET(A(TP_UNISON), 1);
    aria_note_on(a, 1, 60, 1); aria_render(a, tmp, tmp2, 256);
    CHECK(aria_voices_active(a) == 8, "unison: one key, all voices");
    aria_panic(a); aria_defaults(a);

    /* ---- the demos ---- */
    /* 1. a wide pad: two detuned saws, the filters in stereo, slow envelopes, pan spread, the diffusion delay */
    {
        SET(A(TP_O1_TRISAW), 1); SET(A(TP_O2_TRISAW), 1); SET(A(TP_O2_FREQ), 0.5f + 0.08f / 14.0f); SET(A(TP_MX_O2), 0.75f);
        SET(A(TP_O2_OCT), OCT_16); SET(A(TP_MX_O2), 0.55f);
        SET(A(TP_F_ORDER), ORD_STEREO); SET(A(TP_F1_CUT), 0.52f); SET(A(TP_F2_CUT), 0.58f); SET(A(TP_F1_RES), 0.35f); SET(A(TP_F2_RES), 0.35f);
        SET(A(TP_F1_ENV), 0.68f); SET(A(TP_F2_ENV), 0.64f);
        SET(A(TP_FE_A), 0.62f); SET(A(TP_FE_D), 0.7f); SET(A(TP_FE_S), 0.4f); SET(A(TP_FE_R), 0.6f);
        SET(A(TP_AE_A), 0.58f); SET(A(TP_AE_S), 0.9f); SET(A(TP_AE_R), 0.62f);
        SET(A(TP_VCA_SPREAD), 0.8f); SET(A(TP_DETUNE), 0.45f);
        SET(A(TP_L2_AMT), 0.25f); SET(A(TP_L2_RATE), 0.25f); SET(A(TP_L2_DEST), LD_FILTERS);
        SET(GP_DL_MIX, 0.38f); SET(GP_DL_FB, 0.55f); SET(GP_DL_DIFF, 0.7f); SET(GP_DL_CHAR, 0.38f);
        ev_t ev[] = { { 0.0f, 3.6f, 50, .8f }, { 0.0f, 3.6f, 57, .8f }, { 0.0f, 3.6f, 60, .8f }, { 0.0f, 3.6f, 64, .8f },
                      { 4.0f, 3.6f, 48, .8f }, { 4.0f, 3.6f, 55, .8f }, { 4.0f, 3.6f, 59, .8f }, { 4.0f, 3.6f, 62, .8f },
                      { 8.0f, 4.0f, 45, .8f }, { 8.0f, 4.0f, 52, .8f }, { 8.0f, 4.0f, 55, .8f }, { 8.0f, 4.0f, 60, .8f }, { 8.0f, 4.0f, 64, .8f } };
        float pk = play(a, ev, sizeof ev / sizeof ev[0], 16, "out/ARIA-01-pad.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 1 pad: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    /* 2. a bass: mono, square 16' and saw, OVERLOAD, a resonant pluck through both ladders in series, glide */
    {
        SET(A(TP_MONO), 1); SET(A(TP_GLIDE), 0.12f);
        SET(A(TP_O1_OCT), OCT_16); SET(A(TP_O1_MIX), 1); SET(A(TP_O1_PW), 0.5f);
        SET(A(TP_O2_TRISAW), 1); SET(A(TP_MX_O2), 0.7f); SET(A(TP_O2_FREQ), 0.5f + 0.06f / 14.0f);
        SET(A(TP_MX_OVERLOAD), 0.55f);
        SET(A(TP_F1_CUT), 0.22f); SET(A(TP_F1_RES), 0.55f); SET(A(TP_F1_ENV), 0.86f);
        SET(A(TP_F2_CUT), 0.6f); SET(A(TP_F_ORDER), ORD_SERIAL);
        SET(A(TP_FE_D), 0.38f); SET(A(TP_FE_S), 0.1f); SET(A(TP_FE_VEL), 1);
        SET(A(TP_AE_D), 0.5f); SET(A(TP_AE_S), 0.8f); SET(A(TP_AE_R), 0.2f);
        int seq[] = { 36, 36, 48, 36, 39, 36, 43, 41, 36, 36, 48, 36, 34, 34, 46, 38 };
        ev_t ev[32];
        for (int i = 0; i < 16; i++) { ev[i].t = i * 0.2f; ev[i].dur = (i % 4 == 3) ? 0.26f : 0.14f; ev[i].note = seq[i]; ev[i].vel = (i % 4 == 0) ? 1.0f : 0.6f; }
        for (int i = 0; i < 16; i++) { ev[16 + i] = ev[i]; ev[16 + i].t += 3.2f; }
        float pk = play(a, ev, 32, 7, "out/ARIA-02-bass.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 2 bass: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    /* 3. FM keys: triangles, osc 2 a fifth above modulating osc 1, a bell-like decay */
    {
        SET(A(TP_O1_TRISAW), 0); SET(A(TP_O2_TRISAW), 0); SET(A(TP_O2_OCT), OCT_4); SET(A(TP_O2_FREQ), 0.5f + 7.0f / 14.0f * 0.0f);
        SET(A(TP_FM_AMT), 0.55f); SET(A(TP_FM_21), 1); SET(A(TP_MX_O2), 0.15f);
        SET(A(TP_F1_CUT), 0.55f); SET(A(TP_F1_ENV), 0.78f); SET(A(TP_F1_KB), KB_FULL);
        SET(A(TP_FE_D), 0.55f); SET(A(TP_FE_S), 0.0f); SET(A(TP_FE_R), 0.5f);
        SET(A(TP_AE_D), 0.72f); SET(A(TP_AE_S), 0.0f); SET(A(TP_AE_R), 0.6f);
        SET(A(TP_VCA_SPREAD), 0.5f);
        SET(GP_DL_MIX, 0.25f); SET(GP_DL_FB, 0.35f); SET(GP_DL_TIME_L, 0.7f); SET(GP_DL_TIME_R, 0.75f);
        int mel[] = { 72, 76, 79, 84, 83, 79, 76, 74, 72, 67, 71, 74 };
        ev_t ev[16];
        for (int i = 0; i < 12; i++) { ev[i].t = i * 0.3f; ev[i].dur = 0.25f; ev[i].note = mel[i]; ev[i].vel = 0.7f + 0.3f * (i % 2); }
        ev[12] = (ev_t){ 0.0f, 3.4f, 48, .6f }; ev[13] = (ev_t){ 1.8f, 1.6f, 55, .6f };
        float pk = play(a, ev, 14, 6, "out/ARIA-03-fm-keys.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 3 FM keys: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    /* 4. the chord memory in KEY mode: white keys play the diatonic 7th and 9th chords of C, one finger */
    {
        static const int8_t CH[7][5] = { { 48, 55, 59, 62, 64 }, { 50, 57, 60, 64, 65 }, { 52, 59, 62, 64, 67 }, { 53, 60, 64, 67, 69 },
                                         { 55, 62, 65, 69, 71 }, { 57, 64, 67, 71, 72 }, { 59, 62, 65, 69, 72 } };
        static const int WK[7] = { 60, 62, 64, 65, 67, 69, 71 };
        for (int i = 0; i < 7; i++) aria_chord_set_key(a, 0, WK[i], CH[i], 5);
        SET(GP_CH_ON, 1); SET(GP_CH_KEY, 1); SET(GP_CH_MAP, 0);
        SET(A(TP_O1_TRISAW), 0.6f); SET(A(TP_O2_TRISAW), 1); SET(A(TP_MX_O2), 0.5f); SET(A(TP_O2_FREQ), 0.5f + 0.1f / 14.0f);
        SET(A(TP_F1_CUT), 0.45f); SET(A(TP_F1_RES), 0.25f); SET(A(TP_F1_ENV), 0.7f); SET(A(TP_F1_KB), KB_HALF);
        SET(A(TP_FE_A), 0.2f); SET(A(TP_FE_D), 0.6f); SET(A(TP_FE_S), 0.3f);
        SET(A(TP_AE_A), 0.25f); SET(A(TP_AE_S), 0.8f); SET(A(TP_AE_R), 0.5f);
        SET(A(TP_VCA_SPREAD), 0.7f); SET(A(TP_DETUNE), 0.35f);
        SET(GP_DL_MIX, 0.3f); SET(GP_DL_FB, 0.45f); SET(GP_DL_DIFF, 0.5f);
        int prog[] = { 69, 65, 60, 67, 69, 64, 65, 67 };
        ev_t ev[8];
        for (int i = 0; i < 8; i++) { ev[i].t = i * 1.0f; ev[i].dur = 0.85f; ev[i].note = prog[i]; ev[i].vel = 0.8f; }
        float pk = play(a, ev, 8, 10, "out/ARIA-04-chord-memory.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 4 chord memory: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    /* 5. a sync lead: osc 2 synced to 1 and swept by the filter envelope's LFO... here LFO 1 on osc 2, glide, delay */
    {
        SET(A(TP_MONO), 1); SET(A(TP_GLIDE), 0.18f);
        SET(A(TP_O2_SYNC), 1); SET(A(TP_O2_OCT), OCT_4); SET(A(TP_O2_FREQ), 0.62f); SET(A(TP_MX_O1), 0.0f); SET(A(TP_MX_O2), 0.85f);
        SET(A(TP_L1_DEST), LD_OSC2); SET(A(TP_L1_AMT), 0.55f); SET(A(TP_L1_RATE), 0.3f); SET(A(TP_L1_WAVE), LW_TRI);
        SET(A(TP_F1_CUT), 0.7f); SET(A(TP_F1_RES), 0.2f);
        SET(A(TP_PL_AMT), 0.25f); SET(A(TP_MX_OVERLOAD), 0.3f);
        SET(GP_DL_MIX, 0.3f); SET(GP_DL_FB, 0.4f); SET(GP_DL_TIME_L, 0.72f); SET(GP_DL_TIME_R, 0.66f);
        int mel[] = { 64, 67, 69, 72, 71, 67, 64, 62 };
        ev_t ev[8];
        for (int i = 0; i < 8; i++) { ev[i].t = i * 0.45f; ev[i].dur = 0.42f; ev[i].note = mel[i]; ev[i].vel = 0.9f; }
        ev[7].dur = 1.5f;
        float pk = play(a, ev, 8, 7, "out/ARIA-05-sync-lead.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 5 sync lead: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    /* 6. the arpeggiator through the chord memory: one key a bar, each a chord (KEY map 1), UP-DN over 2 octaves */
    {
        static const int8_t CH[4][4] = { { 57, 60, 64, 67 }, { 53, 57, 60, 64 }, { 48, 52, 55, 59 }, { 55, 59, 62, 65 } };
        static const int K4[4] = { 69, 65, 60, 67 };
        for (int i = 0; i < 4; i++) aria_chord_set_key(a, 0, K4[i], CH[i], 4);
        SET(GP_CH_ON, 1); SET(GP_CH_KEY, 1); SET(GP_CH_MAP, 0);
        SET(GP_ARP_ON, 1); SET(GP_ARP_MODE, ARP_UPDOWN); SET(GP_ARP_OCT, 1); SET(GP_ARP_DIV, DIV_16); SET(GP_ARP_GATE, 0.45f);
        SET(GP_ARP_SWING, 0.25f);
        aria_transport(a, 112.0f, 0.0, 0);
        SET(A(TP_O1_MIX), 0.6f); SET(A(TP_MX_O2), 0.5f); SET(A(TP_O2_FREQ), 0.5f + 0.08f / 14.0f);
        SET(A(TP_F1_CUT), 0.38f); SET(A(TP_F1_RES), 0.55f); SET(A(TP_F1_ENV), 0.78f); SET(A(TP_F1_KB), KB_HALF);
        SET(A(TP_FE_D), 0.4f); SET(A(TP_FE_S), 0.05f); SET(A(TP_AE_D), 0.5f); SET(A(TP_AE_S), 0.3f); SET(A(TP_AE_R), 0.35f);
        SET(A(TP_VCA_SPREAD), 0.6f); SET(A(TP_MX_OVERLOAD), 0.25f);
        SET(GP_DL_MIX, 0.32f); SET(GP_DL_FB, 0.5f); SET(GP_DL_TIME_L, 0.6f); SET(GP_DL_TIME_R, 0.66f); SET(GP_DL_DIFF, 0.45f);
        float bar = 4.0f * 60.0f / 112.0f;
        ev_t ev[4];
        for (int i = 0; i < 4; i++) { ev[i].t = i * bar; ev[i].dur = bar - 0.05f; ev[i].note = K4[i]; ev[i].vel = 0.85f; }
        float pk = play(a, ev, 4, 4 * bar + 2.5f, "out/ARIA-06-arp-chords.wav", &bad);
        CHECK(pk > 0.01f && pk < 1.6f, "demo 6 arp through the chord memory: sound, no blow-up");
        aria_panic(a); aria_defaults(a);
    }
    CHECK(bad == 0, "no NaN or Inf in any demo");

    /* ---- CPU: 8 voices, stereo filters, the mod osc at audio rate into the filters, the delay ---- */
    {
        SET(A(TP_F_ORDER), ORD_STEREO); SET(A(TP_F1_RES), 0.5f); SET(A(TP_MX_O2), 0.5f);
        SET(A(TP_MO_AUDIO), 1); SET(A(TP_MO_FILTER), 0.3f); SET(A(TP_MO_PITCH), 0.1f);
        SET(GP_DL_MIX, 0.3f); SET(GP_DL_DIFF, 0.5f);
        for (int i = 0; i < 8; i++) aria_note_on(a, i, 48 + i * 3, 1);
        int secs = 20, n = secs * SR;
        float l[256], r[256];
        clock_t c0 = clock();
        for (int i = 0; i < n; i += 256) aria_render(a, l, r, 256);
        double used = (double)(clock() - c0) / CLOCKS_PER_SEC;
        printf("CPU:  %d s of audio (8 voices, worst case) in %.2f s: %.1f%% of one core\n", secs, used, 100.0 * used / secs);
    }
    aria_free(a);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        aria_t *w = aria_new(SR);
        for (int t = 0; t < 2; t++) { aria_param(w, TP(t, TP_AE_S), 1.0f); aria_param(w, TP(t, TP_AE_R), 1.0f); }
        static float l[SR], r[SR];
        aria_render(w, l, r, SR / 10); aria_note_on(w, 1, 60, 0.8f); aria_render(w, l, r, SR / 2); aria_note_off(w, 1);
        aria_render(w, l, r, SR); aria_render(w, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        printf("release max: %.4f rms a second after the key\n", rms);
        CHECK(rms > 0.001, "AMP ENV RELEASE at max: still sounds a second after the key");
        aria_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[ARIA_NPARAM];
        for (int k = 0; k < ARIA_NLEGACY; k++) {
            int k2 = (k + 1) % ARIA_NLEGACY;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                aria_t *w = aria_new(SR);
                aria_legacy_values(pass ? k2 : k, hv);
                for (int i = 0; i < ARIA_NPARAM; i++) aria_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; aria_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { aria_note_on(w, 60, 60, 0.8f); aria_note_on(w, 64, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; aria_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { aria_legacy_values(k2, hv); for (int i = 0; i < ARIA_NPARAM; i++) aria_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; aria_render(w, hl, hr, m); M -= m; t += m; }
                        aria_note_off(w, 60); aria_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    aria_render(w, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                aria_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 5e-3) printf("FAIL held %s\n", what);
            CHECK(a <= b * 2.0 + 5e-3, what);   /* (a hanging note is far louder than a tail dying away) */
        }
    }
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    #define NOTE(n_) aria_note_on(w, n_, n_, 0.9f)
    /* crackle and NaN check (as pluginval does): every parameter at random, presets and automation; a NaN fails */
    {
        unsigned seed = 0x1234567u;
        #define RNDU() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
        #define RNDV(p_) (aria_param_info(p_)->count > 1 ? (float)(int)(RNDU() * aria_param_info(p_)->count * 0.999f) : RNDU())
        int nanAt = -1;
        static float fl[64], fr[64], pv[ARIA_NPARAM];
        for (int it = 0; it < 120; it++) {
            aria_t *w = aria_new(48000.0f);
            aria_legacy_values(it % ARIA_NLEGACY, pv);
            for (int i = 0; i < ARIA_NPARAM; i++) aria_param(w, i, it >= 30 ? RNDV(i) : pv[i]);
            NOTE(48); NOTE(55); NOTE(60); NOTE(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = (int)(RNDU() * ARIA_NPARAM) % ARIA_NPARAM; aria_param(w, k, RNDV(k)); }
                aria_render(w, fl, fr, 64);
                for (int i = 0; i < 64; i++)
                    if ((!isfinite(fl[i]) || !isfinite(fr[i])) && nanAt < 0) nanAt = it;
            }
            aria_free(w);
        }
        if (nanAt >= 0) { printf("FAIL: fuzz: NaN or infinity (run %d)\n", nanAt); fails++; }
        #undef RNDU
        #undef RNDV
    }
    /* clicks: a switch while a chord sounds (a wave, the effects in and out, a cutoff jump). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct { const char *what; int p; float from, to; } evs[] = {
            {"WAVE", TP(0, TP_MO_WAVE), 0.0f, 1.0f},
            {"DELAY IN", GP_DL_MIX, 0.0f, 0.8f},
            {"DELAY OUT", GP_DL_MIX, 0.8f, 0.0f},
            {"CUTOFF jump", TP(0, TP_F1_CUT), 1.0f, 0.5f}
        };
        static float cl[48000], cr[48000], pv[ARIA_NPARAM];
        float worst = 0.0f;
        const char *worstWhat = "";
        for (unsigned e = 0; e < sizeof evs / sizeof evs[0]; e++) {
            aria_t *w = aria_new(48000.0f);
            aria_legacy_values(0, pv);
            pv[evs[e].p] = evs[e].from;
            for (int i = 0; i < ARIA_NPARAM; i++) aria_param(w, i, pv[i]);
            NOTE(48); NOTE(55); NOTE(60);
            const int W = 64;
            #define HF(w_) ({ double s_ = 0; for (int i_ = (w_) * W + 2; i_ < ((w_) + 1) * W; i_++) { float a_ = cl[i_] - 2 * cl[i_ - 1] + cl[i_ - 2], b_ = cr[i_] - 2 * cr[i_ - 1] + cr[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
            for (int k = 0; k < 24000; k += 1000) aria_render(w, cl, cr, 1000);
            aria_render(w, cl, cr, 1777);
            double bef[64]; int nb = 0;
            for (int q = 0; q < 1777 / W; q++) bef[nb++] = HF(q);
            aria_param(w, evs[e].p, evs[e].to);
            aria_render(w, cl, cr, 4800);
            double burst = 0, aft[64]; int na = 0;
            for (int q = 0; q < 720 / W + 1; q++) if (HF(q) > burst) burst = HF(q);
            for (int q = 1440 / W; q < 3840 / W; q++) aft[na++] = HF(q);
            #undef HF
            /* the medians */
            for (int i = 0; i < nb; i++) for (int j = i + 1; j < nb; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
            for (int i = 0; i < na; i++) for (int j = i + 1; j < na; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
            double usual = (bef[nb / 2] > aft[na / 2] ? bef[nb / 2] : aft[na / 2]) + 1e-9;
            if (bef[nb - 1] / 4 > usual) usual = bef[nb - 1] / 4;   /* (a sharp low wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            printf("  click %-16s %.1f x\n", evs[e].what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = evs[e].what; }
            aria_free(w);
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 20.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
    }
    #undef NOTE

    /* MPE: a note's own bend and slide move that note only; another channel leaves it alone; MPE off: bend for all */
    {
        const int n = SR / 2;
        float *l1 = malloc(sizeof(float) * n), *r1 = malloc(sizeof(float) * n), *l2 = malloc(sizeof(float) * n), *r2 = malloc(sizeof(float) * n);
        double other = 0, own = 0, slide = 0, off = 0;
        for (int t = 0; t < 4; t++) {
            for (int pass = 0; pass < 2; pass++) {
                aria_t *w = aria_new(SR);
                aria_mpe(w, t < 3);
                aria_note_on_ch(w, 60, 60, 0.8f, 3);
                if (pass) {
                    if (t == 0) { aria_bend_ch(w, 0.5f, 2); aria_slide(w, 2, 1.0f); }
                    if (t == 1) aria_bend_ch(w, 0.5f, 3);
                    if (t == 2) aria_slide(w, 3, 1.0f);
                    if (t == 3) aria_bend_ch(w, 0.5f, 2);
                }
                aria_render(w, pass ? l2 : l1, pass ? r2 : r1, n);
                aria_free(w);
            }
            double d = 0;
            for (int i = 0; i < n; i++) d += fabs((double)l1[i] - l2[i]);
            if (t == 0) other = d; else if (t == 1) own = d; else if (t == 2) slide = d; else off = d;
        }
        printf("  MPE: other channel %.6f, own bend %.2f, own slide %.2f, MPE off %.2f\n", other, own, slide, off);
        CHECK(other < 1e-6, "MPE: another channel leaves the note alone");
        CHECK(own > 1.0, "MPE: the note's own bend moves it");
        CHECK(slide > 1.0, "MPE: the note's own slide moves its filters");
        CHECK(off > 1.0, "MPE off: a bend moves every note");
        free(l1); free(r1); free(l2); free(r2);
    }

    return fails != 0;
}
