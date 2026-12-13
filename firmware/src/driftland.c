/* SPDX-License-Identifier: GPL-3.0-only */
/* DRIFTLAND: a cozy lo-fi landscape for the M-VAVE FM-1.
 *
 * Eight places to drift through, each with its own sky, its own key and its own little band. Nothing on the keys
 * can sound wrong: the seven keys on the left play whole jazzy chords, the twenty on the right play a melody that
 * always stays in key. PLAY starts a dusty beat, SEQ (DRIFT) lets it play by itself, and the landscape moves with
 * the music.
 *
 *   F3..B3 (7 keys)   CHORDS: one finger, a whole 7th chord of the scene's key
 *   C4..G5 (20 keys)  MELODY: every key in key
 *   PLAY              the beat on / off (drums and bass follow the chord)
 *   SEQ               DRIFT: it plays chords and melody by itself (starts the beat)
 *   FX                the beat: LOFI, BOSSA, DREAMY, NO DRUMS
 *   ENV               HOLD: a chord key latches (tap again to let go)
 *   ARP               the chord as an arpeggio
 *   OCT- OCT+         the melody's octave
 *   PRESETS           the scene: MEADOW, DUSK, NIGHT LAKE, SNOWFALL, MESA, MISTY PINES, AURORA, ORBIT
 *   ALGORITHM         the melody sound: CHIP, FLUTE, BELL, KALIMBA, DREAM
 *   SELECT            the chord sound: KEYS, PAD, GLOW
 *   KNOB 1..4         TAPE (wobble, crackle, hiss), SPACE (echo, reverb), DRIFT (how busy it plays), TONE
 *   REC               tap tempo
 *   EDIT              how to play (a help page); GLO the settings (MIDI channel, sync, tempo); HOME back
 *   MIDI in           notes play the melody sound; program change 0..7 picks the scene; a MIDI clock leads
 *
 * Built on Dinghy (zvenson), on Felucca (Leo Kuroshita, Hügelton Instruments) and SLOOP (isod89).
 * Rules of the road: integers only (no FPU), no 64-bit division. tests/host.c runs this file on a computer. */
#include <stdint.h>
#ifndef APP_NAME
#define APP_NAME "DRIFTLAND"
#endif
#define STORE_MAGIC 0x54465244u                 /* "DRFT": our settings, never another firmware's */
#define CV_MAX (240u * 240u)                    /* the whole screen as one canvas (pool) */
#define BACKUP_TAG0 'D'
#define BACKUP_TAG1 'L'
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"

#define POOL __attribute__((section(".pool")))

/* =====================================================================================================================
 * Music theory: modes, scenes
 * ===================================================================================================================== */
static const uint8_t MODES[5][7] = {
    {0, 2, 4, 5, 7, 9, 11},                     /* ionian */
    {0, 2, 3, 5, 7, 9, 10},                     /* dorian */
    {0, 2, 4, 6, 7, 9, 11},                     /* lydian */
    {0, 2, 4, 5, 7, 9, 10},                     /* mixolydian */
    {0, 2, 3, 5, 7, 8, 10},                     /* aeolian */
};
static const uint8_t GOOD[5] = {0x37, 0x5D, 0x37, 0x37, 0x5D};   /* degrees the auto melody leans on (pentatonic) */
static const uint8_t SUBST[7] = {0, 3, 5, 1, 2, 2, 4};           /* a chord's cousin, now and then */
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

enum { M_CHIP, M_FLUTE, M_BELL, M_KALIMBA, M_DREAM, N_MEL };
enum { C_KEYS, C_PAD, C_GLOW, N_CHD };
enum { B_LOFI, B_BOSSA, B_DREAMY, B_NONE, N_BEAT };
static const char *const MEL_NAME[N_MEL] = {"CHIP", "FLUTE", "BELL", "KALIMBA", "DREAM"};
static const char *const CHD_NAME[N_CHD] = {"KEYS", "PAD", "GLOW"};
static const char *const BEAT_NAME[N_BEAT] = {"LOFI", "BOSSA", "DREAMY", "NO DRUMS"};

enum { F_STARS = 1, F_CLOUDS = 2, F_LAKE = 4, F_SNOWCAP = 8, F_FOG = 16, F_AURORA = 32, F_PLANET = 64, F_MESA = 128 };
enum { S_NONE, S_PINE, S_ROUND, S_CACTUS };
enum { P_NONE, P_PETAL, P_FIREFLY, P_SHOOT, P_SNOW, P_DUST, P_SPARK };

typedef struct {
    const char *name;
    uint8_t root, mode, bpm, mel, chd, beat;
    uint8_t prog[8];                            /* DRIFT's chords, a bar each (scale degrees) */
    uint8_t sky[3][3];                          /* top, middle, horizon */
    uint8_t lay[3][3];                          /* far, middle, near (ORBIT: the planet's bands) */
    uint8_t tree[3][3];                         /* body, light / snow, trunk */
    uint8_t cel_c[3], glow_c[3], part_c[3], cloud_c[3];
    uint8_t cel, cx, cy, cr;                    /* 0 none, 1 sun, 2 moon; where, how big */
    uint8_t flags, sprite, host, part;
    uint8_t amp[3], base[3];                    /* the layers' height and where they stand */
    uint8_t seed;
} scene_t;

static const scene_t SCENES[] = {
    {"MEADOW", 5, 0, 80, M_CHIP, C_KEYS, B_LOFI, {0, 5, 3, 4, 0, 2, 3, 4},
     {{70, 130, 215}, {140, 190, 235}, {240, 225, 195}},
     {{125, 160, 200}, {95, 150, 105}, {70, 125, 70}},
     {{40, 95, 55}, {85, 155, 85}, {110, 75, 50}},
     {255, 250, 220}, {255, 235, 170}, {255, 190, 215}, {250, 250, 255},
     1, 92, 24, 8, F_CLOUDS, S_ROUND, 2, P_PETAL, {24, 16, 7}, {72, 82, 96}, 3},
    {"DUSK", 2, 2, 72, M_DREAM, C_PAD, B_DREAMY, {0, 1, 0, 1, 5, 4, 1, 0},
     {{35, 25, 85}, {185, 80, 125}, {255, 175, 95}},
     {{130, 70, 120}, {80, 40, 85}, {35, 20, 50}},
     {{25, 14, 38}, {60, 35, 70}, {25, 14, 38}},
     {255, 215, 140}, {255, 150, 110}, {230, 255, 140}, {250, 150, 170},
     1, 58, 60, 15, F_CLOUDS, S_PINE, 2, P_FIREFLY, {26, 18, 8}, {76, 84, 98}, 7},
    {"NIGHT LAKE", 9, 1, 68, M_BELL, C_KEYS, B_LOFI, {0, 3, 0, 3, 6, 2, 4, 3},
     {{6, 8, 28}, {18, 28, 68}, {55, 58, 108}},
     {{40, 46, 88}, {20, 24, 52}, {20, 40, 90}},
     {{10, 14, 30}, {30, 40, 70}, {10, 14, 30}},
     {235, 235, 205}, {120, 130, 190}, {255, 255, 230}, {0, 0, 0},
     2, 30, 22, 8, F_STARS | F_LAKE, S_PINE, 1, P_SHOOT, {28, 10, 0}, {74, 86, 0}, 11},
    {"SNOWFALL", 10, 0, 70, M_KALIMBA, C_GLOW, B_DREAMY, {0, 3, 5, 4, 0, 3, 1, 4},
     {{120, 138, 175}, {175, 188, 212}, {222, 226, 236}},
     {{160, 172, 200}, {120, 134, 168}, {236, 240, 248}},
     {{40, 72, 78}, {245, 248, 255}, {90, 70, 60}},
     {245, 245, 240}, {225, 228, 238}, {255, 255, 255}, {0, 0, 0},
     1, 84, 30, 6, F_SNOWCAP, S_PINE, 2, P_SNOW, {30, 20, 6}, {74, 86, 98}, 5},
    {"MESA", 4, 3, 86, M_CHIP, C_KEYS, B_BOSSA, {0, 6, 3, 0, 0, 6, 4, 3},
     {{75, 105, 185}, {235, 150, 100}, {255, 212, 145}},
     {{205, 115, 85}, {160, 80, 62}, {215, 165, 105}},
     {{60, 115, 70}, {95, 155, 90}, {60, 115, 70}},
     {255, 235, 170}, {255, 190, 120}, {255, 215, 160}, {255, 205, 175},
     1, 98, 40, 10, F_MESA | F_CLOUDS, S_CACTUS, 2, P_DUST, {28, 18, 5}, {76, 86, 98}, 13},
    {"MISTY PINES", 2, 1, 74, M_FLUTE, C_PAD, B_LOFI, {0, 3, 0, 3, 2, 6, 3, 4},
     {{60, 88, 92}, {118, 148, 140}, {188, 204, 190}},
     {{108, 138, 130}, {72, 104, 96}, {28, 48, 40}},
     {{24, 52, 44}, {48, 84, 68}, {50, 40, 32}},
     {0, 0, 0}, {0, 0, 0}, {220, 255, 150}, {200, 214, 204},
     0, 0, 0, 0, F_FOG, S_PINE, 2, P_FIREFLY, {24, 18, 6}, {72, 84, 98}, 17},
    {"AURORA", 0, 2, 64, M_DREAM, C_GLOW, B_DREAMY, {0, 4, 1, 0, 5, 1, 4, 0},
     {{4, 6, 22}, {10, 26, 50}, {28, 56, 78}},
     {{44, 62, 84}, {26, 40, 56}, {16, 26, 36}},
     {{10, 18, 26}, {40, 60, 70}, {10, 18, 26}},
     {0, 0, 0}, {0, 0, 0}, {150, 255, 200}, {0, 0, 0},
     0, 0, 0, 0, F_STARS | F_AURORA | F_SNOWCAP, S_PINE, 2, P_SPARK, {26, 14, 5}, {78, 88, 100}, 19},
    {"ORBIT", 1, 4, 60, M_BELL, C_PAD, B_NONE, {0, 5, 2, 6, 0, 5, 3, 4},
     {{0, 0, 6}, {8, 4, 26}, {30, 16, 48}},
     {{215, 145, 170}, {165, 105, 170}, {110, 80, 150}},
     {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {200, 200, 215}, {120, 80, 200}, {200, 220, 255}, {235, 210, 180},
     2, 100, 26, 5, F_STARS | F_PLANET, S_NONE, 2, P_SPARK, {0, 0, 0}, {0, 0, 0}, 23},
};
#define N_SCENE (sizeof SCENES / sizeof SCENES[0])

/* =====================================================================================================================
 * Parameters: the main loop writes them, the audio ISR reads them
 * ===================================================================================================================== */
static volatile uint8_t g_scene, g_tape = 40, g_space = 50, g_drift = 64, g_tone = 90;
static volatile uint8_t g_mel, g_chd, g_beat, g_hold, g_arp, g_drift_on;
static volatile int8_t g_oct;

/* main -> ISR: events (one writer each side) */
enum { EV_CHD_ON = 1, EV_CHD_OFF, EV_MEL_ON, EV_MEL_OFF, EV_NOTE_ON, EV_NOTE_OFF, EV_SCENE, EV_HOLD_OFF, EV_DRIFT_OFF,
       EV_PANIC };
#define EVQ 64u
static volatile uint32_t evq[EVQ], evq_w, evq_r;
static void post(uint32_t type, uint32_t a, uint32_t b)
{
    uint32_t w = evq_w;
    if (w - evq_r >= EVQ) return;               /* (full: a key lost rather than a queue broken) */
    evq[w % EVQ] = type << 16 | (a & 255u) << 8 | (b & 255u);
    evq_w = w + 1u;
}

/* ISR -> main: what to show (notes, chords, drums) */
enum { V_MEL, V_CHORD, V_KICK, V_SNARE };
#define VISQ 32u
static volatile uint32_t visq[VISQ], visq_w;
static void vis_push(uint32_t kind, uint32_t a, uint32_t b)
{
    uint32_t w = visq_w;
    visq[w % VISQ] = kind << 16 | (a & 255u) << 8 | (b & 255u);
    visq_w = w + 1u;
}
/* MIDI in (kit_midi.h): notes play the melody sound, a program change picks the scene */
static volatile int32_t prog_req = -1;
#define MIDI_NOTE(on, note, vel) post((on) ? EV_NOTE_ON : EV_NOTE_OFF, (note), (vel))
#define MIDI_PANIC() post(EV_PANIC, 0, 0)
#define MIDI_PROGRAM(n) (prog_req = (int32_t)(n))
#include "kit_midi.h"
static volatile int32_t ui_chord = -1;          /* the chord now (degree), -1 none */
static volatile uint32_t ui_auto_keys;          /* keys the band plays by itself, bit k */

/* =====================================================================================================================
 * Sound
 * ===================================================================================================================== */
static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (Dinghy's parabola) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

static const uint32_t INC_C9[12] = {            /* MIDI 120..131; lower octaves shift right */
    815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
static uint32_t note_inc(uint32_t n) { if (n > 127u) n = 127u; return INC_C9[n % 12u] >> (10u - n / 12u); }

static uint32_t a_rng = 0x2545F491u;            /* the ISR's dice */
static uint32_t rnd(void) { a_rng ^= a_rng << 13; a_rng ^= a_rng >> 17; a_rng ^= a_rng << 5; return a_rng; }

typedef struct { uint16_t att, dec, sus, rel, lvl; } adsr_t;    /* per 16 frames: attack step, decay / release Q16 */
static const adsr_t MEL_ENV[N_MEL] = {
    {5944, 65468, 30000, 65404, 66},            /* CHIP     4 ms, 0.35 s to 0.45, release 0.18 s */
    {528, 65488, 52000, 65428, 70},             /* FLUTE    45 ms, sustain 0.8 */
    {11888, 65510, 0, 65510, 70},               /* BELL     rings out, 0.9 s */
    {11888, 65483, 0, 65457, 84},               /* KALIMBA  0.45 s */
    {198, 65512, 49000, 65496, 58},             /* DREAM    120 ms in, 0.6 s out */
};
static const adsr_t CHD_ENV[N_CHD] = {
    {7926, 65521, 16384, 65468, 44},            /* KEYS  struck, 1.6 s to 0.25, release 0.35 s */
    {68, 65524, 55705, 65510, 30},              /* PAD   350 ms in, 0.9 s out */
    {132, 65524, 58982, 65506, 34},             /* GLOW  180 ms in, 0.8 s out */
};
static const adsr_t BASS_ENV = {7926, 65496, 30000, 65378, 92};

typedef struct {
    uint32_t ph, ph2, inc, env, fe, t, rng;
    int32_t amp, lp, vel;
    uint16_t delay;                             /* frames before it starts (a strum) */
    uint8_t stage, inst, note, key, src, ticks; /* stage 0 off 1 attack 2 decay 3 release; src 0 panel 1 MIDI 2 band */
    uint32_t age;
} voice_t;
#define NMEL 6u
#define NCHD 8u
static voice_t mel[NMEL], chd[NCHD], bass;
static uint32_t v_age;

static uint32_t env_next(voice_t *v, const adsr_t *a)
{
    uint32_t e = v->env;
    switch (v->stage) {
    case 1: e += a->att; if (e >= 65535u) { e = 65535u; v->stage = 2; } break;
    case 2: e = e > a->sus ? a->sus + (((e - a->sus) * a->dec) >> 16) : a->sus; break;
    case 3: e = (e * a->rel) >> 16; break;
    default: e = 0; break;
    }
    if (v->stage >= 2u && e < 24u && (v->stage == 3u || !a->sus)) { e = 0; v->stage = 0; }
    v->env = e;
    return e;
}

#define LOOP(EXPR) for (i = 0; i < 16u; i++) { int32_t s; EXPR; amp += st; buf[i] += (s * (amp >> 1)) >> 15; }

static uint32_t dream_lfo, glow_lfo;            /* shared slow wobbles */

static void mel_chunk(voice_t *v, int32_t *buf, uint32_t bend)
{
    const adsr_t *a = &MEL_ENV[v->inst];
    uint32_t i, ph = v->ph, ph2 = v->ph2, inc, e0, e1;
    int32_t amp, st, lp = v->lp, end;
    if (v->delay) { if (v->delay > 16u) { v->delay -= 16u; return; } v->delay = 0; }
    e0 = v->env;
    e1 = env_next(v, a);
    amp = (int32_t)((e0 * (uint32_t)v->vel) >> 15);
    end = (int32_t)((e1 * (uint32_t)v->vel) >> 15);
    st = (end - amp) >> 4;
    inc = (uint32_t)(((uint64_t)v->inc * bend) >> 16);
    v->t++;
    switch (v->inst) {
    case M_CHIP: {                              /* a 25 % pulse through a closing low-pass */
        int32_t k;
        v->fe = (v->fe * 65404u) >> 16;
        k = 6000 + (int32_t)((v->fe * 18000u) >> 16);
        LOOP(ph += inc; s = ph < 0x40000000u ? 24575 : -8191; lp += ((s - lp) * k) >> 15; s = lp)
        break;
    }
    case M_FLUTE: {                             /* sine and a breath, vibrato after a moment */
        int32_t d = v->t > 800u ? (int32_t)(v->t - 800u) : 0, m;
        uint32_t incv;
        if (d > 600) d = 600;
        ph2 += 7791324u;                        /* 5 Hz */
        m = (((sine(ph2) * 393) >> 15) * d * 7) >> 12;
        incv = inc + (uint32_t)((int32_t)(inc >> 16) * m);
        LOOP(ph += incv; v->rng = v->rng * 1664525u + 1013904223u;
             s = ((sine(ph) * 26000) >> 15) + ((sine(ph << 1) * 4500) >> 15) + ((int32_t)v->rng >> 21);
             lp += ((s - lp) * 16000) >> 15; s = lp)
        v->ph2 = ph2;
        ph2 = v->ph2;
        break;
    }
    case M_BELL: {                              /* FM at 3.5 : 1, the brightness dies away */
        int32_t mod;
        uint32_t inc2 = inc * 3u + (inc >> 1);
        v->fe = (v->fe * 65441u) >> 16;
        mod = (int32_t)((v->fe * 42000u) >> 16) + 3000;
        LOOP(ph += inc; ph2 += inc2; s = sine(ph + (uint32_t)(sine(ph2) * mod)))
        break;
    }
    case M_KALIMBA: {                           /* the old consoles' 4-bit triangle, a ping on top */
        int32_t ping;
        v->fe = (v->fe * 65239u) >> 16;
        ping = (int32_t)((v->fe * 9000u) >> 16);
        LOOP(ph += inc; { uint32_t q = ph >> 27; s = (int32_t)(q < 16u ? 15u - q : q - 16u) * 4369 - 32767; }
             s += (sine(ph << 2) * ping) >> 15; lp += ((s - lp) * 20000) >> 15; s = lp)
        break;
    }
    default: {                                  /* DREAM: two pulses, a slow width wobble, soft */
        uint32_t duty = 0x80000000u + (uint32_t)(sine(dream_lfo + v->age * 0x1000000u) * 19660);
        uint32_t inc2 = inc + (inc >> 8);
        LOOP(ph += inc; ph2 += inc2; s = (ph < duty ? 13000 : -13000) + (ph2 < duty ? 13000 : -13000);
             lp += ((s - lp) * 9000) >> 15; s = lp)
        break;
    }
    }
    v->ph = ph;
    if (v->inst != M_FLUTE) v->ph2 = ph2;
    v->lp = lp;
    v->amp = end;
}

static void chd_chunk(voice_t *v, int32_t *buf)
{
    const adsr_t *a = &CHD_ENV[v->inst];
    uint32_t i, ph = v->ph, ph2 = v->ph2, inc = v->inc, e0, e1;
    int32_t amp, st, lp = v->lp, end;
    if (v->delay) { if (v->delay > 16u) { v->delay -= 16u; return; } v->delay = 0; }
    e0 = v->env;
    e1 = env_next(v, a);
    amp = (int32_t)((e0 * (uint32_t)v->vel) >> 15);
    end = (int32_t)((e1 * (uint32_t)v->vel) >> 15);
    st = (end - amp) >> 4;
    switch (v->inst) {
    case C_KEYS: {                              /* a soft electric piano: FM 1 : 1, the bark fades */
        int32_t mod;
        uint32_t inc2 = inc + (inc >> 11);
        v->fe = (v->fe * 65483u) >> 16;
        mod = 2000 + (int32_t)((v->fe * 26000u) >> 16);
        LOOP(ph += inc; ph2 += inc2; s = sine(ph + (uint32_t)(sine(ph2) * mod)))
        break;
    }
    case C_PAD: {                               /* two pulses, a little apart, behind a low-pass */
        uint32_t inc2 = inc + (inc >> 8);
        LOOP(ph += inc; ph2 += inc2; s = (ph < 0x80000000u ? 12000 : -12000) + (ph2 < 0x4CCCCCCDu ? 14000 : -6000);
             lp += ((s - lp) * 5000) >> 15; s = lp)
        break;
    }
    default: {                                  /* GLOW: a sine organ, a slow chorus */
        int32_t m = (sine(glow_lfo + v->age * 0x28000000u) * 197) >> 15;
        uint32_t incv = inc + (uint32_t)((int32_t)(inc >> 16) * m);
        LOOP(ph += incv; s = ((sine(ph) * 22000) >> 15) + ((sine(ph << 1) * 8000) >> 15) + ((sine(ph * 3u) * 3000) >> 15))
        break;
    }
    }
    v->ph = ph;
    v->ph2 = ph2;
    v->lp = lp;
    v->amp = end;
}

static void bass_chunk(voice_t *v, int32_t *buf)
{
    uint32_t i, ph = v->ph, inc = v->inc, e0, e1;
    int32_t amp, st, lp = v->lp, end;
    e0 = v->env;
    e1 = env_next(v, &BASS_ENV);
    amp = (int32_t)((e0 * (uint32_t)v->vel) >> 15);
    end = (int32_t)((e1 * (uint32_t)v->vel) >> 15);
    st = (end - amp) >> 4;
    LOOP(ph += inc; { uint32_t q = ph >> 27; s = (int32_t)(q < 16u ? 15u - q : q - 16u) * 4369 - 32767; }
         lp += ((s - lp) * 12000) >> 15; s = lp)
    v->ph = ph;
    v->lp = lp;
    v->amp = end;
}

/* ---- drums: a kick, a snare or rim, a hat or shaker */
static struct { uint32_t ph, inc, env; int32_t amp, vel; } kick;
static struct { uint32_t ph, inc, env, dec; int32_t amp, vel, lp1, lp2, tone; } snr;
static struct { uint32_t env, dec, att; int32_t amp, vel, lp; } hat;
static uint32_t d_rng = 0x9E3779B9u;
#define KICK_LO 4674794u                        /* 48 Hz */

static void drums_chunk(int32_t *buf)
{
    uint32_t i;
    int32_t amp, st, end;
    if (kick.env) {
        uint32_t d = kick.inc - KICK_LO;
        kick.inc = KICK_LO + (((d >> 8) * 64748u) >> 8);   /* the pitch falls (30 ms) */
        amp = kick.amp;
        kick.env = (kick.env * 65404u) >> 16;              /* 0.18 s */
        if (kick.env < 24u) kick.env = 0;
        end = (int32_t)((kick.env * (uint32_t)kick.vel) >> 15);
        st = (end - amp) >> 4;
        for (i = 0; i < 16u; i++) { kick.ph += kick.inc; amp += st; buf[i] += (sine(kick.ph) * (amp >> 1)) >> 15; }
        kick.amp = end;
    }
    if (snr.env) {
        amp = snr.amp;
        snr.env = (snr.env * snr.dec) >> 16;
        if (snr.env < 24u) snr.env = 0;
        end = (int32_t)((snr.env * (uint32_t)snr.vel) >> 15);
        st = (end - amp) >> 4;
        for (i = 0; i < 16u; i++) {
            int32_t n, s;
            d_rng = d_rng * 1664525u + 1013904223u;
            n = (int32_t)d_rng >> 17;
            snr.lp1 += ((n - snr.lp1) * 16000) >> 15;
            snr.lp2 += ((snr.lp1 - snr.lp2) * 2600) >> 15;
            snr.ph += snr.inc;
            s = ((snr.lp1 - snr.lp2) * 3) / 2 + ((sine(snr.ph) * snr.tone) >> 15);
            amp += st;
            buf[i] += (s * (amp >> 1)) >> 15;
        }
        snr.amp = end;
    }
    if (hat.env || hat.att) {
        amp = hat.amp;
        if (hat.att) { hat.env += hat.att; if (hat.env >= 65535u) { hat.env = 65535u; hat.att = 0; } }
        else { hat.env = (hat.env * hat.dec) >> 16; if (hat.env < 24u) hat.env = 0; }
        end = (int32_t)((hat.env * (uint32_t)hat.vel) >> 15);
        st = (end - amp) >> 4;
        for (i = 0; i < 16u; i++) {
            int32_t n;
            d_rng = d_rng * 1664525u + 1013904223u;
            n = (int32_t)d_rng >> 17;
            hat.lp += ((n - hat.lp) * 11000) >> 15;
            amp += st;
            buf[i] += ((n - hat.lp) * (amp >> 1)) >> 15;
        }
        hat.amp = end;
    }
}

static void kick_hit(uint32_t vel) { kick.inc = 14608732u; kick.env = 65535u; kick.vel = (int32_t)(vel * 150u); kick.ph = 0; vis_push(V_KICK, 0, vel); }
static void snare_hit(uint32_t vel, int rim)
{
    snr.env = 65535u;
    snr.dec = rim ? 64748u : 65338u;            /* 30 ms, 0.12 s */
    snr.inc = rim ? 116869858u : 18504394u;     /* 1.2 kHz, 190 Hz */
    snr.tone = rim ? 9000 : 12000;
    snr.vel = (int32_t)(vel * (rim ? 70u : 96u));
    snr.ph = 0;
    vis_push(V_SNARE, 0, vel);
}
static void hat_hit(uint32_t vel, int shaker)
{
    hat.vel = (int32_t)(vel * (shaker ? 34u : 40u));
    hat.dec = shaker ? 65062u : 64748u;         /* 50 ms, 30 ms */
    if (shaker) { hat.att = 2378u; hat.env = 0; } else { hat.att = 0; hat.env = 65535u; }
}

/* ---- the beats: 16 steps a bar */
typedef struct { uint16_t kick, snare, rim, hat, shaker, root, fifth; uint8_t swing, gate; } beat_t;
#define B(a) ((uint16_t)(a))
static const beat_t BEATS[N_BEAT] = {
    /* LOFI: boom bap, lazy hats on the eighths */
    {B(1 << 0 | 1 << 10), B(1 << 4 | 1 << 12), 0, B(0x5555), 0, B(1 << 0 | 1 << 10), B(1 << 14), 3, 5},
    /* BOSSA: a soft kick, a clave on the rim, a shaker on every sixteenth */
    {B(1 << 0 | 1 << 3 | 1 << 8 | 1 << 11), 0, B(1 << 0 | 1 << 3 | 1 << 6 | 1 << 10 | 1 << 12), 0, B(0xFFFF),
     B(1 << 0 | 1 << 8), B(1 << 6 | 1 << 14), 0, 3},
    /* DREAMY: a heartbeat, a rim, a breath of shaker */
    {B(1 << 0), 0, B(1 << 8), 0, B(1 << 4 | 1 << 12), B(1 << 0), 0, 2, 14},
    /* NO DRUMS: only a long, low bass */
    {0, 0, 0, 0, 0, B(1 << 0), 0, 0, 14},
};

/* ---- notes, chords, the band */
static int32_t cur_deg = -1, user_deg = -1, latch_deg = -1;
static uint32_t chord_on, mel_pos = 4, burst, arp_j, bar_n, bass_ticks, last_run;

static uint32_t mel_pitch(uint32_t idx, int32_t oct)            /* a scale step from the scene's root */
{
    const scene_t *sc = &SCENES[g_scene % N_SCENE];
    int32_t p = 48 + sc->root + 12 * oct + 12 * (int32_t)(idx / 7u) + MODES[sc->mode][idx % 7u];
    return (uint32_t)(p < 12 ? 12 : p > 120 ? 120 : p);
}
static uint32_t chord_pitch(int32_t deg, uint32_t j)            /* the 7th chord's tone j, close around E3..Eb4 */
{
    const scene_t *sc = &SCENES[g_scene % N_SCENE];
    uint32_t pc = (sc->root + MODES[sc->mode][((uint32_t)deg + 2u * j) % 7u]) % 12u;
    return 52u + (pc + 8u) % 12u;
}

static voice_t *pick(voice_t *pool, uint32_t n)                 /* a free voice, else the quietest one letting go */
{
    uint32_t v, best = 0xFFFFFFFFu, pk = 0;
    for (v = 0; v < n; v++) {
        uint32_t score = !pool[v].stage ? 0u : pool[v].stage == 3u ? 65536u + pool[v].env : 0x40000000u - (0x3FFFFFFFu & ~pool[v].age);
        if (pool[v].stage && pool[v].stage != 3u) score = 0x40000000u + (pool[v].age & 0x3FFFFFFFu);
        if (score < best) { best = score; pk = v; }
    }
    return &pool[pk];
}

static void mel_play(uint32_t pitch, uint32_t vel, uint32_t src, uint32_t key, uint32_t ticks)
{
    voice_t *v = pick(mel, NMEL);
    uint32_t inst = g_mel % N_MEL;
    v->stage = 0;
    v->inc = note_inc(pitch);
    v->ph = 0; v->ph2 = 0; v->lp = 0; v->env = 0; v->amp = 0; v->fe = 65535u; v->t = 0; v->delay = 0;
    v->rng = 0x1234567u + pitch;
    v->inst = (uint8_t)inst;
    v->note = (uint8_t)pitch; v->key = (uint8_t)key; v->src = (uint8_t)src; v->ticks = (uint8_t)ticks;
    v->vel = (int32_t)(vel * 258u * MEL_ENV[inst].lvl >> 8);
    v->age = ++v_age;
    v->stage = 1;
    vis_push(V_MEL, pitch, vel);
}
static void mel_release(uint32_t src, uint32_t which)            /* which: the key (panel), the note (MIDI), any (band) */
{
    uint32_t v;
    for (v = 0; v < NMEL; v++)
        if (mel[v].stage && mel[v].stage != 3u && mel[v].src == src &&
            (src == 2u || (src == 0u ? mel[v].key : mel[v].note) == which))
            mel[v].stage = 3;
}

static void chord_release(void)
{
    uint32_t v;
    for (v = 0; v < NCHD; v++)
        if (chd[v].stage && chd[v].stage != 3u) chd[v].stage = 3;
    chord_on = 0;
    cur_deg = -1;
    ui_chord = -1;
}
static void chord_strike(int32_t deg, uint32_t vel, uint32_t strum)
{
    uint32_t j, inst = g_chd % N_CHD;
    for (j = 0; j < NCHD; j++)
        if (chd[j].stage && chd[j].stage != 3u) chd[j].stage = 3;
    for (j = 0; j < 4u; j++) {
        voice_t *v = pick(chd, NCHD);
        uint32_t p = chord_pitch(deg, j);
        v->stage = 0;
        v->inc = note_inc(p);
        v->ph = rnd(); v->ph2 = v->ph; v->lp = 0; v->env = 0; v->amp = 0; v->fe = 65535u; v->t = 0;
        v->delay = (uint16_t)(j * strum);
        v->inst = (uint8_t)inst;
        v->note = (uint8_t)p;
        v->vel = (int32_t)(vel * 258u * CHD_ENV[inst].lvl >> 8);
        v->age = ++v_age;
        v->stage = 1;
    }
    cur_deg = deg;
    chord_on = 1;
    ui_chord = deg;
    vis_push(V_CHORD, (uint32_t)deg, vel);
}

static void bass_play(uint32_t pitch, uint32_t vel, uint32_t gate)
{
    bass.inc = note_inc(pitch);
    bass.env = bass.stage ? bass.env : 0;
    bass.stage = 1;
    bass.vel = (int32_t)(vel * 258u * BASS_ENV.lvl >> 8);
    bass_ticks = gate;
}

static void drift_melody(uint32_t s16)
{
    const scene_t *sc = &SCENES[g_scene % N_SCENE];
    uint32_t p = g_drift, w = s16 == 0u ? 150u : s16 == 8u ? 120u : (s16 & 3u) == 0u ? 90u : 50u, r, k;
    int32_t pos = (int32_t)mel_pos, d;
    static const int8_t STEP[8] = {-2, -1, -1, 1, 1, 2, -3, 3};
    if ((rnd() & 127u) * 100u >= p * w) return;
    r = rnd();
    d = STEP[r & 7u];
    pos += d;
    if (pos < 0) pos = 1;
    if (pos > 13) pos = 12;
    if (!(GOOD[sc->mode] >> ((uint32_t)pos % 7u) & 1u)) pos += d >= 0 ? 1 : -1;
    if (pos < 0) pos = 0;
    if (pos > 13) pos = 13;
    if ((s16 == 0u || s16 == 8u) && cur_deg >= 0) {   /* on the strong beats: the nearest tone of the chord */
        int32_t best = pos, bd = 99, c;
        for (c = pos - 3; c <= pos + 3; c++) {
            int32_t rel, dd;
            if (c < 0 || c > 13) continue;
            rel = ((c % 7) - cur_deg + 14) % 7;
            dd = c > pos ? c - pos : pos - c;
            if ((rel == 0 || rel == 2 || rel == 4) && dd < bd) { bd = dd; best = c; }
        }
        pos = best;
    }
    mel_pos = (uint32_t)pos;
    k = 2u + (rnd() % 3u) * 2u;
    mel_play(mel_pitch(mel_pos, 0), 76u + rnd() % 40u, 2, 7u + mel_pos, k);
    if (p > 80u && s16 == 12u && (rnd() & 127u) < (p - 80u) * 2u && cur_deg >= 0) burst = 3;
}

static void band_step(uint32_t s16)             /* a sixteenth of the bar, with the transport running */
{
    const beat_t *b = &BEATS[g_beat % N_BEAT];
    const scene_t *sc = &SCENES[g_scene % N_SCENE];
    uint32_t v, h = rnd();
    for (v = 0; v < NMEL; v++)                  /* the band's notes end on their own */
        if (mel[v].src == 2u && mel[v].stage && mel[v].stage != 3u && mel[v].ticks && !--mel[v].ticks)
            mel[v].stage = 3;
    if (bass_ticks && !--bass_ticks && bass.stage && bass.stage != 3u) bass.stage = 3;
    if (s16 == 0u) {
        bar_n++;
        if (g_drift_on) {
            int32_t deg = user_deg >= 0 ? user_deg : latch_deg >= 0 ? latch_deg : sc->prog[bar_n % 8u];
            if (user_deg < 0 && latch_deg < 0 && (rnd() & 7u) == 0u) deg = SUBST[deg];
            chord_strike(deg, 100, 500);
        } else if (chord_on && cur_deg >= 0 && g_chd == C_KEYS)
            chord_strike(cur_deg, 96, 300);      /* a held chord, struck again each bar */
    }
    if (s16 == 10u && chord_on && cur_deg >= 0 && g_chd == C_KEYS && g_beat == B_LOFI && (h & 3u))
        chord_strike(cur_deg, 70, 200);         /* the lazy push */
    if (b->kick >> s16 & 1u) kick_hit(s16 ? 84u + (h & 15u) : 110u);
    else if (g_beat == B_LOFI && s16 == 7u && (h & 3u) == 0u) kick_hit(60);   /* a ghost */
    if (b->snare >> s16 & 1u) snare_hit(96u + (h >> 4 & 15u), 0);
    if (b->rim >> s16 & 1u) snare_hit(80u + (h >> 4 & 31u), 1);
    if (b->hat >> s16 & 1u) hat_hit(s16 & 2u ? 70u + (h >> 8 & 15u) : 100u, 0);
    if (b->shaker >> s16 & 1u) hat_hit((s16 & 3u) ? 50u + (h >> 8 & 15u) : 84u, 1);
    if (cur_deg >= 0) {
        uint32_t root = (sc->root + MODES[sc->mode][(uint32_t)cur_deg % 7u]) % 12u, bp = 36u + root;
        if (bp > 43u) bp -= 12u;
        if (b->root >> s16 & 1u) bass_play(bp, s16 ? 96u : 112u, b->gate);
        else if (b->fifth >> s16 & 1u) bass_play(bp + 7u, 88u, 2);
    }
    if (g_drift_on && !(s16 & 1u)) drift_melody(s16);
    if (burst && cur_deg >= 0) {                /* a little sparkle up the chord */
        uint32_t idx = (uint32_t)cur_deg + 2u * (3u - burst) + 7u;
        mel_play(mel_pitch(idx, 0), 70, 2, idx < 20u ? 7u + idx : 255u, 1);
        burst--;
    }
    if (g_arp && cur_deg >= 0) {
        uint32_t idx = (uint32_t)cur_deg + 2u * arp_j + 7u;
        arp_j = (arp_j + 1u) & 3u;
        mel_play(mel_pitch(idx, 0), 74u + (h >> 12 & 15u), 2, idx < 20u ? 7u + idx : 255u, 1);
    }
}

/* ticks: 24 a quarter from kit_clock while it runs; our own (arpeggio only) while it stands */
#define TQ 16u
static uint32_t tq_tick[TQ], tq_ofs[TQ], tq_n;
static void app_tick(uint32_t tick, uint32_t ofs) { if (tq_n < TQ) { tq_tick[tq_n] = tick; tq_ofs[tq_n] = ofs; tq_n++; } }
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

static void on_tick(uint32_t t, uint32_t free_run)
{
    uint32_t pos, s, off, sw;
    if (free_run) {                             /* stopped: only the arpeggio walks, in sixteenths */
        uint32_t v;
        if (t % 6u) return;
        for (v = 0; v < NMEL; v++)
            if (mel[v].src == 2u && mel[v].stage && mel[v].stage != 3u && mel[v].ticks && !--mel[v].ticks)
                mel[v].stage = 3;
        if (g_arp && cur_deg >= 0) {
            uint32_t idx = (uint32_t)cur_deg + 2u * arp_j + 7u;
            arp_j = (arp_j + 1u) & 3u;
            mel_play(mel_pitch(idx, 0), 80, 2, idx < 20u ? 7u + idx : 255u, 1);
        }
        return;
    }
    pos = t % 96u;
    s = pos / 6u;
    off = pos - s * 6u;
    sw = BEATS[g_beat % N_BEAT].swing;          /* the off-eighths a little late, the odd sixteenths half that */
    if (off == ((s & 3u) == 2u ? sw : (s & 1u) ? sw >> 1 : 0u)) band_step(s);
}

static void on_event(uint32_t e)
{
    uint32_t ty = e >> 16, a = e >> 8 & 255u, b = e & 255u;
    switch (ty) {
    case EV_CHD_ON:
        if (g_hold) {
            if (latch_deg == (int32_t)a) { latch_deg = -1; if (!g_drift_on) chord_release(); }
            else { latch_deg = (int32_t)a; chord_strike((int32_t)a, 106, 260); }
        } else { user_deg = (int32_t)a; chord_strike((int32_t)a, 106, 260); }
        break;
    case EV_CHD_OFF:
        if (user_deg == (int32_t)a) { user_deg = -1; if (!g_drift_on && latch_deg < 0) chord_release(); }
        break;
    case EV_MEL_ON: mel_play(mel_pitch(a - 7u, g_oct), b, 0, a, 0); break;
    case EV_MEL_OFF: mel_release(0, a); break;
    case EV_NOTE_ON: mel_play(a, b, 1, 255, 0); break;
    case EV_NOTE_OFF: mel_release(1, a); break;
    case EV_HOLD_OFF: if (latch_deg >= 0) { latch_deg = -1; if (user_deg < 0 && !g_drift_on) chord_release(); } break;
    case EV_DRIFT_OFF: mel_release(2, 0); if (user_deg < 0 && latch_deg < 0) chord_release(); break;
    case EV_SCENE: user_deg = latch_deg = -1; chord_release(); mel_release(2, 0); mel_pos = 4; break;
    default: {                                  /* EV_PANIC */
        uint32_t v;
        for (v = 0; v < NMEL; v++) if (mel[v].stage) mel[v].stage = 3;
        user_deg = latch_deg = -1;
        chord_release();
        if (bass.stage) bass.stage = 3;
        break;
    }
    }
}

/* ---- the lo-fi chain: tone, tape, echo and reverb (at half rate: dark and cheap) */
#define DLEN 22050u
static int16_t dl_buf[DLEN] POOL, dr_buf[DLEN] POOL;
static const uint16_t CLEN[8] = {557, 593, 641, 677, 569, 605, 653, 689};
static const uint16_t ALEN[4] = {277, 219, 283, 227};
static int16_t comb_mem[557 + 593 + 641 + 677 + 569 + 605 + 653 + 689] POOL;
static int16_t ap_mem[277 + 219 + 283 + 227] POOL;
/* fixed at build time: the audio interrupt runs before app_main, so nothing it touches may wait for set-up */
static int16_t *const comb_b[8] = {comb_mem, comb_mem + 557, comb_mem + 1150, comb_mem + 1791,
                                   comb_mem + 2468, comb_mem + 3037, comb_mem + 3642, comb_mem + 4295};
static int16_t *const ap_b[4] = {ap_mem, ap_mem + 277, ap_mem + 496, ap_mem + 779};
static uint16_t comb_i[8], ap_i[4];
static int32_t comb_f[8];
static int16_t tape_buf[1024] POOL;
static uint32_t tape_w, wow_ph, flut_ph, dw;
static int32_t tone_lp, drum_lp, hiss_lp, crk, d_fl, d_fr, wet_l, wet_r, wet_pl, wet_pr, half_x;
static int32_t mus[256], drm[256];
static uint32_t free_acc, free_tick, fx_rng = 0xC0FFEE11u;

static int16_t sat16(int32_t x) { return (int16_t)(x > 32767 ? 32767 : x < -32767 ? -32767 : x); }

static void reverb_half(int32_t in, uint32_t room, int32_t *ol, int32_t *or_)
{
    uint32_t c;
    int32_t sum[2] = {0, 0};
    for (c = 0; c < 8u; c++) {                  /* four combs a side */
        int16_t *b = comb_b[c];
        uint32_t i = comb_i[c];
        int32_t y = b[i];
        comb_f[c] = (y * 21299 + comb_f[c] * 11469) >> 15;   /* damping 0.35 */
        b[i] = sat16(in + ((comb_f[c] * (int32_t)room) >> 15));
        if (++i >= CLEN[c]) i = 0;
        comb_i[c] = (uint16_t)i;
        sum[c >> 2] += y;
    }
    for (c = 0; c < 4u; c++) {                  /* two allpasses a side */
        int16_t *b = ap_b[c];
        uint32_t i = ap_i[c];
        int32_t x = sum[c >> 1], y = b[i];
        b[i] = sat16(x + (y >> 1));
        sum[c >> 1] = y - x;
        if (++i >= ALEN[c]) i = 0;
        ap_i[c] = (uint16_t)i;
    }
    *ol = sum[0];
    *or_ = sum[1];
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, c, q = 0, run, bend, bpm, tape = g_tape, space = g_space, room, dt, fbk, cth;
    int32_t tone_k, vol, norm, drive, dry;
    while (evq_r != evq_w) { on_event(evq[evq_r % EVQ]); evq_r = evq_r + 1u; }
    tq_n = 0;
    clock_audio(n);                             /* the transport: its ticks for this block */
    run = clk_run;
    if (last_run && !run) {                     /* stopped: the band goes quiet, a held chord stays */
        mel_release(2, 0);
        if (bass.stage) bass.stage = 3;
        if (user_deg < 0 && latch_deg < 0) chord_release();
    }
    last_run = run;
    bpm = clk_tempo < 40u ? 40u : clk_tempo > 240u ? 240u : clk_tempo;
    if (!run) {                                 /* our own sixteenths for the arpeggio */
        uint32_t per = (FS * 60u) / (bpm * 24u);
        free_acc += n;
        while (free_acc >= per && tq_n < TQ) { free_acc -= per; tq_tick[tq_n] = free_tick++; tq_ofs[tq_n] = n - 1u - (free_acc < n ? free_acc : n - 1u); tq_n++; }
    }
    bend = pitch_q16(bend_q12());
    for (i = 0; i < n; i++) mus[i] = drm[i] = 0;
    dream_lfo += 623306u * (n >> 4);
    glow_lfo += 7012192u * (n >> 4);
    for (c = 0; c < n; c += 16u) {              /* in chunks of 16 frames; the ticks land on the chunk they fall in */
        uint32_t v;
        while (q < tq_n && tq_ofs[q] < c + 16u) { on_tick(tq_tick[q], !run); q++; }
        for (v = 0; v < NMEL; v++) if (mel[v].stage) mel_chunk(&mel[v], mus + c, bend);
        for (v = 0; v < NCHD; v++) if (chd[v].stage) chd_chunk(&chd[v], mus + c);
        if (bass.stage) bass_chunk(&bass, mus + c);
        drums_chunk(drm + c);
    }
    {
        uint32_t v, keys = 0;
        for (v = 0; v < NMEL; v++)
            if (mel[v].src == 2u && mel[v].stage && mel[v].stage != 3u && mel[v].key < 27u) keys |= 1u << mel[v].key;
        ui_auto_keys = keys;
    }
    /* the chain's settings for this block */
    tone_k = 1800 + (int32_t)(g_tone * g_tone * 2u);
    if (tone_k > 32767) tone_k = 32767;
    drive = 32768 + (int32_t)tape * 160;
    norm = (int32_t)((21845u << 15) / (uint32_t)drive);
    room = 25559u + space * 39u;                /* 0.78 .. 0.93 */
    fbk = 12452u + space * 52u;                 /* the echo's feedback 0.38 .. 0.58 */
    dt = 992250u / bpm;                         /* a dotted eighth, at half rate */
    if (dt > DLEN - 2u) dt = DLEN - 2u;
    dry = 32767 - (int32_t)space * 60;
    cth = tape / 10u;                           /* crackle: up to ~8 pops a second */
    vol = midi_vol_q15();
    for (i = 0; i < n; i++) {
        int32_t x, y, d, rp, fr, a0, a1;
        uint32_t dq;
        tone_lp += ((mus[i] - tone_lp) * tone_k) >> 15;
        drum_lp += ((drm[i] - drum_lp) * 18000) >> 15;
        x = tone_lp + drum_lp;
        /* tape: wow and flutter (a wobbling delay), a soft saturation, hiss and crackle */
        tape_buf[tape_w & 1023u] = sat16(x);
        if (!(i & 15u)) { wow_ph += 58435u * 16u; flut_ph += 633045u * 16u; }
        dq = 30720u + (uint32_t)((sine(wow_ph) * (int32_t)(tape * 120u)) >> 15) + (uint32_t)((sine(flut_ph) * (int32_t)(tape * 8u)) >> 15);
        rp = (int32_t)tape_w - (int32_t)(dq >> 8);
        fr = (int32_t)(dq & 255u);
        a0 = tape_buf[(uint32_t)rp & 1023u];
        a1 = tape_buf[(uint32_t)(rp - 1) & 1023u];
        y = a0 + (((a1 - a0) * fr) >> 8);
        tape_w++;
        y = (y * drive) >> 15;
        if (y > 32767) y = 32767;
        if (y < -32767) y = -32767;
        d = (((y * y) >> 15) * y) >> 15;
        y = (((3 * y - d) >> 1) * norm) >> 15;
        fx_rng ^= fx_rng << 13; fx_rng ^= fx_rng >> 17; fx_rng ^= fx_rng << 5;
        hiss_lp += (((int32_t)fx_rng >> 22) - hiss_lp) >> 2;
        y += (hiss_lp * (int32_t)tape) >> 8;
        if ((fx_rng >> 16) < cth) crk = (((int32_t)(fx_rng << 16) >> 20) * (int32_t)tape) >> 7;   /* soft dust, up to -24 dB */
        y += crk;
        crk = (crk * -14000) >> 15;
        if (tape > 100u) y &= ~(int32_t)((1u << ((tape - 100u) >> 3)) * 4u - 1u);
        /* space: echo and reverb on the pair of frames */
        if (i & 1u) {
            int32_t hin = (half_x + y) >> 1, rd, l_out, r_out, nl, rin;
            rd = (int32_t)dw - (int32_t)dt;
            if (rd < 0) rd += (int32_t)DLEN;
            l_out = dl_buf[rd];
            r_out = dr_buf[rd];
            d_fl += ((l_out - d_fl) * 14000) >> 15;
            d_fr += ((r_out - d_fr) * 14000) >> 15;
            nl = ((hin * (int32_t)space) >> 8) + ((d_fr * (int32_t)fbk) >> 15);
            dl_buf[dw] = sat16(nl);
            dr_buf[dw] = sat16((d_fl * (int32_t)fbk) >> 15);
            if (++dw >= DLEN) dw = 0;
            rin = (((hin * (int32_t)space) >> 7) + ((l_out + r_out) >> 2)) >> 4;
            wet_pl = wet_l; wet_pr = wet_r;
            reverb_half(rin, room, &wet_l, &wet_r);
            wet_l = (wet_l * 3) / 2 + l_out;
            wet_r = (wet_r * 3) / 2 + r_out;
        } else half_x = y;
        {
            int32_t wl = (i & 1u) ? wet_l : (wet_l + wet_pl) >> 1, wr = (i & 1u) ? wet_r : (wet_r + wet_pr) >> 1;
            int32_t dryv = (y * dry) >> 15, L = dryv + wl, R = dryv + wr;
            out[2u * i] += (L * vol) >> 15;
            out[2u * i + 1u] += (R * vol) >> 15;
        }
    }
}

/* =====================================================================================================================
 * MIDI in (kit_midi.h): notes play the melody sound, a program picks the scene
 * ===================================================================================================================== */
#include "kit_mirror.h"
#define BACKUP_STOP() (post(EV_PANIC, 0, 0), clock_stop())
#include "kit_backup.h"

/* =====================================================================================================================
 * Settings
 * ===================================================================================================================== */
#define SET_VER 1u
static struct {
    uint8_t ver, scene, tape, space, drift, tone, mel, chd, beat, hold, arp, ch, sync_int, tempo;
    int8_t oct;
    uint8_t pad;
} set = {SET_VER, 0, 40, 50, 64, 90, M_CHIP, C_KEYS, B_LOFI, 0, 0, 0, 0, 80, 0, 0};

static void set_check(void)
{
    if (set.scene >= N_SCENE) set.scene = 0;
    if (set.tape > 127u) set.tape = 40;
    if (set.space > 127u) set.space = 50;
    if (set.drift > 127u) set.drift = 64;
    if (set.tone > 127u) set.tone = 90;
    if (set.mel >= N_MEL) set.mel = 0;
    if (set.chd >= N_CHD) set.chd = 0;
    if (set.beat >= N_BEAT) set.beat = 0;
    set.hold &= 1u; set.arp &= 1u; set.sync_int &= 1u;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = SCENES[set.scene].bpm;
    if (set.oct < -2 || set.oct > 2) set.oct = 0;
}
static void set_apply(void)
{
    g_scene = set.scene; g_tape = set.tape; g_space = set.space; g_drift = set.drift; g_tone = set.tone;
    g_mel = set.mel; g_chd = set.chd; g_beat = set.beat; g_hold = set.hold; g_arp = set.arp; g_oct = set.oct;
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
}

/* =====================================================================================================================
 * The picture: 120 x 120 pixels, drawn twice the size, with scanlines
 * ===================================================================================================================== */
#define LW 120u
static uint16_t lb[LW * LW] POOL;               /* this frame */
static uint16_t bgimg[LW * LW] POOL;            /* the sky, baked when the scene changes */
static uint8_t hmap[3][256];
static int32_t scroll[3];                       /* Q8 pixels */
static uint32_t frame_n, v_rng = 0x51F15EEDu, glow_pulse, chord_flash, tape_shown;
static const scene_t *SC;

static uint32_t vr(void) { v_rng ^= v_rng << 13; v_rng ^= v_rng >> 17; v_rng ^= v_rng << 5; return v_rng; }

static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static uint16_t dith(int32_t r, int32_t g, int32_t b, uint32_t x, uint32_t y)
{
    int32_t t = BAYER[(y & 3u) * 4u + (x & 3u)];
    r += t >> 1; g += t >> 2; b += t >> 1;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    return RGB(r, g, b);
}
static uint16_t c565(const uint8_t *c) { return RGB(c[0], c[1], c[2]); }
static uint16_t mix565(uint16_t a, uint16_t b) { return (uint16_t)(((a >> 1) & 0x7BEFu) + ((b >> 1) & 0x7BEFu)); }
static uint16_t dark565(uint16_t c) { return (uint16_t)(c - ((c >> 2) & 0x39E7u)); }
static uint16_t half565(uint16_t c) { return (uint16_t)((c >> 1) & 0x7BEFu); }
static uint16_t add565(uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)(a >> 11) + (b >> 11), g = ((a >> 5) & 63u) + ((b >> 5) & 63u), bl = (a & 31u) + (b & 31u);
    if (r > 31u) r = 31u;
    if (g > 63u) g = 63u;
    if (bl > 31u) bl = 31u;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static void lerp3(const uint8_t *a, const uint8_t *b, int32_t t, int32_t *o)   /* t 0..256 */
{
    o[0] = a[0] + (((b[0] - a[0]) * t) >> 8);
    o[1] = a[1] + (((b[1] - a[1]) * t) >> 8);
    o[2] = a[2] + (((b[2] - a[2]) * t) >> 8);
}
static inline void pset(int32_t x, int32_t y, uint16_t c)
{
    if ((uint32_t)x < LW && (uint32_t)y < LW) lb[(uint32_t)y * LW + (uint32_t)x] = c;
}
static inline uint16_t pget(int32_t x, int32_t y)
{
    return (uint32_t)x < LW && (uint32_t)y < LW ? lb[(uint32_t)y * LW + (uint32_t)x] : 0;
}

/* ---- the landscape's shapes */
static void gen_layer(uint8_t *h, uint32_t seed, uint32_t amp, uint32_t rough)
{
    uint32_t x, p1 = seed * 0x9E3779B9u, p2 = p1 * 7u + 0x3C6EF372u, p3 = p2 * 13u + 0x1234567u, p4 = p3 * 5u + 0x89ABCDEu;
    uint32_t f1 = 1u + seed % 2u, f2 = 3u + seed % 3u, f3 = 7u + seed % 5u, f4 = 13u + seed % 7u;
    for (x = 0; x < 256u; x++) {
        int32_t v = (sine(x * (f1 << 24) + p1) * 10 + sine(x * (f2 << 24) + p2) * 5 +
                     sine(x * (f3 << 24) + p3) * (int32_t)rough / 2 + sine(x * (f4 << 24) + p4) * (int32_t)rough / 4) / 17;
        int32_t hh = ((v + 32768) * (int32_t)amp) >> 16;
        h[x] = (uint8_t)(hh < 0 ? 0 : hh > 120 ? 120 : hh);
    }
}

typedef struct { uint8_t w, h; const char *const *rows; } sprite_t;
static const char *const PINE_L[] = {"...1...", "..111..", "..121..", ".11111.", "..111..", ".11211.", "1111111", ".11111.",
                                     "1112111", "1111111", "...3...", "...3..."};
static const char *const PINE_S[] = {"..1..", ".111.", "..1..", ".121.", "11111", ".111.", "11211", "..3.."};
static const char *const ROUND_L[] = {"..11111..", ".1112111.", "111122111", "111121111", "111111111", ".1111111.",
                                      "..11111..", "....3....", "....3....", "....3...."};
static const char *const ROUND_S[] = {".111.", "11211", "11111", ".111.", "..3..", "..3.."};
static const char *const CACT_L[] = {"...1...", "..121..", "..121..", "1.121..", "1.121.1", "11121.1", "..12111", "..121..",
                                     "..121..", "..121..", "..121.."};
static const char *const CACT_S[] = {"..1..", ".121.", "1121.", "1121.", ".1211", ".121.", ".121."};
static const sprite_t SPRITES[4][2] = {
    {{0, 0, 0}, {0, 0, 0}},
    {{7, 12, PINE_L}, {5, 8, PINE_S}},
    {{9, 10, ROUND_L}, {5, 6, ROUND_S}},
    {{7, 11, CACT_L}, {5, 7, CACT_S}},
};
#define NTREE 28u
static struct { uint8_t x, big; } trees[NTREE];
static uint32_t n_trees;

#define NSTAR 46u
static struct { uint8_t x, y, ph, sp; } stars[NSTAR];
#define NCLOUD 4u
static struct { int32_t x; uint8_t y, w, sp; } clouds[NCLOUD];

#define NPART 40u
typedef struct { int16_t x, y, vx, vy; uint8_t life, max, kind, ph; } part_t;   /* x, y in 1/16 pixel */
static part_t parts[NPART];

static void spawn(uint32_t kind, int32_t x, int32_t y)
{
    uint32_t i;
    part_t *p = 0;
    for (i = 0; i < NPART; i++) if (!parts[i].life) { p = &parts[i]; break; }
    if (!p) return;
    p->kind = (uint8_t)kind;
    p->x = (int16_t)(x * 16);
    p->y = (int16_t)(y * 16);
    p->ph = (uint8_t)vr();
    switch (kind) {
    case P_PETAL: p->vx = (int16_t)(4 + (vr() & 7)); p->vy = (int16_t)(2 + (vr() & 3)); p->max = 150; break;
    case P_FIREFLY: p->vx = (int16_t)((int32_t)(vr() & 7) - 3); p->vy = (int16_t)((int32_t)(vr() & 7) - 4); p->max = 110; break;
    case P_SHOOT: p->vx = -38; p->vy = 15; p->max = 20; break;
    case P_SNOW: p->vx = 0; p->vy = (int16_t)(5 + (vr() & 7)); p->max = 255; break;
    case P_DUST: p->vx = (int16_t)((int32_t)(vr() & 3) - 1); p->vy = (int16_t)(-1 - (int32_t)(vr() & 3)); p->max = 90; break;
    default: p->vx = 0; p->vy = 0; p->max = 26; break;
    }
    p->life = p->max;
}

static void bake_scene(void)
{
    uint32_t x, y, i;
    int32_t c[3];
    SC = &SCENES[g_scene % N_SCENE];
    for (y = 0; y < LW; y++) {                  /* the sky, dithered */
        int32_t t;
        if (y < 40u) { t = (int32_t)(y * 256u / 40u); lerp3(SC->sky[0], SC->sky[1], t, c); }
        else if (y < 84u) { t = (int32_t)((y - 40u) * 256u / 44u); lerp3(SC->sky[1], SC->sky[2], t, c); }
        else { c[0] = SC->sky[2][0]; c[1] = SC->sky[2][1]; c[2] = SC->sky[2][2]; }
        for (x = 0; x < LW; x++) {
            int32_t r = c[0], g = c[1], b = c[2];
            if (SC->flags & F_PLANET) {         /* a nebula across the dark */
                int32_t n1 = sine(x * 0x02800000u + sine(y * 0x03000000u) * 3000);
                int32_t n2 = sine(y * (1u << 25) + 0x40000000u + sine(x * 0x01C00000u) * 4000);
                int32_t a = (n1 + n2) >> 9;     /* -128..128 */
                if (a > 20) { r += (a - 20) * 60 >> 7; g += (a - 20) * 10 >> 7; b += (a - 20) * 80 >> 7; }
                if (a < -40) { g += (-40 - a) * 30 >> 7; b += (-40 - a) * 40 >> 7; }
            }
            bgimg[y * LW + x] = dith(r, g, b, x, y);
        }
    }
    gen_layer(hmap[0], SC->seed, SC->amp[0], 3);
    gen_layer(hmap[1], SC->seed * 3u + 1u, SC->amp[1], 5);
    gen_layer(hmap[2], SC->seed * 5u + 2u, SC->amp[2], 2);
    if (SC->flags & F_MESA)
        for (x = 0; x < 256u; x++) { hmap[0][x] = (uint8_t)(hmap[0][x] / 7u * 7u); hmap[1][x] = (uint8_t)(hmap[1][x] / 5u * 5u); }
    n_trees = 0;
    if (SC->sprite) {                           /* where the trees stand */
        uint32_t gap = SC->sprite == S_CACTUS ? 26u : SC->sprite == S_ROUND ? 16u : (SC->flags & F_FOG) ? 5u : 9u;
        v_rng = 0x51F15EEDu + SC->seed;
        for (x = vr() % gap; x < 256u && n_trees < NTREE; x += gap + vr() % (gap + 1u)) {
            trees[n_trees].x = (uint8_t)x;
            trees[n_trees].big = (uint8_t)(vr() % 3u != 0u);
            n_trees++;
        }
    }
    for (i = 0; i < NSTAR; i++) {
        stars[i].x = (uint8_t)(vr() % LW);
        stars[i].y = (uint8_t)(vr() % ((SC->flags & F_PLANET) ? 110u : 64u));
        stars[i].ph = (uint8_t)vr();
        stars[i].sp = (uint8_t)(1u + vr() % 3u);
    }
    for (i = 0; i < NCLOUD; i++) {
        clouds[i].x = (int32_t)(vr() % 160u) * 256;
        clouds[i].y = (uint8_t)(10u + vr() % 34u);
        clouds[i].w = (uint8_t)(9u + vr() % 9u);
        clouds[i].sp = (uint8_t)(20u + vr() % 40u);
    }
    for (i = 0; i < NPART; i++) parts[i].life = 0;
}

static int32_t layer_top(uint32_t l, int32_t x) { return (int32_t)SC->base[l] - hmap[l][(uint32_t)(x + (scroll[l] >> 8)) & 255u]; }

static void draw_sprite(const sprite_t *s, int32_t x0, int32_t ybot, const uint16_t *col)
{
    uint32_t r, c;
    for (r = 0; r < s->h; r++)
        for (c = 0; c < s->w; c++) {
            char ch = s->rows[r][c];
            if (ch != '.') pset(x0 + (int32_t)c, ybot - (int32_t)s->h + 1 + (int32_t)r, col[ch - '1']);
        }
}

static void draw_disc(int32_t cx, int32_t cy, int32_t r, int32_t g, uint16_t core, uint16_t glowc, int moon)
{
    int32_t x, y, R = r + g;
    for (y = -R; y <= R; y++)
        for (x = -R; x <= R; x++) {
            int32_t d2 = x * x + y * y, px = cx + x, py = cy + y;
            if (d2 <= r * r) {
                if (moon && (x - 3) * (x - 3) + (y + 2) * (y + 2) <= r * r) continue;   /* the crescent's shadow */
                pset(px, py, core);
            } else if (g && d2 <= R * R) {                     /* the glow: dithered rings, thinner outwards */
                int32_t dd = d2 - r * r, span = R * R - r * r, lvl = 16 - (dd * 16) / (span ? span : 1);
                if ((uint32_t)px < LW && (uint32_t)py < LW && BAYER[((uint32_t)py & 3u) * 4u + ((uint32_t)px & 3u)] < (uint32_t)lvl)
                    lb[py * (int32_t)LW + px] = mix565(lb[py * (int32_t)LW + px], glowc);
            }
        }
}

static void draw_planet(void)
{
    int32_t cx = 34, cy = 136, r = 58, x, y;
    uint16_t band[3] = {c565(SC->lay[0]), c565(SC->lay[1]), c565(SC->lay[2])};
    uint16_t ring = c565(SC->cloud_c), shade;
    for (y = cy - r; y < (int32_t)LW; y++)
        for (x = 0; x < cx + r && x < (int32_t)LW; x++) {
            int32_t dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy, b;
            uint16_t c;
            if (d2 > r * r) continue;
            b = (dy + 70 + (sine((uint32_t)x * 0x04000000u + frame_n * 0x00400000u) >> 13)) / 6;
            c = band[(uint32_t)b % 3u];
            if (d2 > (r - 5) * (r - 5) || dx + dy > 30) c = dark565(c);
            if (dx + dy > 52) c = dark565(c);
            if (dx + dy < -60 && BAYER[((uint32_t)y & 3u) * 4u + ((uint32_t)x & 3u)] < 6u) c = add565(c, RGB(40, 30, 40));
            pset(x, y, c);
        }
    shade = dark565(ring);
    for (y = 60; y < (int32_t)LW; y++)          /* the ring, tilted: in front of the planet below its middle */
        for (x = 0; x < (int32_t)LW; x++) {
            int32_t dx = x - cx, dy = y - cy + dx * 2 / 5, e = dx * dx * 144 + dy * dy * 9216, a = 9216 * 144;
            int32_t front = dy > 0, inside = (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
            if (e > a * 85 / 100 && e < a * 118 / 100 && (front || !inside))
                pset(x, y, e < a ? ring : shade);
        }
}

static void draw_aurora(void)
{
    uint32_t x;
    for (x = 0; x < LW; x++) {
        int32_t cy = 40 + (sine(x * 0x02400000u + frame_n * 0x00900000u) * 8 >> 15) +
                     (sine(x * 0x05800000u - frame_n * 0x00D00000u) * 4 >> 15), y;
        int32_t str = 14 + (sine(x * 0x01800000u + frame_n * 0x00500000u) * 10 >> 15);   /* 4..24 */
        for (y = cy - 26; y <= cy + 2; y++) {
            int32_t lvl = y > cy - 6 ? (cy + 3 - y) * str / 9 : (y - (cy - 27)) * str / 21;
            uint16_t c;
            if (y < 0 || lvl <= 0) continue;
            if (BAYER[((uint32_t)y & 3u) * 4u + (x & 3u)] >= (uint32_t)lvl) continue;
            c = y < cy - 16 ? RGB(70, 24, 80) : y < cy - 8 ? RGB(20, 80, 80) : RGB(30, 120, 70);
            lb[(uint32_t)y * LW + x] = add565(lb[(uint32_t)y * LW + x], c);
        }
    }
}

static void draw_cloud(int32_t cx, int32_t cy, int32_t w, uint16_t top, uint16_t bot)
{
    int32_t pu[3][3] = {{-w / 2, 1, w / 3}, {0, -1, w * 2 / 5}, {w / 2, 1, w / 3}}, k, x, y;
    for (k = 0; k < 3; k++)
        for (y = -pu[k][2]; y <= pu[k][2]; y++)
            for (x = -pu[k][2]; x <= pu[k][2]; x++) {
                int32_t py = cy + pu[k][1] + y, px = cx + pu[k][0] + x;
                if (x * x + y * y > pu[k][2] * pu[k][2] || py > cy + 3) continue;
                pset(px, py, py > cy + 1 ? bot : py > cy - 1 && BAYER[((uint32_t)py & 3u) * 4u + ((uint32_t)px & 3u)] < 8u ? bot : top);
            }
}

static void particles(void)
{
    uint32_t i;
    uint16_t pc = c565(SC->part_c);
    for (i = 0; i < NPART; i++) {
        part_t *p = &parts[i];
        int32_t x, y;
        if (!p->life) continue;
        p->life--;
        p->ph++;
        switch (p->kind) {
        case P_PETAL: p->x = (int16_t)(p->x + p->vx + (sine((uint32_t)p->ph * 0x06000000u) >> 12)); p->y = (int16_t)(p->y + p->vy); break;
        case P_FIREFLY:
            if (!(p->ph & 7u)) { p->vx = (int16_t)(p->vx + (int32_t)(vr() % 5u) - 2); p->vy = (int16_t)(p->vy + (int32_t)(vr() % 5u) - 2); }
            if (p->vx > 6) p->vx = 6;
            if (p->vx < -6) p->vx = -6;
            if (p->vy > 4) p->vy = 4;
            if (p->vy < -5) p->vy = -5;
            p->x = (int16_t)(p->x + p->vx); p->y = (int16_t)(p->y + p->vy);
            break;
        case P_SNOW: p->x = (int16_t)(p->x + (sine((uint32_t)p->ph * 0x04000000u + i * 0x1000000u) >> 12)); p->y = (int16_t)(p->y + p->vy); break;
        default: p->x = (int16_t)(p->x + p->vx); p->y = (int16_t)(p->y + p->vy); break;
        }
        x = p->x >> 4;
        y = p->y >> 4;
        if (y >= (int32_t)LW || x < -8 || x >= (int32_t)LW + 8) { p->life = 0; continue; }
        switch (p->kind) {
        case P_PETAL: pset(x, y, (p->ph & 8u) ? pc : C_WHITE); if (p->ph & 4u) pset(x + 1, y, pc); break;
        case P_FIREFLY: {
            uint32_t a = p->life > p->max / 2u ? p->max - p->life : p->life, on = (p->ph >> 3) & 3u;
            if (a < 6u || on == 3u) break;
            pset(x, y, pc);
            if (on == 1u) { pset(x - 1, y, mix565(pget(x - 1, y), pc)); pset(x + 1, y, mix565(pget(x + 1, y), pc));
                            pset(x, y - 1, mix565(pget(x, y - 1), pc)); pset(x, y + 1, mix565(pget(x, y + 1), pc)); }
            break;
        }
        case P_SHOOT: {
            int32_t k;
            pset(x, y, C_WHITE);
            for (k = 1; k < 7; k++) pset(x + k * 2 + (k & 1), y - k, k < 3 ? pc : mix565(pget(x + k * 2 + (k & 1), y - k), pc));
            break;
        }
        case P_SNOW: pset(x, y, pc); if (p->vy > 9) pset(x, y + 1, mix565(pget(x, y + 1), pc)); break;
        case P_DUST: if ((p->ph & 3u) != 3u) pset(x, y, mix565(pget(x, y), pc)); break;
        default: {                              /* a sparkle: a plus that shrinks */
            uint32_t s = p->life > 16u ? 2u : p->life > 7u ? 1u : 0u;
            pset(x, y, C_WHITE);
            if (s) { pset(x - 1, y, pc); pset(x + 1, y, pc); pset(x, y - 1, pc); pset(x, y + 1, pc); }
            if (s > 1u) { pset(x - 2, y, half565(pc)); pset(x + 2, y, half565(pc)); pset(x, y - 2, half565(pc)); pset(x, y + 2, half565(pc)); }
            break;
        }
        }
    }
}

static void render_scene(uint32_t moving)
{
    uint32_t i, x, y;
    int32_t l;
    uint16_t lay[3], tcol[3];
    for (i = 0; i < LW * LW; i++) lb[i] = bgimg[i];
    for (l = 0; l < 3; l++) {                   /* the world drifts: faster when the music plays */
        static const int32_t SPD[3] = {10, 26, 64};
        scroll[l] += SPD[l] * (moving ? 3 : 1);
    }
    if (SC->flags & F_STARS)
        for (i = 0; i < NSTAR; i++) {
            uint32_t b = (stars[i].ph + frame_n * stars[i].sp) & 63u;
            uint16_t c = b < 20u ? RGB(255, 255, 240) : b < 44u ? RGB(150, 155, 190) : RGB(70, 72, 110);
            if (glow_pulse > 2u && (i & 3u) == 0u) c = C_WHITE;
            pset(stars[i].x, stars[i].y, add565(pget(stars[i].x, stars[i].y), c));
        }
    if (SC->flags & F_AURORA) draw_aurora();
    if (SC->cel) draw_disc(SC->cx, SC->cy, SC->cr, SC->cel == 2u ? 3 + (int32_t)glow_pulse / 2 : 5 + (int32_t)glow_pulse,
                           c565(SC->cel_c), c565(SC->glow_c), SC->cel == 2u && !(SC->flags & F_PLANET));
    if (SC->flags & F_CLOUDS) {
        uint16_t top = c565(SC->cloud_c), bot = mix565(c565(SC->cloud_c), c565(SC->sky[1]));
        for (i = 0; i < NCLOUD; i++) {
            clouds[i].x -= clouds[i].sp * (moving ? 2 : 1);
            if (clouds[i].x < -40 * 256) clouds[i].x = (int32_t)(LW + 30u) * 256;
            draw_cloud(clouds[i].x >> 8, clouds[i].y, clouds[i].w, top, bot);
        }
    }
    if (SC->flags & F_PLANET) draw_planet();
    for (i = 0; i < 3u; i++) lay[i] = c565(SC->lay[i]);
    tcol[0] = c565(SC->tree[0]); tcol[1] = c565(SC->tree[1]); tcol[2] = c565(SC->tree[2]);
    if (!(SC->flags & F_PLANET)) {
        uint32_t nl = (SC->flags & F_LAKE) ? 2u : 3u;
        for (l = 0; l < (int32_t)nl; l++) {
            uint16_t ridge = add565(lay[l], RGB(18, 18, 18)), snow = RGB(240, 244, 252);
            for (x = 0; x < LW; x++) {
                int32_t top = layer_top((uint32_t)l, (int32_t)x), hh = (int32_t)SC->base[l] - top, yy;
                int32_t cap = (SC->flags & F_SNOWCAP) && l < 2 && hh > (int32_t)SC->amp[l] * 5 / 8 ? (hh - (int32_t)SC->amp[l] * 5 / 8) / 2 + 1 : 0;
                if (top < 0) top = 0;
                for (yy = top; yy < (int32_t)LW; yy++) {
                    uint16_t c = lay[l];
                    if (yy == top) c = ridge;
                    if (yy - top < cap && (yy - top < cap - 1 || BAYER[((uint32_t)yy & 3u) * 4u + (x & 3u)] < 8u)) c = snow;
                    lb[(uint32_t)yy * LW + x] = c;
                }
            }
            if ((SC->flags & F_FOG) && l == 1) {   /* mist between the hills */
                for (y = 58; y < 100u; y++) {
                    int32_t lvl = 9 - ((int32_t)y - 80) * ((int32_t)y - 80) / 50 + (sine(frame_n * 0x00600000u + y * 0x08000000u) >> 13);
                    uint16_t fogc = c565(SC->cloud_c);
                    for (x = 0; x < LW; x++)
                        if ((int32_t)BAYER[(y & 3u) * 4u + (x & 3u)] < lvl) lb[y * LW + x] = mix565(lb[y * LW + x], fogc);
                }
            }
            if (SC->sprite && l == (int32_t)SC->host)  /* the trees on their layer, moving with it */
                for (i = 0; i < n_trees; i++) {
                    const sprite_t *s = &SPRITES[SC->sprite][trees[i].big ? 0 : 1];
                    int32_t tx = ((int32_t)trees[i].x - (scroll[l] >> 8)) & 255;
                    if (tx > (int32_t)LW + 8) continue;
                    draw_sprite(s, tx - (int32_t)s->w / 2, layer_top((uint32_t)l, tx) + 2, tcol);
                }
        }
    }
    if (SC->flags & F_LAKE) {                   /* the water: the world upside down, rippling */
        int32_t wl = SC->base[1];
        uint16_t tint = c565(SC->lay[2]);
        for (y = (uint32_t)wl; y < LW; y++) {
            int32_t src = 2 * wl - (int32_t)y - 1, o = sine(y * 0x0C000000u + frame_n * (1u << 25)) >> 14;
            if (src < 0) src = 0;
            for (x = 0; x < LW; x++) {
                int32_t sx = (int32_t)x + o;
                uint16_t c;
                if (sx < 0) sx = 0;
                if (sx >= (int32_t)LW) sx = LW - 1;
                c = mix565(half565(lb[(uint32_t)src * LW + (uint32_t)sx]), tint);
                if (y == (uint32_t)wl) c = mix565(c, RGB(120, 130, 170));
                lb[y * LW + x] = c;
            }
            if (SC->cel) {                      /* the moon's path on the water */
                int32_t k, n = 1 + ((int32_t)y - wl) / 6;
                for (k = 0; k < n; k++) {
                    uint32_t r = vr();
                    if (r & 1u) pset(SC->cx + (int32_t)(r >> 8 & 15u) - 7 + o, (int32_t)y, RGB(200, 200, 170));
                }
            }
        }
    }
    particles();
}

/* ---- onto the screen: each pixel twice the size, every other line a little darker, tape trouble when TAPE is high */
static void expand(void)
{
    uint32_t y, x, tape = g_tape, scan = tape > 16u, band_y = (frame_n * 3u) % 160u;
    lcd_sync();                                 /* the last frame may still be on its way */
    cv_w = 240; cv_h = 240; cv_oy = 0;
    for (y = 0; y < LW; y++) {
        const uint16_t *src = lb + y * LW;
        uint16_t *d0 = cv_px + (2u * y) * 240u, *d1 = d0 + 240u;
        int32_t j = 0;
        uint32_t noisy = tape > 100u && y >= band_y && y < band_y + 3u;
        if (tape > 64u && (vr() & 127u) < (tape - 64u) / 8u) j = (int32_t)(vr() % 3u) - 1;
        for (x = 0; x < LW; x++) {
            int32_t sx = (int32_t)x - j;
            uint16_t c = src[sx < 0 ? 0 : sx >= (int32_t)LW ? LW - 1u : (uint32_t)sx], a, b;
            if (noisy && (vr() & 3u) == 0u) c = add565(c, RGB(90, 90, 90));
            a = swap16(c);
            b = scan ? swap16(dark565(c)) : a;
            d0[2u * x] = a; d0[2u * x + 1u] = a;
            d1[2u * x] = b; d1[2u * x + 1u] = b;
        }
    }
}

/* ---- words on top */
static void cv_darken(int32_t y0, int32_t y1)
{
    int32_t i;
    for (i = y0 * 240; i < y1 * 240; i++) cv_px[i] = swap16(half565(half565(swap16(cv_px[i]))));
}
static void text_sh(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* with a shadow */
{
    cv_text(x + 1, y + 1, f, s, C_BLACK);
    cv_text(x + 2, y + 2, f, s, C_BLACK);
    cv_text(x, y, f, s, c);
}
static void text_c(int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { text_sh((240 - text_w(f, s)) / 2, y, f, s, c); }

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}

static char pop_txt[32];
static int32_t pop_val = -1;                    /* 0..127: a bar under the words; -1 none */
static uint32_t pop_t, pop_on, title_t, title_on;
static void popup(const char *a, const char *b, int32_t val)
{
    char *p = put(pop_txt, a);
    if (b) { p = put(p, "  "); put(p, b); }
    pop_val = val;
    pop_t = fm1_ms;
    pop_on = 1;
}

static const char *const HELP[] = {
    "LEFT 7 KEYS   CHORDS", "OTHER KEYS    MELODY", "PLAY   BEAT ON/OFF", "SEQ    DRIFT (PLAYS ITSELF)",
    "FX     BEAT STYLE", "ENV    HOLD CHORDS", "ARP    ARPEGGIO", "PRESETS     SCENE",
    "ALGORITHM   MELODY SOUND", "SELECT      CHORD SOUND", "K1 TAPE   K2 SPACE", "K3 DRIFT  K4 TONE"};

static void hud(uint32_t page, uint32_t run)
{
    char s[40], *p;
    uint16_t acc = c565(SC->part_c);
    if (page == 1u) {                           /* how to play */
        uint32_t i;
        cv_darken(0, 240);
        text_c(4, &FONT_S, "HOW TO PLAY", acc);
        for (i = 0; i < sizeof HELP / sizeof HELP[0]; i++) text_sh(10, 24 + (int32_t)i * 17, &FONT_S, HELP[i], RGB(225, 225, 225));
        return;
    }
    if (page == 2u) {                           /* settings */
        cv_darken(0, 240);
        text_c(10, &FONT_S, "SETTINGS", acc);
        p = put(s, "K1 MIDI CH   ");
        if (set.ch) put_u(p, set.ch); else put(p, "OMNI");
        text_sh(20, 50, &FONT_S, s, RGB(225, 225, 225));
        text_sh(20, 76, &FONT_S, set.sync_int ? "K2 SYNC   INTERNAL" : "K2 SYNC   AUTO", RGB(225, 225, 225));
        p = put(s, "K3 TEMPO  ");
        put_u(p, (clock_bpm10() + 5u) / 10u);
        text_sh(20, 102, &FONT_S, s, RGB(225, 225, 225));
        text_sh(20, 128, &FONT_S, "REC  TAP THE TEMPO", RGB(225, 225, 225));
        text_sh(20, 154, &FONT_S, "GLO  BACK", RGB(160, 160, 160));
        p = put(s, "DRIFTLAND  v");
        put(p, APP_VER);
        text_c(206, &FONT_S, s, RGB(140, 140, 140));
        return;
    }
    text_sh(6, 4, &FONT_S, SC->name, RGB(240, 240, 240));
    {                                           /* top right: what is on */
        int32_t x = 232;
        if (run) {                              /* a play triangle */
            int32_t k;
            for (k = 0; k < 7; k++) { cv_rect(x - 8 + 1, 7 + k + 1, (k < 4 ? k : 6 - k) + 1, 1, C_BLACK); cv_rect(x - 8, 7 + k, (k < 4 ? k : 6 - k) + 1, 1, acc); }
            x -= 14;
        }
        if (g_drift_on) { x -= text_w(&FONT_S, "DRIFT"); text_sh(x, 4, &FONT_S, "DRIFT", acc); x -= 8; }
        if (g_hold) { x -= text_w(&FONT_S, "HOLD"); text_sh(x, 4, &FONT_S, "HOLD", RGB(200, 200, 200)); x -= 8; }
        if (g_arp) { x -= text_w(&FONT_S, "ARP"); text_sh(x, 4, &FONT_S, "ARP", RGB(200, 200, 200)); }
    }
    if (title_on) {                             /* the scene's name, big, when it changes */
        if (fm1_ms - title_t > 2600u) title_on = 0;
        else {
            p = put(s, "KEY OF ");
            p = put(p, NOTE_NAME[SC->root]);
            p = put(p, "   ");
            p = put_u(p, clk_tempo);
            put(p, " BPM");
            text_c(92, &FONT_L, frame_n < 70u ? APP_NAME : SC->name, C_WHITE);
            text_c(130, &FONT_S, frame_n < 70u ? "EDIT: HOW TO PLAY" : s, RGB(230, 230, 230));
        }
    }
    if (pop_on) {
        if (fm1_ms - pop_t > 1600u) pop_on = 0;
        else {
            cv_darken(208, 240);
            if (pop_val >= 0) {
                int32_t k, w = text_w(&FONT_S, pop_txt);
                text_sh(10, 216, &FONT_S, pop_txt, RGB(240, 240, 240));
                for (k = 0; k < 10; k++)
                    cv_rect(22 + w + k * 11, 220, 8, 10, k * 127 < pop_val * 10 + 6 ? acc : RGB(70, 70, 70));
            } else text_c(216, &FONT_S, pop_txt, RGB(240, 240, 240));
        }
    }
}

/* =====================================================================================================================
 * The main loop
 * ===================================================================================================================== */
static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

static void scene_set(uint32_t s, uint32_t defaults)
{
    set.scene = (uint8_t)(s % N_SCENE);
    if (defaults) {
        set.mel = SCENES[set.scene].mel;
        set.chd = SCENES[set.scene].chd;
        set.beat = SCENES[set.scene].beat;
        set.tempo = SCENES[set.scene].bpm;
    }
    set_apply();
    post(EV_SCENE, 0, 0);
    bake_scene();
    title_t = fm1_ms;
    title_on = 1;
}

static int32_t clamp127(int32_t v) { return v < 0 ? 0 : v > 127 ? 127 : v; }

static void app_main(void)
{
    uint32_t prev = 0, k, t_change = 0, dirty = 0, page = 0, last_frame = 0, vis_r = 0;
    uint8_t held_mel[27] = {0}, held_chd[7][4] = {{0}};
    uint32_t flash_t[27] = {0};
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.scene = 0; set.tape = 40; set.space = 50; set.drift = 64; set.tone = 90; set.hold = 0;
        set.arp = 0; set.ch = 0; set.sync_int = 0; set.oct = 0;
        set.mel = SCENES[0].mel; set.chd = SCENES[0].chd; set.beat = SCENES[0].beat; set.tempo = SCENES[0].bpm;
    }
    set_check();
    scene_set(set.scene, 0);
    lcd_fill(0, 0, 240, 240, C_BLACK);

    for (;;) {
        uint32_t keys, down, up, rel, b, run;
        int32_t e;
        if (mirror_poll()) last_frame = fm1_ms - 1000u;   /* (the whole screen goes out every frame anyway) */
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        run = clk_run;

        /* the keys: chords on the left, the melody on the right */
        keys = fm1_in.notes;
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {
            if (down >> k & 1u) {
                if (k < 7u) {
                    uint32_t j;
                    post(EV_CHD_ON, k, 0);
                    for (j = 0; j < 4u; j++) {
                        const scene_t *sc = &SCENES[set.scene];
                        uint32_t pc = (sc->root + MODES[sc->mode][(k + 2u * j) % 7u]) % 12u;
                        held_chd[k][j] = (uint8_t)(52u + (pc + 8u) % 12u);
                        midi_send(0x90u | midi_out_ch(), held_chd[k][j], 90);
                    }
                } else {
                    post(EV_MEL_ON, k, 100);
                    held_mel[k] = (uint8_t)mel_pitch(k - 7u, set.oct);
                    midi_send(0x90u | midi_out_ch(), held_mel[k], 100);
                }
            }
            if (up >> k & 1u) {
                if (k < 7u) {
                    uint32_t j;
                    post(EV_CHD_OFF, k, 0);
                    for (j = 0; j < 4u; j++) midi_send(0x80u | midi_out_ch(), held_chd[k][j], 0);
                } else {
                    post(EV_MEL_OFF, k, 0);
                    midi_send(0x80u | midi_out_ch(), held_mel[k], 0);
                }
            }
        }

        /* the buttons */
        b = fm1_input_edges(&rel);
        if (b & (1u << BTN_PLAY)) {
            if (run) { clock_stop(); if (g_drift_on) { g_drift_on = 0; post(EV_DRIFT_OFF, 0, 0); } popup("BEAT", "OFF", -1); }
            else { clock_start(); popup("BEAT", BEAT_NAME[set.beat], -1); }
        }
        if (b & (1u << BTN_SEQ)) {
            g_drift_on = !g_drift_on;
            if (g_drift_on && !run) clock_start();
            if (!g_drift_on) post(EV_DRIFT_OFF, 0, 0);
            popup("DRIFT", g_drift_on ? "ON" : "OFF", -1);
        }
        if (b & (1u << BTN_FX)) { set.beat = (uint8_t)((set.beat + 1u) % N_BEAT); g_beat = set.beat; popup("BEAT", BEAT_NAME[set.beat], -1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_ENV)) {
            set.hold ^= 1u; g_hold = set.hold;
            if (!set.hold) post(EV_HOLD_OFF, 0, 0);
            popup("HOLD", set.hold ? "ON" : "OFF", -1); dirty = 1; t_change = fm1_ms;
        }
        if (b & (1u << BTN_ARP)) { set.arp ^= 1u; g_arp = set.arp; popup("ARPEGGIO", set.arp ? "ON" : "OFF", -1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_DOWN) && set.oct > -2) { set.oct--; g_oct = set.oct; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && set.oct < 2) { set.oct++; g_oct = set.oct; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) {
            char s[8];
            s[0] = set.oct < 0 ? '-' : '+'; s[1] = (char)('0' + (set.oct < 0 ? -set.oct : set.oct)); s[2] = 0;
            popup("OCTAVE", s, -1);
        }
        if (b & (1u << BTN_REC)) { clock_tap(); set.tempo = (uint8_t)clk_tempo; { char s[8]; put_u(s, clk_tempo); popup("TEMPO", s, -1); } dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_EDIT)) page = page == 1u ? 0u : 1u;
        if (b & (1u << BTN_GLO)) page = page == 2u ? 0u : 2u;
        if (b & (1u << BTN_HOME)) page = 0;

        /* the encoders */
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            scene_set((uint32_t)((int32_t)set.scene + (e > 0 ? 1 : (int32_t)N_SCENE - 1)), 1);
            dirty = 1; t_change = fm1_ms;
        }
        if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {
            set.mel = (uint8_t)(((int32_t)set.mel + (e > 0 ? 1 : (int32_t)N_MEL - 1)) % (int32_t)N_MEL); g_mel = set.mel;
            popup("MELODY", MEL_NAME[set.mel], -1); dirty = 1; t_change = fm1_ms;
        }
        if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
            set.chd = (uint8_t)(((int32_t)set.chd + (e > 0 ? 1 : (int32_t)N_CHD - 1)) % (int32_t)N_CHD); g_chd = set.chd;
            popup("CHORDS", CHD_NAME[set.chd], -1); dirty = 1; t_change = fm1_ms;
        }
        if (page == 2u) {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { int32_t c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); midi_ch = set.ch; dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { int32_t c = (int32_t)set.tempo + e; set.tempo = (uint8_t)(c < 40 ? 40 : c > 240 ? 240 : c); clk_tempo = set.tempo; dirty = 1; t_change = fm1_ms; }
            (void)fm1_enc_take(ENC_KNOB4);
        } else {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.tape = (uint8_t)clamp127((int32_t)set.tape + e * 4); g_tape = set.tape; popup("TAPE", 0, set.tape); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.space = (uint8_t)clamp127((int32_t)set.space + e * 4); g_space = set.space; popup("SPACE", 0, set.space); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.drift = (uint8_t)clamp127((int32_t)set.drift + e * 4); g_drift = set.drift; popup("DRIFT", 0, set.drift); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.tone = (uint8_t)clamp127((int32_t)set.tone + e * 4); g_tone = set.tone; popup("TONE", 0, set.tone); dirty = 1; t_change = fm1_ms; }
        }

        midi_poll(0);
        if (prog_req >= 0) { scene_set((uint32_t)prog_req % N_SCENE, 1); prog_req = -1; dirty = 1; t_change = fm1_ms; }

        /* what the band did: sparks in the sky, lights on the keys */
        while (vis_r != visq_w) {
            uint32_t ev = visq[vis_r % VISQ], kind = ev >> 16, a = ev >> 8 & 255u;
            vis_r = visq_w - vis_r > VISQ ? visq_w - VISQ + 1u : vis_r + 1u;
            if (kind == V_MEL) {
                int32_t x = ((int32_t)a - 40) * 2, y = 74 - ((int32_t)a - 48) - (int32_t)(vr() % 24u);
                uint32_t pk = SC->part;
                if (x < 6) x = 6;
                if (x > 114) x = 114;
                if (y < 12) y = 12;
                if (pk == P_SHOOT && (vr() % 3u)) pk = P_SPARK;
                if (pk == P_SNOW || pk == P_PETAL) y = 14 + (int32_t)(vr() % 20u);
                if (pk == P_DUST) { pk = P_SPARK; }
                spawn(pk, x, y);
            } else if (kind == V_CHORD) {
                uint32_t j;
                chord_flash = 6;
                for (j = 0; j < 3u; j++) spawn(SC->part == P_SHOOT ? P_SPARK : SC->part, 10 + (int32_t)(vr() % 100u), 16 + (int32_t)(vr() % 40u));
            } else if (kind == V_KICK) glow_pulse = 6;
        }

        /* the lights */
        {
            uint32_t ak = ui_auto_keys;
            int32_t ch = ui_chord;
            for (k = 0; k < 27u; k++) {
                if (ak >> k & 1u) flash_t[k] = fm1_ms;
                if (k < 7u) {
                    fm1_led_key(KEY_LED(k), (keys >> k & 1u) || ch == (int32_t)k);
                    fm1_led_key_glow(KEY_LED(k), 1);
                } else fm1_led_key(KEY_LED(k), (keys >> k & 1u) || fm1_ms - flash_t[k] < 120u);
            }
            {
                static uint32_t beat_seen, beat_t;
                if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
                fm1_led_key(BTN_PLAY, run && fm1_ms - beat_t > 90u);
            }
            fm1_led_key(BTN_SEQ, g_drift_on);
            fm1_led_key(BTN_ENV, set.hold);
            fm1_led_key(BTN_ARP, set.arp);
            fm1_led_key(BTN_OCT_DOWN, set.oct < 0);
            fm1_led_key(BTN_OCT_UP, set.oct > 0);
            fm1_led_key(BTN_EDIT, page == 1u);
            fm1_led_key(BTN_GLO, page == 2u);
        }

        /* the picture, ~20 frames a second */
        if (fm1_ms - last_frame >= 50u) {
            last_frame = fm1_ms;
            idle_ok = 1;
            frame_n++;
            if (glow_pulse) glow_pulse--;
            if (chord_flash) chord_flash--;
            if (SC->part == P_SNOW && (frame_n & 1u)) spawn(P_SNOW, (int32_t)(vr() % 130u) - 5, 0);
            if (SC->part == P_FIREFLY && (vr() & 15u) == 0u) spawn(P_FIREFLY, (int32_t)(vr() % LW), 60 + (int32_t)(vr() % 40u));
            if (SC->part == P_PETAL && (vr() & 31u) == 0u) spawn(P_PETAL, -2, 20 + (int32_t)(vr() % 50u));
            if (SC->part == P_DUST && (vr() & 7u) == 0u) spawn(P_DUST, (int32_t)(vr() % LW), 100 + (int32_t)(vr() % 18u));
            if (SC->part == P_SPARK && (vr() & 15u) == 0u) spawn(P_SPARK, (int32_t)(vr() % LW), (int32_t)(vr() % 60u));
            if (SC->part == P_SHOOT && (vr() % 160u) == 0u) spawn(P_SHOOT, 60 + (int32_t)(vr() % 60u), 4 + (int32_t)(vr() % 20u));
            render_scene(run);
            expand();
            hud(page, run);
            cv_blit(0, 0);
            idle_ok = 0;
            tape_shown = g_tape;
        }

        if (dirty && !run && fm1_ms - t_change > 2000u) {   /* saved 2 s after the last change, stopped */
            uint32_t v, quiet = 1;
            for (v = 0; v < NMEL; v++) if (mel[v].stage) quiet = 0;
            for (v = 0; v < NCHD; v++) if (chd[v].stage) quiet = 0;
            if (quiet) { set_check(); settings_save(&set, sizeof set); dirty = 0; }
        }
    }
}
