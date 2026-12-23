/* Playroom's sound: recorded animal calls, twelve instrument models, eight drum kits,
   nine vehicles, toy-button noises, echo, room reverb, weather ambience, and spoken names.
   Compiled as a separate -O2 unit (fm1.toml: o2 = ["sound.c"]). Voice rendering runs from
   RAM (.c1_text) split across both cores (even voices on core 0, odd voices on core 1). */

#include <stddef.h>
#include <stdint.h>
#ifdef PLAT_HOST
#include <string.h>
#endif
#include "app.h"
#include "fastmath.h"
#include "sound.h"

#define SAMPLE_RATE 44117.647f
#define INV_RATE (1.0f / SAMPLE_RATE)
#define KS_SIZE 1024u
#define ECHO_SIZE 4096u

#ifndef PLAT_HOST
#define C1_CODE __attribute__((section(".c1_text")))
#else
#define C1_CODE
#endif

static inline __attribute__((always_inline)) int quiet_owner(int owner)
{
    return (owner >= CHORD_OWNER && owner < SONG_OWNER) || (owner > PREVIEW_OWNER && owner < TUNE_OWNER) ||
           owner >= TUNE_OWNER + NKEYS;
}

/* The panel key behind an owner, whether a finger or a replay pressed it; other owners stay as they are. */
static inline int owner_key(int owner)
{
    return owner >= TUNE_OWNER && owner < TUNE_OWNER + NKEYS ? owner - TUNE_OWNER : owner;
}

#include "songs.c"
#include "samples_gen.h"
#include "voice_gen.h"

typedef struct {
    uint8_t on, gate, kind, idx, choke, slot, cut, held_off;
    uint16_t owner;
    uint32_t wait;          /* samples before it starts: friends come in just after the note */
    float t, vel, freq, rel, rel_mul;
    float ph[3];
    float lp, lp2, aux;
    const int8_t *smp;
    uint32_t len;
    float pos, rate, decay;
    float env[4], mul[4];   /* per-sample exponential multipliers (zero expf in inner loops) */
    float bp, ph3;          /* drums: SVF band state, third metal oscillator */
    float pan;              /* -1 (left) .. +1 (right), used when headphones are plugged in */
    float press, press_tgt; /* 0..1 key pressure (aftertouch), smoothed per block */
    float block_vib;        /* precomputed block vibrato + silly swoop (computed before core split) */
    uint16_t ks_len, ks_pos;
    uint32_t serial;
    uint32_t rng;           /* per-voice PRNG state: race-free across core 0 and core 1 */
} Voice;

typedef struct {
    uint8_t kind;
    float t, ph, ph2, lp, aux;
    float env[3], mul[3];
    uint8_t step;
} Toy;

/* One drum hit: a swept sine, filtered noise, a metallic pair and optionally an animal call. */
typedef struct {
    float f0, f1, sweep, tone_decay, tone;
    float noise, noise_decay, noise_cut;
    uint8_t noise_high, claps;
    float metal, metal_f, metal_decay;
    int8_t animal, semis;
    float sample_decay;
} Drum;

#define D_TONE(f0, f1, sw, dec, amt) f0, f1, sw, dec, amt
#define D_NONE 0, 0, 0, 1, 0
static const Drum kits[KIT_COUNT][5] = {
    [KIT_TOY] = {
        {D_TONE(165, 46, 28, 8, 1.1f), .10f, 40, .2f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(200, 175, 40, 20, .45f), .75f, 15, .5f, 1, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(130, 66, 9, 4.5f, 1.0f), .05f, 30, .3f, 0, 0, 0, 0, 1, -1, 0, 0},      /* deep boom tom */
        {D_TONE(470, 330, 30, 15, .8f), .30f, 80, .7f, 1, 0, 0, 0, 1, -1, 0, 0},      /* bright pop tom */
        {D_NONE, .55f, 2.6f, .7f, 1, 0, .16f, 3100, 3, -1, 0, 0},
    },
    [KIT_BONGO] = {
        {D_TONE(210, 182, 40, 9, 1), .10f, 50, .4f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(290, 262, 40, 11, 1), .12f, 50, .4f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(420, 392, 50, 15, .95f), .10f, 60, .5f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_NONE, .05f, 60, .5f, 1, 0, .9f, 562, 9, -1, 0, 0},
        {D_NONE, .55f, 22, .6f, 1, 0, 0, 0, 1, -1, 0, 0},
    },
    [KIT_POTS] = {
        {D_TONE(125, 112, 20, 5, .7f), .10f, 20, .3f, 0, 0, .45f, 331, 4, -1, 0, 0},
        {D_NONE, .20f, 18, .5f, 1, 0, .8f, 622, 7, -1, 0, 0},
        {D_NONE, .50f, 3.4f, .6f, 1, 0, .30f, 1253, 3, -1, 0, 0},
        {D_TONE(2630, 2630, 1, 11, .35f), 0, 1, .1f, 0, 0, .45f, 3720, 16, -1, 0, 0},
        {D_TONE(1810, 1810, 1, 24, .6f), .05f, 80, .5f, 1, 0, 0, 0, 1, -1, 0, 0},
    },
    [KIT_BODY] = {
        {D_TONE(92, 48, 25, 10, 1), .35f, 22, .05f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_NONE, .95f, 19, .25f, 1, 3, 0, 0, 1, -1, 0, 0},
        {D_TONE(2100, 2000, 10, 70, .25f), .8f, 60, .55f, 1, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(620, 190, 45, 28, 1), 0, 1, .1f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(900, 700, 30, 40, .9f), .1f, 80, .3f, 0, 0, 0, 0, 1, -1, 0, 0},
    },
    [KIT_ROCK] = {      /* kick, snare, hi-hat, tom, crash */
        {D_TONE(150, 48, 30, 7, 1.25f), .15f, 60, .3f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(195, 175, 40, 18, .5f), .95f, 13, .6f, 1, 0, 0, 0, 1, -1, 0, 0},
        {D_NONE, .35f, 45, .85f, 1, 0, .8f, 3500, 38, -1, 0, 0},
        {D_TONE(210, 150, 18, 9, 1.0f), .10f, 40, .4f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_NONE, .6f, 1.7f, .75f, 1, 0, .35f, 4300, 1.4f, -1, 0, 0},
    },
    [KIT_MARCH] = {
        {D_TONE(115, 52, 16, 4, 1.2f), .20f, 10, .05f, 0, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(230, 200, 40, 25, .3f), .90f, 9, .55f, 1, 0, 0, 0, 1, -1, 0, 0},
        {D_TONE(1650, 1600, 1, 38, .55f), .35f, 90, .8f, 1, 0, 0, 0, 1, -1, 0, 0},   /* rim click */
        {D_NONE, .65f, 2.0f, .7f, 1, 0, .30f, 2410, 2, -1, 0, 0},
        {D_TONE(2850, 2850, 1, 1.6f, .45f), 0, 1, .1f, 0, 0, .20f, 7610, 2.2f, -1, 0, 0},
    },
    [KIT_STEEL] = {{D_NONE, 0, 1, 0, 0, 0, 0, 0, 1, -1, 0, 0}},
    [KIT_LATIN] = {     /* low conga, high conga, cowbell, shaker, tambourine */
        {D_TONE(150, 128, 40, 6, 1.1f), .12f, 50, .4f, 0, 0, 0, 0, 1, -1, 0, 0},      /* deep open tumba */
        {D_TONE(340, 310, 60, 18, .7f), .60f, 85, .75f, 1, 0, 0, 0, 1, -1, 0, 0},     /* high conga slap */
        {D_TONE(810, 800, 1, 14, .25f), .02f, 60, .5f, 1, 0, .9f, 560, 9, -1, 0, 0},
        {D_NONE, .6f, 16, .75f, 1, 0, 0, 0, 1, -1, 0, 0},
        {D_NONE, .5f, 8, .8f, 1, 0, .55f, 5200, 6, -1, 0, 0},
    },
};
#undef D_TONE
#undef D_NONE

static Voice voices[VOICE_COUNT];
static Toy toys[TOY_COUNT];
static PLAT_POOL int16_t ks_buf[VOICE_COUNT][KS_SIZE];
static PLAT_POOL int16_t echo_buf_l[ECHO_SIZE];
static PLAT_POOL int16_t echo_buf_r[ECHO_SIZE];

/* A small playroom: three damped combs and two allpasses (second used on headphones for stereo width).
   Stored as float in .pool to avoid 8 int16<->float conversions per sample. */
#define ROOM_A 1117u
#define ROOM_B 1361u
#define ROOM_C 1621u
#define ROOM_D 557u
#define ROOM_E 443u
static PLAT_POOL float room_buf[ROOM_A + ROOM_B + ROOM_C + ROOM_D + ROOM_E];
static unsigned room_pos[5];
static float room_lp[3];

static float mulaw_table[256];
static float sin_lut[513];
static uint32_t echo_head, quarter, noise_seed = 0x2545f491u, voice_serial;
static uint32_t echo_active;    /* countdown samples so echo costs 0 CPU once dry & silent */
static float echo_in_l, echo_in_r, echo_feedback, echo_wet;
static float warm_lp_l, warm_lp_r, warm_coeff = 1.0f, vib_phase, click_gain, click_phase;
static float dc_x_l, dc_y_l, dc_x_r, dc_y_r;

/* Per-core voice accumulation buffers (core 0 renders even voices, core 1 renders odd voices). */
static float block_l0[APP_BLOCK], block_r0[APP_BLOCK];
static float block_l1[APP_BLOCK], block_r1[APP_BLOCK];
static volatile int render_stereo_flag;
static volatile int headphones_in;

/* Read by the render, written by the panel. */
volatile uint8_t knob_size = 50, knob_silly, knob_night = 10, knob_echo, knob_friends;
volatile uint8_t active_pressure;

/* Note events for the picture, filled by both the keys and the song player. */
NoteEvent note_events[16];
volatile uint32_t note_serial;

/* The song player runs on the audio clock. */
volatile int song_playing;
volatile unsigned song_index, song_pos;
static uint32_t song_samples_left, song_gate_left;
static int song_source_kind, song_source_idx;

/* Weather ambience & silly FX state. */
static uint32_t ambience_hold;          /* samples of rain or crickets left after the last note */
static int amb_space;                   /* the last note was in Outer space: no rain patter or crickets on the moon */
static int amb_sea;                     /* the last note was Under the sea: rain is bubble bloops, and no crickets */
static float amb_env, rain_lp, rain_lp2, drip_amp, drip_phase, drip_freq, cricket_t;
static uint32_t quiet_samples;          /* silence so far: the engine rests after REST_AFTER of it */
static int resting;
static void tune_reset(void);
static float trem_phase, wah_phase, wah_lp_l, wah_bp_l, wah_lp_r, wah_bp_r;

/* Engine diagnostics. */
volatile uint32_t cpu_load, cpu_peak;

static inline __attribute__((always_inline)) float c1_fabsf(float x)
{
    fm_bits_t b;
    b.f = x;
    b.u &= 0x7FFFFFFFu;
    return b.f;
}

static inline __attribute__((always_inline)) float c1_minf(float a, float b)
{
    return a < b ? a : b;
}

/* Fast 512-entry interpolated sine table (~-94.5 dB THD, zero transcendentals). */
static inline __attribute__((always_inline)) float fast_sin_turns_i(float ph)
{
    float x = ph * 512.0f;
    int32_t i = (int32_t)x;
    if (x < (float)i) --i;
    float frac = x - (float)i;
    uint32_t idx = (uint32_t)i & 511u;
    float a = sin_lut[idx];
    return a + (sin_lut[idx + 1u] - a) * frac;
}

float fast_sin_turns(float ph) { return fast_sin_turns_i(ph); }

static inline __attribute__((always_inline)) float vrand(uint32_t *seed)
{
    uint32_t s = *seed;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *seed = s;
    return (float)(int32_t)s * (1.0f / 2147483648.0f);
}

static float frand(void) { return vrand(&noise_seed); }

/* Clean below 0.7, then a soft knee that never passes 1.0: ordinary levels pass untouched. */
static inline __attribute__((always_inline)) float clip(float x)
{
    float a = fm_fabsf(x);
    if (a <= .7f)
        return x;
    float over = (a - .7f) * (1.0f / .3f);
    float y = .7f + .3f * over / (1.0f + over);
    return x < 0 ? -y : y;
}

/* Fast 2^x on [-0.2, 0.7] using degree-4 Taylor polynomial (error < 1e-5, zero calls). */
static inline __attribute__((always_inline)) float fast_exp2_small(float x)
{
    float u = x * 0.69314718f;
    return 1.0f + u * (1.0f + u * (0.5f + u * (0.16666667f + u * 0.04166667f)));
}

static float note_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }
/* whole semitones only, so every key stays in tune: -5 (big) .. +5 (small) */
static float size_semis(void) { return fm_floorf(((float)50 - (float)knob_size) * .1f + .5f); }

/* Knob 1 is the weather: sunny, rainy, snowy, sunset, night, centred on 10, 30, 50, 70 and 90. */
void weather_weights(int knob, float w[WX_COUNT])
{
    float k = fm_clampf((float)knob, 10.0f, 90.0f);
    for (int i = 0; i < WX_COUNT; ++i)
        w[i] = fm_clampf(1.0f - fm_fabsf(k - (10.0f + 20.0f * (float)i)) * .05f, 0, 1.0f);
}

static void zero_mem(void *dst, size_t n)
{
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < n; ++i)
        p[i] = 0;
}

static void sound_kill(void)
{
    zero_mem(voices, sizeof voices);
    zero_mem(toys, sizeof toys);
    zero_mem(echo_buf_l, sizeof echo_buf_l);
    zero_mem(echo_buf_r, sizeof echo_buf_r);
    zero_mem(room_buf, sizeof room_buf);
    echo_in_l = echo_in_r = warm_lp_l = warm_lp_r = 0;
    dc_x_l = dc_y_l = dc_x_r = dc_y_r = 0;
    room_lp[0] = room_lp[1] = room_lp[2] = 0;
    echo_active = 0;
    song_playing = 0;
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    sound_kill();
    plat_unlock(lock);
}

void sound_reset(void)
{
    tune_reset();
    quiet_samples = 0;
    sound_kill();
    for (int i = 0; i < 256; ++i) {
        float y = (float)(int8_t)(uint8_t)i / 127.0f;
        float a = (fm_exp2f(8.0f * fm_fabsf(y)) - 1.0f) / 255.0f;
        mulaw_table[i] = y < 0 ? -a : a;
    }
    for (unsigned i = 0; i < 512u; ++i)
        sin_lut[i] = fm_sin_turns((float)i * (1.0f / 512.0f));
    sin_lut[512] = 0.0f;
    echo_head = quarter = 0;
    note_serial = voice_serial = 0;
    active_pressure = 0;
    headphones_in = 0;
}

static Voice *voice_for(int owner)
{
    Voice *best = &voices[0];
    for (unsigned i = 0; i < VOICE_COUNT; ++i) {
        Voice *v = &voices[i];
        if (v->on && v->owner == owner)
            return v;
    }
    /* none free: take the oldest, preferring one already let go, then a friend's, over a held note */
    unsigned best_rank = 0;
    for (unsigned i = 0; i < VOICE_COUNT; ++i) {
        Voice *v = &voices[i];
        if (!v->on)
            return v;
        unsigned rank = !v->gate ? 2u : v->owner >= FRIEND_OWNER && v->owner < 500 ? 1u : 0u;
        if (rank > best_rank || (rank == best_rank && v->serial < best->serial)) {
            best = v;
            best_rank = rank;
        }
    }
    return best;
}

static void ks_pluck(Voice *v, unsigned index, float bright)
{
    float period = SAMPLE_RATE / v->freq;
    unsigned len = (unsigned)(period + .5f);
    if (len < 8u)
        len = 8u;
    if (len > KS_SIZE)
        len = KS_SIZE;
    v->ks_len = (uint16_t)len;
    v->ks_pos = 0;
    float lp = 0;
    for (unsigned i = 0; i < len; ++i) {
        float n = vrand(&v->rng);
        lp += bright * (n - lp);
        ks_buf[index][i] = (int16_t)(lp * 26000.0f);
    }
}

/* Drum kits play on two groups of five white keys, C D E F G in each octave: the lit keys. */
const int8_t drum_key_slot[NKEYS] = {
    -1, -1, -1, -1, -1, -1, -1, 0, -1, 1, -1, 2, 3, -1, 4, -1, -1, -1, -1, 0, -1, 1, -1, 2, 3, -1, 4,
};

static int drum_key(int owner, int note)
{
    owner = owner_key(owner);
    return owner < NKEYS ? owner : (int)fm_clampf((float)(note - 53), 0, NKEYS - 1);
}

/* Release multiplier per sample (seconds to ~-60 dB): computed once at note_on, never in the inner loop. */
static float release_step(float seconds) { return fm_expf(-6.9f * INV_RATE / seconds); }

/* Start a sound. kind/idx name the source; note is MIDI; owner is the key (0..26) or the song. */
static float note_detune;   /* semitones added to the next sound_note_on, for friends */
static float note_pan;      /* stereo pan for the next sound_note_on (-1..+1) */

/* Level trims, measured: each sound's loudest single note at full velocity, brought to the same peak
   (about 0.30 of full scale at the voice mix), so chords, friends and songs stack with headroom. */
static const float trim_animal[ANIMAL_COUNT] = {0.70f, 0.70f, 0.68f, 0.68f, 0.68f, 0.70f, 0.70f, 0.70f, 0.70f, 0.70f, 0.71f, 0.68f, 0.68f, 0.68f, 0.70f, 0.68f};
static const float trim_inst[INST_COUNT] = {0.94f, 1.30f, 0.23f, 1.15f, 0.71f, 0.97f, 1.30f, 0.83f, 0.83f, 0.83f, 1.30f, 1.30f};
static const float trim_kit[KIT_COUNT] = {0.78f, 0.82f, 1.17f, 0.87f, 0.66f, 0.72f, 0.91f, 0.70f};
static const float trim_vehicle[VEH_COUNT] = {0.86f, 0.70f, 1.30f, 0.70f, 0.59f, 0.97f, 0.68f, 0.86f, 2.40f};
static const float trim_sea[SEA_COUNT] = {0.88f, 1.50f, 1.30f, 0.65f, 1.43f, 1.50f};
static const float trim_monster[MON_COUNT] = {1.50f, 1.43f, 1.59f, 1.11f, 1.29f, 1.67f};
static const float trim_space[SPACE_COUNT] = {1.36f, 1.60f, 1.36f, 1.76f, 1.76f, 1.25f};
static float level_trim(int kind, int idx)
{
    return kind == SRC_ANIMAL ? trim_animal[idx] : kind == SRC_INST ? trim_inst[idx] : kind == SRC_DRUM ? trim_kit[idx] :
           kind == SRC_SEA ? trim_sea[idx] : kind == SRC_SPACE ? trim_space[idx] :
           kind == SRC_MONSTER ? trim_monster[idx] : trim_vehicle[idx];
}

void sound_note_on(int owner, int kind, int idx, int note, float velocity, int choke)
{
    if (kind == SRC_DRUM && idx != KIT_STEEL && drum_key_slot[drum_key(owner, note)] < 0)
        return;
    if (kind == SRC_ANIMAL && !quiet_owner(owner))   /* one animal sings at a time: the last call fades out fast */
        for (unsigned i = 0; i < VOICE_COUNT; ++i)
            if (voices[i].on && voices[i].kind == SRC_ANIMAL) {
                voices[i].cut = 1;
                voices[i].owner = 255;
            }
    velocity *= level_trim(kind, idx);
    Voice *v = voice_for(owner);
    unsigned index = (unsigned)(v - voices);
    float semis = size_semis() + note_detune;
    /* Advance global PRNG to seed this voice's private PRNG (race-free for dual-core). */
    noise_seed ^= noise_seed << 13;
    noise_seed ^= noise_seed >> 17;
    noise_seed ^= noise_seed << 5;
    uint32_t vseed = noise_seed ? noise_seed : 0x9e3779b9u;
    float pan = note_pan;
    if (owner >= CHORD_OWNER && owner < CHORD_OWNER + 30)
        pan = -.22f;
    else if (owner >= CHORD_OWNER + 30 && owner < SONG_OWNER)
        pan = .22f;

    *v = (Voice){.on = 1, .gate = 1, .kind = (uint8_t)kind, .idx = (uint8_t)idx, .owner = (uint16_t)owner,
                 .choke = (uint8_t)choke, .vel = velocity, .rel = 1.0f, .rel_mul = 1.0f,
                 .pan = pan, .block_vib = 1.0f, .serial = ++voice_serial, .rng = vseed};
    v->freq = note_hz((float)note + semis);

    if (kind == SRC_ANIMAL) {
        int own = owner_key(owner), black = own < NKEYS && ((0x252A52Au >> own) & 1u);
        v->smp = black ? animal_alt_samples[idx] : animal_samples[idx];
        v->len = black ? animal_alt_lengths[idx] : animal_lengths[idx];
        float shift = black ? animal_alt_shift[idx] : animal_shift[idx];
        v->rate = 11025.0f * INV_RATE * fm_exp2f(((float)note - 66.0f - shift + semis) * (1.0f / 12.0f));
        v->rel_mul = .9991f;
    } else if (kind == SRC_INST) {
        switch (idx) {
        case INST_PIANO: {
            float k = 1.1f + v->freq * .0035f;
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-k * INV_RATE);          /* e_k; e_30 = e_k^3 */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-k * .8f * INV_RATE);    /* e_08; e_16 = e_08^2 */
            v->env[2] = 1.0f; v->mul[2] = fm_expf(-70.0f * INV_RATE);      /* hammer noise */
            v->rel_mul = .99955f;
            break;
        }
        case INST_GUITAR:
            ks_pluck(v, index, .28f);        /* soft nylon pluck */
            v->rel_mul = .99985f;
            break;
        case INST_BANJO:
            ks_pluck(v, index, 1.0f);        /* hard, bright pick */
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-14.0f * INV_RATE);
            v->rel_mul = .99985f;
            break;
        case INST_EGUITAR:
            ks_pluck(v, index, .6f);
            v->rel_mul = .99970f;
            break;
        case INST_SAX:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-4.0f * INV_RATE);       /* body decay */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-9.0f * INV_RATE);       /* pitch scoop */
            v->rel_mul = release_step(.15f);
            break;
        case INST_BASS:
            v->freq *= .5f;                  /* an octave down */
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-3.0f * INV_RATE);       /* e3; e9 = e3^3 */
            v->rel_mul = release_step(.12f);
            break;
        case INST_VIOLIN:
            v->rel_mul = release_step(.35f);
            break;
        case INST_XYLO:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-6.5f * INV_RATE);
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-22.0f * INV_RATE);
            v->env[2] = 1.0f; v->mul[2] = fm_expf(-70.0f * INV_RATE);
            v->env[3] = 1.0f; v->mul[3] = fm_expf(-300.0f * INV_RATE);
            break;
        case INST_FLUTE:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-25.0f * INV_RATE);      /* breath puff */
            v->rel_mul = release_step(.25f);
            break;
        case INST_TRUMPET:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-6.0f * INV_RATE);       /* amp decay */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-10.0f * INV_RATE);      /* brightness decay */
            v->env[2] = 1.0f; v->mul[2] = fm_expf(-40.0f * INV_RATE);      /* pitch scoop */
            v->rel_mul = release_step(.2f);
            break;
        case INST_CLARINET:
            v->rel_mul = release_step(.12f);
            break;
        default:   /* INST_MUSICBOX */
            v->freq *= 2.0f;
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-1.9f * INV_RATE);
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-7.0f * INV_RATE);
            v->env[2] = 1.0f; v->mul[2] = fm_expf(-3.0f * INV_RATE);
            break;
        }
    } else if (kind == SRC_VEHICLE) {
        switch (idx) {
        case VEH_CAR:
            v->rel_mul = release_step(.06f);
            break;
        case VEH_TRAIN:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-12.0f * INV_RATE);      /* scoop */
            v->rel_mul = release_step(.3f);
            break;
        case VEH_FIRE:
            v->rel_mul = release_step(.2f);
            break;
        case VEH_PLANE:
            break;
        case VEH_BOAT:
            v->rel_mul = release_step(.4f);
            break;
        case VEH_BIKE:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-3.0f * INV_RATE);       /* strike 0: e3, e6=e3^2, e12=e6^2 */
            v->env[1] = 0.0f; v->mul[1] = v->mul[0];                       /* strike 1 starts at t = 0.18 s */
            v->env[2] = 0.0f;                                              /* 0 = strike 1 not yet triggered */
            break;
        case VEH_TRACTOR:
            v->aux = (5.0f + v->freq * (1.0f / 60.0f)) * INV_RATE;         /* thump phase increment */
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-28.0f * INV_RATE);
            v->rel_mul = release_step(.12f);
            break;
        case VEH_POLICE:
            v->rel_mul = release_step(.15f);
            break;
        default:   /* VEH_ROCKET */
            v->env[0] = 1.0f; v->mul[0] = fm_exp2f(2.4f * INV_RATE);       /* pitch climb multiplier */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-6.0f * INV_RATE);       /* tail fade after 1.2 s */
            break;
        }
    } else if (kind == SRC_SEA) {
        switch (idx) {
        case SEA_WHALE:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-5.0f * INV_RATE);       /* the scoop up into the note */
            v->rel_mul = release_step(.6f);
            break;
        case SEA_DOLPHIN:
            v->rel_mul = release_step(.08f);
            break;
        case SEA_FISH:
            v->env[0] = 0.0f; v->mul[0] = fm_expf(-28.0f * INV_RATE);      /* each bubble's blip */
            v->aux = 0.0f;                                                 /* time to the next bubble */
            v->env[1] = 1.0f;                                              /* this bubble's pitch */
            v->env[2] = 0.0f;                                              /* time since this bubble */
            v->rel_mul = release_step(.12f);
            break;
        case SEA_CRAB:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-90.0f * INV_RATE);      /* the click */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-35.0f * INV_RATE);      /* the shell's knock */
            v->env[2] = 0.0f;                                              /* 0 = second snip not yet */
            break;
        case SEA_JELLYFISH:
            v->rel_mul = release_step(.5f);
            break;
        default:   /* SEA_SUBMARINE */
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-3.2f * INV_RATE);       /* the ping */
            v->env[1] = 0.0f; v->mul[1] = v->mul[0];                       /* the echo, from 0.45 s */
            break;
        }
    } else if (kind == SRC_SPACE) {
        switch (idx) {
        case SPACE_ALIEN:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-14.0f * INV_RATE);      /* the scoop up into the note */
            v->rel_mul = release_step(.25f);
            break;
        case SPACE_ROBOT:
            v->rel_mul = release_step(.06f);
            break;
        case SPACE_UFO:
            v->rel_mul = release_step(.3f);
            break;
        case SPACE_ASTRONAUT:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-7.0f * INV_RATE);       /* the radio crackle fades */
            break;
        case SPACE_PLANET:
            v->rel_mul = release_step(.8f);
            break;
        default:   /* SPACE_STAR */
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-3.0f * INV_RATE);       /* the star's glow */
            v->env[1] = 1.0f; v->mul[1] = 1.0f;
            v->aux = .02f;                                                 /* the first sparkle */
            v->env[2] = 0.0f; v->mul[2] = fm_expf(-40.0f * INV_RATE);      /* each sparkle's ping */
            break;
        }
    } else if (kind == SRC_MONSTER) {
        switch (idx) {
        case MON_FUZZY:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-12.0f * INV_RATE);      /* the scoop down onto the note */
            v->rel_mul = release_step(.15f);
            break;
        case MON_SLIME:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-30.0f * INV_RATE);      /* the bloop up from below */
            v->rel_mul = release_step(.2f);
            break;
        case MON_GHOST:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-8.0f * INV_RATE);       /* the slide down: boo-oo */
            v->rel_mul = release_step(.4f);
            break;
        case MON_DRAGON:
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-25.0f * INV_RATE);      /* the puff of breath */
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-6.0f * INV_RATE);       /* the horn's brightness settles */
            v->rel_mul = release_step(.1f);
            break;
        case MON_YETI:
            v->rel_mul = release_step(.2f);
            break;
        default:   /* MON_GIGGLE */
            v->rel_mul = release_step(.12f);
            break;
        }
    } else {
        int key = drum_key(owner, note);
        int slot = idx == KIT_STEEL ? 0 : drum_key_slot[key];
        float spread = 0;
        v->slot = (uint8_t)slot;
        v->aux = fm_exp2f((spread + semis) * (1.0f / 12.0f));
        const Drum *d = &kits[idx][slot];
        if (idx == KIT_STEEL) {
            v->env[0] = 1.0f; v->mul[0] = fm_expf(-3.2f * INV_RATE);
            v->env[1] = 1.0f; v->mul[1] = fm_expf(-10.0f * INV_RATE);
        } else {
            const float rate[4] = {d->tone_decay, fm_fabsf(d->sweep), d->noise_decay, d->metal_decay};
            float life = .05f;
            for (int i = 0; i < 4; ++i) {
                v->env[i] = 1.0f;
                v->mul[i] = fm_expf(-rate[i] * INV_RATE);
            }
            if (d->claps) {
                /* Clap burst envelope: fast decay on initial claps, then d->noise_decay on the final tail. */
                v->mul[1] = fm_expf(-140.0f * INV_RATE);                   /* burst decay (claps have no tone) */
                v->ph[0] = 0.0f;                                           /* time since last burst */
            }
            if (d->tone > 0) life = fm_maxf(life, 6.9f / d->tone_decay);
            if (d->noise > 0) life = fm_maxf(life, 6.9f / d->noise_decay + (float)d->claps * .03f);
            if (d->metal > 0) life = fm_maxf(life, 6.9f / d->metal_decay);
            v->decay = fm_minf(life, 2.5f);
            if (d->animal >= 0) {
                v->smp = animal_samples[d->animal];
                v->len = animal_lengths[d->animal];
                v->rate = 11025.0f * INV_RATE * fm_exp2f(((float)d->semis + spread + semis) * (1.0f / 12.0f));
                v->env[0] = 1.0f; v->mul[0] = fm_expf(-d->sample_decay * INV_RATE);
            }
        }
    }
    if (quiet_owner(owner))            /* chord notes don't make the cast jump */
        return;
    NoteEvent *e = &note_events[note_serial & 15u];
    e->note = (uint8_t)note;
    e->key = (uint8_t)(owner_key(owner) < NKEYS ? owner_key(owner) : note - 53);
    e->song = owner == SONG_OWNER;
    ++note_serial;
    amb_space = kind == SRC_SPACE;
    amb_sea = kind == SRC_SEA;
    ambience_hold = (uint32_t)(8.0f / INV_RATE);   /* the weather sounds for a while after playing, then rests */
}

/* A quick tap still gets a whole note: a key let go early is held until the note is this old. */
#define MIN_NOTE_S .5f

void sound_note_off(int owner)
{
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on && voices[i].owner == owner) {
            if (voices[i].t < MIN_NOTE_S && owner != SONG_OWNER)
                voices[i].held_off = 1;
            else
                voices[i].gate = 0;
            voices[i].press_tgt = 0.0f;
        }
}

void sound_set_pressure(int owner, float press)
{
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on && voices[i].owner == owner)
            voices[i].press_tgt = press;
}

void sound_set_headphones(int plugged)
{
    headphones_in = plugged ? 1 : 0;
}

/* Friends (K2): up to four more of the same sound sing each note with you, like a little choir. */
static int friend_owner(int f, int slot) { return FRIEND_OWNER + 32 * f + slot; }

/* With friends on, everyone plays a little softer so the choir is fuller, not louder. */
float friends_norm(void) { return 1.0f / (1.0f + .22f * (float)knob_friends); }

void sound_friends_on(int slot, int kind, int idx, int note, float velocity)
{
    if (cpu_load > 70u)
        return;                       /* the FM-1 is busy: friends sit this note out rather than overload it */
    static const float detune[5] = {0, .11f, -.13f, .21f, -.24f};   /* semitones: about 11 to 24 cents */
    static const float lag_s[5] = {0, .018f, .031f, .045f, .058f};
    /* Pan matches where each friend stands on screen (display.c spot[4]: left, right, mid-left, mid-right). */
    static const float fpan[5] = {0, -.55f, .55f, -.28f, .28f};
    for (int f = 1; f <= (int)knob_friends && f <= 4; ++f) {
        int owner = friend_owner(f, slot);
        note_detune = detune[f];
        note_pan = fpan[f];
        sound_note_on(owner, kind, idx, note, velocity * .42f * friends_norm(), 0);
        note_detune = 0;
        note_pan = 0;
        for (unsigned j = 0; j < VOICE_COUNT; ++j)
            if (voices[j].on && voices[j].owner == owner && voices[j].t == 0)
                voices[j].wait = (uint32_t)(lag_s[f] * SAMPLE_RATE);
    }
}

void sound_friends_off(int slot)
{
    for (int f = 1; f <= 4; ++f)
        sound_note_off(friend_owner(f, slot));
}

void toy_start(int kind)
{
    Toy *t = &toys[0];
    if (toys[0].kind && !toys[1].kind)
        t = &toys[1];
    else if (toys[0].kind && toys[1].kind)
        t = toys[0].t > toys[1].t ? &toys[0] : &toys[1];
    *t = (Toy){.kind = (uint8_t)kind};
    switch (kind) {
    case TOY_BOING:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-5.0f * INV_RATE);
        t->env[1] = 1.0f; t->mul[1] = fm_expf(-2.0f * INV_RATE);
        t->env[2] = 1.0f; t->mul[2] = fm_expf(-3.2f * INV_RATE);
        break;
    case TOY_SPARKLE:
    case TOY_STAR:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-9.0f * INV_RATE);
        break;
    case TOY_PARTY:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-7.0f * INV_RATE);
        t->env[1] = 1.0f; t->mul[1] = fm_expf(-18.0f * INV_RATE);
        break;
    case TOY_POP:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-35.0f * INV_RATE);
        break;
    case TOY_ZAP:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-11.0f * INV_RATE);
        t->env[1] = 1.0f; t->mul[1] = fm_expf(-6.0f * INV_RATE);
        break;
    case TOY_DRUMROLL:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-50.0f * INV_RATE);
        t->env[1] = 1.0f; t->mul[1] = fm_expf(-2.6f * INV_RATE);
        t->env[2] = 1.0f; t->mul[2] = fm_expf(-6.0f * INV_RATE);
        break;
    case TOY_TADA:
        t->env[0] = 1.0f; t->mul[0] = fm_expf(-1.8f * INV_RATE);
        break;
    default:
        break;
    }
}

void sound_click(void) { click_gain = .10f; click_phase = 0; }

int sound_active_voices(void)
{
    int c = 0;
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        c += voices[i].on;
    return c;
}

int sound_active_toys(void)
{
    return (toys[0].kind != 0) + (toys[1].kind != 0);
}

static inline __attribute__((always_inline)) float polyblep_inv(float ph, float dt, float inv_dt)
{
    if (ph < dt) {
        float x = ph * inv_dt;
        return x + x - x * x - 1.0f;
    }
    if (ph > 1.0f - dt) {
        float x = (ph - 1.0f) * inv_dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static inline __attribute__((always_inline)) float saw_inv(float *ph, float dt, float inv_dt)
{
    float p = *ph;
    float out = 2.0f * p - 1.0f - polyblep_inv(p, dt, inv_dt);
    p += dt;
    if (p >= 1.0f)
        p -= 1.0f;
    *ph = p;
    return out;
}

static inline __attribute__((always_inline)) float saw_slow(float *ph, float dt)
{
    float inv_dt = dt > 1e-6f ? 1.0f / dt : 0.0f;
    return saw_inv(ph, dt, inv_dt);
}

static inline __attribute__((always_inline)) float sine_step_fast(float *ph, float dt)
{
    float p = *ph;
    float out = fast_sin_turns_i(p);
    p += dt;
    if (p >= 1.0f)
        p -= (float)(int32_t)p;
    *ph = p;
    return out;
}

static inline __attribute__((always_inline)) float sample_read(const int8_t *s, uint32_t len, float pos)
{
    uint32_t i = (uint32_t)pos;
    if (i + 1u >= len)
        return 0.0f;
    float f = pos - (float)i;
    float a = mulaw_table[(uint8_t)s[i]], b = mulaw_table[(uint8_t)s[i + 1u]];
    return a + (b - a) * f;
}

/* Emit a sample into the mono or stereo accumulation buffer. */
#define EMIT(n, val) do { \
    float _s = (val) * vel * rel; \
    if (st) { out_l[(n)] += _s * gl; out_r[(n)] += _s * gr; } \
    else    { out_l[(n)] += _s; } \
} while (0)

/* Outer space and Monsters run from the flash (the RAM code region is full): render_voice calls this through a
   pointer, since a direct jump from RAM does not reach the flash. Same locals and EMIT as render_voice. */
static void render_far(Voice *v, unsigned frames, float *out_l, float *out_r, int st, float vib, float press,
                       float vel, float gl, float gr, int gate, int cut, float rel_mul, float *t_io, float *rel_io,
                       uint32_t *rng_io)
{
    float t = *t_io, rel = *rel_io;
    uint32_t rng = *rng_io;
    if (v->kind == SRC_SPACE) {
        float dt0 = v->freq * INV_RATE * vib * (1.0f + .06f * press);
        if (press > 0.0f) vel *= 1.0f + .22f * press;
        switch (v->idx) {
        case SPACE_ALIEN: {        /* a wobbly, scooping theremin: woo-oo-oo */
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, es = v->env[0], ms = v->mul[0];
            float d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float depth = .02f + .03f * c1_minf(t * 2.0f, 1.0f);
                    d = dt0 * fast_exp2_small(-.4f * es + depth * fast_sin_turns_i(t * 6.5f));
                }
                float s = sine_step_fast(&p0, d) + .18f * sine_step_fast(&p1, d * 2.0f);
                lp += .35f * (s - lp);
                float a = t < .03f ? t * (1.0f / .03f) : 1.0f;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, lp * a * .5f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->env[0] = es;
            break;
        }
        case SPACE_ROBOT: {        /* beep boop: a soft square that hops between the note and a fourth below */
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2;
            float d = dt0, a = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 7u) == 0u) {
                    float u = t * (1.0f / .15f);
                    int step = (int)u;
                    u -= (float)step;
                    d = dt0 * ((step & 1) ? .75f : 1.0f);
                    a = u < .04f ? u * 25.0f : u > .86f ? (1.0f - u) * (1.0f / .14f) : 1.0f;   /* a little gap between beeps */
                }
                float s = sine_step_fast(&p0, d);
                float sq = s * 3.0f;
                sq = sq > 1.0f ? 1.0f : sq < -1.0f ? -1.0f : sq;
                lp += .3f * (sq - lp);
                lp2 += .3f * (lp - lp2);
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, lp2 * a * .38f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2;
            break;
        }
        case SPACE_UFO: {          /* the flying saucer: a fast, deep wee-oo wobble with a shimmer above */
            float p0 = v->ph[0], p1 = v->ph[1];
            float d = dt0, trem = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    d = dt0 * fast_exp2_small(.2f * fast_sin_turns_i(t * 7.0f));
                    trem = .85f + .15f * fast_sin_turns_i(t * 14.0f);
                }
                float s = sine_step_fast(&p0, d) + .3f * sine_step_fast(&p1, d * 3.01f);
                float a = (t < .06f ? t * (1.0f / .06f) : 1.0f) * trem;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .42f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1;
            break;
        }
        case SPACE_ASTRONAUT: {    /* a walkie-talkie: beep beep, then a soft crackle of radio */
            float p0 = v->ph[0], lp = v->lp, bp = v->bp, hiss = v->env[0], mh = v->mul[0];
            for (unsigned n = 0; n < frames; ++n) {
                float d = t < .14f ? dt0 * 2.0f : dt0 * 2.52f;
                float beep = t < .11f || (t >= .15f && t < .26f) ? 1.0f : 0.0f;
                float s = sine_step_fast(&p0, d) * beep;
                float nz = vrand(&rng);
                lp += .3f * (nz - lp);                                     /* radio band: about 300 Hz to 2.5 kHz */
                bp += .05f * (lp - bp);
                float crackle = t >= .28f ? (lp - bp) * hiss * (.6f + .4f * fast_sin_turns_i(t * 9.0f)) : 0.0f;
                if (t >= .28f) hiss *= mh;
                if (cut) rel *= .9945f;
                EMIT(n, s * .42f + crackle * .3f);
                t += INV_RATE;
                if (t > 1.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->bp = bp; v->env[0] = hiss;
            break;
        }
        case SPACE_PLANET: {       /* a big, slow hum that swells and shimmers, like a ringed planet turning */
            float p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph3;
            float shim = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u)
                    shim = .8f + .2f * fast_sin_turns_i(t * 1.3f);
                float s = sine_step_fast(&p0, dt0) + .7f * sine_step_fast(&p1, dt0 * 1.006f) +
                          .5f * sine_step_fast(&p2, dt0 * .5f) + .12f * shim * sine_step_fast(&p3, dt0 * 3.0f);
                float a = (t < .35f ? t * (1.0f / .35f) : 1.0f) * shim;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .26f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph3 = p3;
            break;
        }
        default: {                 /* SPACE_STAR: a shooting star swoops down onto the note, sparkles trailing */
            float p0 = v->ph[0], p1 = v->ph[1], e0 = v->env[0], m0 = v->mul[0], tw = v->env[1], mt = v->mul[1];
            float next = v->aux, sp = v->env[2], ms = v->mul[2];
            float d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 7u) == 0u) {
                    float u = c1_minf(t * (1.0f / .35f), 1.0f);
                    d = dt0 * fast_exp2_small(2.0f * (1.0f - u) * (1.0f - u));
                }
                next -= INV_RATE;
                if (next <= 0.0f) {                                          /* a new sparkle, high above the note */
                    next = .04f + .05f * (vrand(&rng) * .5f + .5f);
                    sp = .6f * e0 + .1f;
                    v->ph3 = dt0 * (4.0f + 2.0f * (vrand(&rng) * .5f + .5f));
                }
                float s = sine_step_fast(&p0, d) * e0 + sine_step_fast(&p1, v->ph3) * sp * .35f;
                e0 *= m0;
                sp *= ms;
                tw *= mt;
                if (cut) rel *= .9945f;
                EMIT(n, s * .5f * (t < .004f ? t * 250.0f : 1.0f) * (t > 1.0f ? (1.2f - t) * 5.0f : 1.0f));
                t += INV_RATE;
                if (t > 1.2f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->env[0] = e0; v->env[1] = tw; v->aux = next; v->env[2] = sp;
            break;
        }
        }
    } else if (v->kind == SRC_MONSTER) {
        /* Every monster has a clear pitch, so songs work on them: a playful attack, then a steady, held tone. */
        float dt0 = v->freq * INV_RATE * vib * (1.0f + .06f * press);
        if (press > 0.0f) vel *= 1.0f + .22f * press;
        switch (v->idx) {
        case MON_FUZZY: {          /* rawr: a warm, buzzy growl that scoops down onto the note */
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, lp2 = v->lp2, es = v->env[0], ms = v->mul[0];
            float d = dt0, growl = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    d = dt0 * fast_exp2_small(.25f * es);
                    growl = 1.0f - .25f * (.5f + .5f * fast_sin_turns_i(t * 28.0f)) * (.3f + .7f * es);
                }
                float s = sine_step_fast(&p0, d) + sine_step_fast(&p1, d * 1.005f);
                float sq = s * 1.6f;
                sq = sq > 1.0f ? 1.0f : sq < -1.0f ? -1.0f : sq;
                lp += .22f * (sq - lp);
                lp2 += .22f * (lp - lp2);
                float a = (t < .02f ? t * 50.0f : 1.0f) * growl;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, lp2 * a * .5f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->lp2 = lp2; v->env[0] = es;
            break;
        }
        case MON_SLIME: {          /* bloop: swoops up from below like a bubble, then a gloopy wobble */
            float p0 = v->ph[0], p1 = v->ph[1], es = v->env[0], ms = v->mul[0];
            float d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u)
                    d = dt0 * fast_exp2_small(-1.0f * es + .03f * fast_sin_turns_i(t * 3.2f));
                float s = sine_step_fast(&p0, d) + .3f * sine_step_fast(&p1, d * 2.0f);
                float a = t < .01f ? t * 100.0f : 1.0f;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .45f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->env[0] = es;
            break;
        }
        case MON_GHOST: {          /* boo-oo: a soft, breathy hoot that slides down onto the note and wavers */
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, es = v->env[0], ms = v->mul[0];
            float d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u)
                    d = dt0 * fast_exp2_small(.17f * es + .03f * fast_sin_turns_i(t * 4.5f) * c1_minf(t * 3.0f, 1.0f));
                float s = sine_step_fast(&p0, d) + .1f * sine_step_fast(&p1, d * 3.0f);
                lp += .08f * (vrand(&rng) - lp);
                float a = t < .12f ? t * (1.0f / .12f) : 1.0f;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (s * .45f + lp * .15f) * a);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->env[0] = es;
            break;
        }
        case MON_DRAGON: {         /* toot: a bright little horn with a puff of breath at the start */
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2, eb = v->env[0], mb = v->mul[0], ef = v->env[1], mf = v->mul[1];
            for (unsigned n = 0; n < frames; ++n) {
                float s = sine_step_fast(&p0, dt0);
                float sq = s * 2.2f;
                sq = sq > 1.0f ? 1.0f : sq < -1.0f ? -1.0f : sq;
                float k = .12f + .25f * ef;                                /* the horn opens up as it blows */
                lp += k * (sq - lp);
                lp2 += .3f * (vrand(&rng) - lp2);
                float a = t < .015f ? t * (1.0f / .015f) : 1.0f;
                eb *= mb;
                ef *= mf;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (lp * .5f + lp2 * eb * .35f) * a);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2; v->env[0] = eb; v->env[1] = ef;
            break;
        }
        case MON_YETI: {           /* hoo hoo: a deep, round ocarina note that starts with two hoots */
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp;
            for (unsigned n = 0; n < frames; ++n) {
                float s = sine_step_fast(&p0, dt0) + .2f * sine_step_fast(&p1, dt0 * 2.0f);
                lp += .02f * (vrand(&rng) - lp);
                float a = t < .03f ? t * (1.0f / .03f) : 1.0f;
                if (t > .13f && t < .22f) a *= .25f + .75f * c1_fabsf(t - .175f) * (1.0f / .045f);   /* the gap between hoots */
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (s * .5f + lp * .12f) * a);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp;
            break;
        }
        default: {                 /* MON_GIGGLE: hee-hee-hee, quick little bursts an octave up, then a held, wiggly note */
            float p0 = v->ph[0], p1 = v->ph[1];
            float d = dt0 * 2.0f, a = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 7u) == 0u) {
                    float u = t * 8.0f;
                    if (t < .5f) {
                        u -= (float)(int32_t)u;
                        a = u < .6f ? fast_sin_turns_i(u * (1.0f / 1.2f)) : 0.0f;
                        d = dt0 * 2.0f * fast_exp2_small(.06f * (1.0f - u));
                    } else {
                        a = c1_minf((t - .5f) * 20.0f, 1.0f);
                        d = dt0 * 2.0f * fast_exp2_small(.02f * fast_sin_turns_i(t * 6.0f));
                    }
                }
                float s = sine_step_fast(&p0, d) + .25f * sine_step_fast(&p1, d * 2.0f);
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .4f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1;
            break;
        }
        }
    }
    *t_io = t;
    *rel_io = rel;
    *rng_io = rng;
}
static void (*volatile render_far_ptr)(Voice *, unsigned, float *, float *, int, float, float, float, float, float, int,
                                       int, float, float *, float *, uint32_t *) = render_far;

/* Hot voice renderer: runs from RAM (.c1_text) on both core 0 and core 1.
   Loop is inverted (kind/idx dispatched once per block) and contains ZERO transcendentals. */
C1_CODE static void render_voice(Voice *v, unsigned index, unsigned frames, float *out_l, float *out_r, int st)
{
    if (v->wait) {
        if (v->wait >= frames) {
            v->wait -= frames;
            return;
        }
        v->wait = 0;
    }
    if (v->held_off && v->t >= MIN_NOTE_S) {
        v->held_off = 0;
        v->gate = 0;
    }
    /* Smooth key pressure once per block (zero overhead when press == 0). */
    float press = v->press + .25f * (v->press_tgt - v->press);
    if (press < 1e-4f) press = 0.0f;
    v->press = press;

    float vib = v->block_vib;
    float t = v->t, rel = v->rel;
    float vel = v->vel;
    float pan = v->pan;
    float gl = pan > 0.0f ? 1.0f - pan * .7f : 1.0f;
    float gr = pan < 0.0f ? 1.0f + pan * .7f : 1.0f;
    int gate = v->gate, cut = v->cut;
    float rel_mul = v->rel_mul;
    uint32_t rng = v->rng;

    /* Flush tiny filter/envelope tails once per block to prevent denormals. */
    if (c1_fabsf(v->lp) < 1e-9f) v->lp = 0.0f;
    if (c1_fabsf(v->lp2) < 1e-9f) v->lp2 = 0.0f;
    if (c1_fabsf(v->aux) < 1e-9f && v->kind == SRC_INST && v->idx == INST_SAX) v->aux = 0.0f;
    if (c1_fabsf(v->bp) < 1e-9f) v->bp = 0.0f;

    if (v->kind == SRC_ANIMAL) {
        const int8_t *smp = v->smp;
        uint32_t len = v->len;
        float pos = v->pos;
        float r_step = v->rate * vib;
        int choke = v->choke;
        if (press > 0.0f) {
            vel *= 1.0f + .18f * press;
            r_step *= 1.0f + .015f * press * fast_sin_turns_i(t * 7.0f);
        }
        for (unsigned n = 0; n < frames; ++n) {
            float out = sample_read(smp, len, pos) * 1.1f;
            pos += r_step;
            if ((uint32_t)pos + 1u >= len)
                v->on = 0;
            if (cut)
                rel *= .9945f;
            else if (!gate && choke)
                rel *= .9991f;
            EMIT(n, out);
            t += INV_RATE;
            if (rel < .0005f) v->on = 0;
            if (!v->on) break;
        }
        v->pos = pos;
    } else if (v->kind == SRC_INST) {
        float dt0 = v->freq * INV_RATE * vib;
        switch (v->idx) {
        case INST_PIANO: {
            float p = v->ph[0], q = v->ph[1], lp = v->lp;
            float ek = v->env[0], e08 = v->env[1], eham = v->env[2];
            float mk = v->mul[0], m08 = v->mul[1], mham = v->mul[2];
            float dt_q = dt0 * 1.0012f;
            for (unsigned n = 0; n < frames; ++n) {
                float a = (t < (1.0f / 300.0f) ? t * 300.0f : 1.0f) * ek;
                float e16 = e08 * e08;
                float e30 = ek * ek * ek;
                float s1 = fast_sin_turns_i(p)
                         + .5f * fast_sin_turns_i(2.003f * p) * e08
                         + .25f * fast_sin_turns_i(3.009f * p) * e16
                         + .12f * fast_sin_turns_i(4.02f * p) * e30;
                float s2 = fast_sin_turns_i(q) + .4f * fast_sin_turns_i(2.003f * q) * ek;
                float out = (s1 * .6f + s2 * .4f) * a * .55f;
                if (eham > 1e-4f) {
                    lp += .3f * (vrand(&rng) - lp);
                    out += lp * eham * .25f;
                    eham *= mham;
                }
                ek *= mk;
                e08 *= m08;
                p += dt0; if (p >= 64.0f) p -= 64.0f;
                q += dt_q; if (q >= 64.0f) q -= 64.0f;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f || ek < .0003f) { v->on = 0; break; }
            }
            v->ph[0] = p; v->ph[1] = q; v->lp = lp;
            v->env[0] = ek; v->env[1] = e08; v->env[2] = eham;
            break;
        }
        case INST_GUITAR: {
            int16_t *kb = ks_buf[index];
            unsigned klen = v->ks_len, kp = v->ks_pos;
            float lp = v->lp;
            const float keep_s = .4975f * (32767.0f / 32768.0f);
            for (unsigned n = 0; n < frames; ++n) {
                unsigned kq = kp + 1u < klen ? kp + 1u : 0u;
                float a = (float)kb[kp], b = (float)kb[kq];
                kb[kp] = (int16_t)((a + b) * keep_s);
                kp = kq;
                lp += .35f * (a * (1.0f / 32768.0f) - lp);
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, lp * 1.5f);
                t += INV_RATE;
                if (t > 4.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ks_pos = (uint16_t)kp; v->lp = lp;
            break;
        }
        case INST_BANJO: {
            int16_t *kb = ks_buf[index];
            unsigned klen = v->ks_len, kp = v->ks_pos;
            float lp = v->lp, p0 = v->ph[0], e0 = v->env[0], m0 = v->mul[0];
            float dt3 = dt0 * 3.0f;
            const float keep_s = .4890f * (32767.0f / 32768.0f);
            for (unsigned n = 0; n < frames; ++n) {
                unsigned kq = kp + 1u < klen ? kp + 1u : 0u;
                float a = (float)kb[kp], b = (float)kb[kq];
                kb[kp] = (int16_t)((a + b) * keep_s);
                kp = kq;
                float af = a * (1.0f / 32768.0f);
                float out = (af + (af - lp) * 1.4f) * 1.1f;
                lp = af;
                if (e0 > 1e-4f) {
                    out += sine_step_fast(&p0, dt3) * e0 * .18f;
                    e0 *= m0;
                }
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (t > 4.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ks_pos = (uint16_t)kp; v->lp = lp; v->ph[0] = p0; v->env[0] = e0;
            break;
        }
        case INST_EGUITAR: {
            int16_t *kb = ks_buf[index];
            unsigned klen = v->ks_len, kp = v->ks_pos;
            float lp = v->lp;
            const float keep_s = .4988f * (32767.0f / 32768.0f);
            for (unsigned n = 0; n < frames; ++n) {
                unsigned kq = kp + 1u < klen ? kp + 1u : 0u;
                float a = (float)kb[kp], b = (float)kb[kq];
                kb[kp] = (int16_t)((a + b) * keep_s);
                kp = kq;
                float x = a * (4.0f / 32768.0f);
                x = x / (1.0f + c1_fabsf(x));
                lp += .25f * (x - lp);
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, lp * .75f);
                t += INV_RATE;
                if (t > 6.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ks_pos = (uint16_t)kp; v->lp = lp;
            break;
        }
        case INST_SAX: {
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2, dec = v->decay, aux = v->aux;
            float e0 = v->env[0], m0 = v->mul[0], es = v->env[1], ms = v->mul[1];
            float p_gain = 1.0f + .25f * press, p_bright = .12f * press;
            float d = dt0, inv_d = dt0 > 1e-6f ? 1.0f / dt0 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float scoop = fast_exp2_small(-.09f * es);
                    float wob = t > .25f ? fast_sin_turns_i(t * 4.6f) * (.016f + .008f * press) * c1_minf(1.0f, (t - .25f) * 2.0f) : 0.0f;
                    d = dt0 * scoop * (1.0f + wob);
                    inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
                }
                float s1 = saw_inv(&p0, d, inv_d);
                float ph2 = p0 + .3f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                float reed = s1 - (2.0f * ph2 - 1.0f);
                float a = (t < (1.0f / 14.0f) ? t * 14.0f : 1.0f) * (.85f + .15f * e0);
                lp += (.06f + p_bright + .1f * a * vel) * (reed - lp);
                dec += .15f * aux;
                float hp = lp - dec - .35f * aux;
                aux += .15f * hp;
                lp2 += .3f * (vrand(&rng) - lp2);
                float out = (lp * .35f + aux * .35f + lp2 * .06f * (.6f + .4f * a)) * a * p_gain;
                e0 *= m0; es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2; v->decay = dec; v->aux = aux;
            v->env[0] = e0; v->env[1] = es;
            break;
        }
        case INST_BASS: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp;
            float e3 = v->env[0], m3 = v->mul[0];
            float inv_dt = dt0 > 1e-6f ? 1.0f / dt0 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                float s1 = saw_inv(&p0, dt0, inv_dt);
                float sub = sine_step_fast(&p1, dt0);
                float a = (t < (1.0f / 200.0f) ? t * 200.0f : 1.0f) * (.55f + .45f * e3);
                float cut_c = .03f + .25f * (e3 * e3 * e3);
                lp += cut_c * (s1 - lp);
                e3 *= m3;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (lp * .9f + sub * .7f) * a);
                t += INV_RATE;
                if (t > 5.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->env[0] = e3;
            break;
        }
        case INST_VIOLIN: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, lp2 = v->lp2;
            float p_gain = 1.0f + .25f * press;
            float d0 = dt0, inv_d0 = 0.0f, d1 = dt0 * 1.004f, inv_d1 = 0.0f, bow = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 31u) == 0u) {
                    float wob = t > .25f ? fast_sin_turns_i(t * 5.5f) * (.007f + .007f * press) * c1_minf(1.0f, (t - .25f) * 3.0f) : 0.0f;
                    d0 = dt0 * (1.0f + wob);
                    d1 = dt0 * (1.0f - wob * .7f) * 1.004f;
                    inv_d0 = d0 > 1e-6f ? 1.0f / d0 : 0.0f;
                    inv_d1 = d1 > 1e-6f ? 1.0f / d1 : 0.0f;
                    bow = .85f + .15f * fast_sin_turns_i(t * 1.3f);
                }
                float s = saw_inv(&p0, d0, inv_d0) * .6f + saw_inv(&p1, d1, inv_d1) * .4f;
                lp += .32f * (s - lp);
                lp2 += .32f * (lp - lp2);
                float a = (t < (1.0f / 8.0f) ? t * 8.0f : 1.0f) * bow;
                float body = lp - lp2;
                float out = (lp2 + body * .5f + vrand(&rng) * .025f * a) * a * .75f * p_gain;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->lp2 = lp2;
            break;
        }
        case INST_XYLO: {
            float p = v->ph[0];
            float e0 = v->env[0], e1 = v->env[1], e2 = v->env[2], e3 = v->env[3];
            float m0 = v->mul[0], m1 = v->mul[1], m2 = v->mul[2], m3 = v->mul[3];
            for (unsigned n = 0; n < frames; ++n) {
                float out = fast_sin_turns_i(p) * e0 + .30f * fast_sin_turns_i(3.0f * p) * e1;
                if (e2 > 1e-4f) {
                    out += .18f * fast_sin_turns_i(9.8f * p) * e2;
                    e2 *= m2;
                }
                if (e3 > 1e-4f) {
                    out += vrand(&rng) * e3 * .25f;
                    e3 *= m3;
                }
                e0 *= m0; e1 *= m1;
                p += dt0; if (p >= 64.0f) p -= 64.0f;
                if (cut) rel *= .9945f;
                EMIT(n, out * .8f);
                t += INV_RATE;
                if (t > 1.6f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p; v->env[0] = e0; v->env[1] = e1; v->env[2] = e2; v->env[3] = e3;
            break;
        }
        case INST_FLUTE: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp;
            float e0 = v->env[0], m0 = v->mul[0];
            float p_gain = 1.0f + .25f * press;
            float d0 = dt0, d1 = dt0 * 1.003f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 31u) == 0u) {
                    float wob = t > .2f ? fast_sin_turns_i(t * 5.0f) * (.005f + .006f * press) : 0.0f;
                    d0 = dt0 * (1.0f + wob);
                    d1 = dt0 * (1.0f - wob) * 1.003f;
                }
                float s = sine_step_fast(&p0, d0);
                float s2 = sine_step_fast(&p1, d1);
                lp += .03f * (vrand(&rng) - lp);                            /* a soft, dark breath */
                float a = t < (1.0f / 14.0f) ? t * 14.0f : 1.0f;
                float breath = .06f + (e0 > 1e-4f ? .45f * e0 : 0.0f);
                if (e0 > 1e-4f) e0 *= m0;
                float out = (s * .75f + s2 * .25f + .12f * fast_sin_turns_i(2.0f * p0) + lp * breath) * a * .7f * p_gain;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->env[0] = e0;
            break;
        }
        case INST_TRUMPET: {
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2;
            float e0 = v->env[0], m0 = v->mul[0];
            float e1 = v->env[1], m1 = v->mul[1];
            float es = v->env[2], ms = v->mul[2];
            float p_gain = 1.0f + .25f * press, p_bright = .16f * press;
            float d = dt0, inv_d = dt0 > 1e-6f ? 1.0f / dt0 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float scoop = fast_exp2_small(-.12f * es);
                    float wob = t > .35f ? fast_sin_turns_i(t * 5.5f) * (.006f + .007f * press) * c1_minf(1.0f, (t - .35f) * 2.5f) : 0.0f;
                    d = dt0 * scoop * (1.0f + wob);
                    inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
                }
                float s = saw_inv(&p0, d, inv_d);
                float a = (t < (1.0f / 40.0f) ? t * 40.0f : 1.0f) * (.82f + .18f * e0);
                float cut_c = c1_minf(.95f, .35f + p_bright + .5f * e1 * vel + .1f * a);
                lp += cut_c * (s - lp);
                lp2 += cut_c * (lp - lp2);
                float x = lp2 * 1.8f;
                float out = x / (1.0f + c1_fabsf(x)) * a * .7f * p_gain;
                e0 *= m0; e1 *= m1; es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2;
            v->env[0] = e0; v->env[1] = e1; v->env[2] = es;
            break;
        }
        case INST_CLARINET: {
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2, aux = v->aux;
            float p_gain = 1.0f + .25f * press;
            float cut_c = .12f + .12f * vel + .12f * press;
            float d = dt0, inv_d = dt0 > 1e-6f ? 1.0f / dt0 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 31u) == 0u) {
                    float wob = t > .4f ? fast_sin_turns_i(t * 5.0f) * (.004f + .006f * press) : 0.0f;
                    d = dt0 * (1.0f + wob);
                    inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
                }
                float s1 = saw_inv(&p0, d, inv_d);
                float ph2 = p0 + .5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                float sq = s1 - (2.0f * ph2 - 1.0f);
                float a = t < (1.0f / 18.0f) ? t * 18.0f : 1.0f;
                lp += cut_c * (sq - lp);
                lp2 += cut_c * (lp - lp2);
                aux += .2f * (vrand(&rng) - aux);
                float out = (lp2 * .36f + aux * .025f * a) * a * p_gain;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2; v->aux = aux;
            break;
        }
        default: {   /* INST_MUSICBOX */
            float p = v->ph[0];
            float e0 = v->env[0], e1 = v->env[1], e2 = v->env[2];
            float m0 = v->mul[0], m1 = v->mul[1], m2 = v->mul[2];
            float tr = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 31u) == 0u)
                    tr = 1.0f + .08f * fast_sin_turns_i(t * 4.0f);
                float out = (fast_sin_turns_i(p) * e0 * tr
                           + .22f * fast_sin_turns_i(5.4f * p) * e1
                           + .12f * fast_sin_turns_i(2.0f * p) * e2) * .7f;
                e0 *= m0; e1 *= m1; e2 *= m2;
                p += dt0; if (p >= 64.0f) p -= 64.0f;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (t > 3.0f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p; v->env[0] = e0; v->env[1] = e1; v->env[2] = e2;
            break;
        }
        }
    } else if (v->kind == SRC_VEHICLE) {
        float dt0 = v->freq * INV_RATE * vib * (1.0f + .06f * press);
        if (press > 0.0f) vel *= 1.0f + .22f * press;
        switch (v->idx) {
        case VEH_CAR: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, lp2 = v->lp2;
            float dt1 = dt0 * 1.26f;
            float inv0 = dt0 > 1e-6f ? 1.0f / dt0 : 0.0f;
            float inv1 = dt1 > 1e-6f ? 1.0f / dt1 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                float s = saw_inv(&p0, dt0, inv0) + saw_inv(&p1, dt1, inv1);
                lp += .22f * (s - lp);
                lp2 += .5f * (lp - lp2);
                float out = lp2 * (t < (1.0f / 200.0f) ? t * 200.0f : 1.0f) * .45f;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->lp2 = lp2;
            break;
        }
        case VEH_TRAIN: {
            float p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], lp = v->lp;
            float es = v->env[0], ms = v->mul[0];
            float d0 = dt0, d1 = dt0 * 1.19f, d2 = dt0 * 1.5f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float sc = fast_exp2_small(-.08f * es);
                    d0 = dt0 * sc;
                    d1 = d0 * 1.19f;
                    d2 = d0 * 1.5f;
                }
                float s = sine_step_fast(&p0, d0) + .8f * sine_step_fast(&p1, d1) + .6f * sine_step_fast(&p2, d2);
                lp += .15f * (vrand(&rng) - lp);
                float a = t < (1.0f / 12.0f) ? t * 12.0f : 1.0f;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (s * .32f + lp * .5f) * a);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->lp = lp; v->env[0] = es;
            break;
        }
        case VEH_FIRE: {
            float p0 = v->ph[0], d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 31u) == 0u) {
                    float u = t * .9f;
                    u -= (float)(int32_t)u;
                    float tri = u < .5f ? u * 2.0f : 2.0f - u * 2.0f;
                    d = dt0 * fast_exp2_small(tri * .6f);
                }
                float s = sine_step_fast(&p0, d);
                /* Exact triple-angle identity sin(3x) = 3*sin(x) - 4*sin(x)^3: zero second trig call. */
                float s3 = s * (3.0f - 4.0f * s * s);
                float out = (s + .25f * s3) * (t < (1.0f / 40.0f) ? t * 40.0f : 1.0f) * .5f;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0;
            break;
        }
        case VEH_PLANE: {
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2;
            float d = dt0 * .5f, inv_d = d > 1e-6f ? 1.0f / d : 0.0f, swell = 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float k = c1_minf(t * (1.0f / 1.8f), 1.0f);
                    swell = fast_sin_turns_i(k * .5f);
                    d = dt0 * .5f * (1.06f - .12f * k);
                    inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
                }
                float s = saw_inv(&p0, d, inv_d);
                lp += .08f * (s - lp);
                lp2 += (.05f + .2f * swell) * (vrand(&rng) - lp2);
                if (cut) rel *= .9945f;
                EMIT(n, (lp * .6f + lp2 * .7f) * swell);
                t += INV_RATE;
                if (t > 1.8f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2;
            break;
        }
        case VEH_BOAT: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, lp2 = v->lp2;
            float d0 = dt0 * .5f, d1 = d0 * 1.003f;
            float inv0 = d0 > 1e-6f ? 1.0f / d0 : 0.0f;
            float inv1 = d1 > 1e-6f ? 1.0f / d1 : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                float s = saw_inv(&p0, d0, inv0) + saw_inv(&p1, d1, inv1);
                lp += .06f * (s - lp);
                lp2 += .3f * (lp - lp2);
                float out = lp2 * (t < .2f ? t * 5.0f : 1.0f) * .7f;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->lp2 = lp2;
            break;
        }
        case VEH_BIKE: {
            float p0 = v->ph[0], p1 = v->ph[1];
            float e0 = v->env[0], e1 = v->env[1], m0 = v->mul[0];
            float s1_on = v->env[2];
            float dp = v->freq * 2.0f * INV_RATE * (1.0f + .06f * press);
            for (unsigned n = 0; n < frames; ++n) {
                float out2 = 0.0f;
                /* Strike 0 */
                {
                    float sq = e0 * e0, q4 = sq * sq;
                    float att = t < (1.0f / 800.0f) ? t * 800.0f : 1.0f;
                    out2 += (fast_sin_turns_i(p0) * e0 + .5f * fast_sin_turns_i(p0 * 2.76f) * sq
                           + .25f * fast_sin_turns_i(p0 * 5.4f) * q4) * att;
                    e0 *= m0;
                    p0 += dp; if (p0 >= 64.0f) p0 -= 64.0f;
                }
                /* Strike 1 (0.18 s later) */
                if (t >= .18f) {
                    if (s1_on == 0.0f) {
                        s1_on = 1.0f;
                        e1 = 1.0f;
                        p1 = (t - .18f) * v->freq * 2.0f;
                    }
                    float u1 = t - .18f;
                    float sq = e1 * e1, q4 = sq * sq;
                    float att = u1 < (1.0f / 800.0f) ? u1 * 800.0f : 1.0f;
                    out2 += (fast_sin_turns_i(p1) * e1 + .5f * fast_sin_turns_i(p1 * 2.76f) * sq
                           + .25f * fast_sin_turns_i(p1 * 5.4f) * q4) * att;
                    e1 *= m0;
                    p1 += dp; if (p1 >= 64.0f) p1 -= 64.0f;
                }
                if (cut) rel *= .9945f;
                EMIT(n, out2 * .35f);
                t += INV_RATE;
                if (t > 1.6f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->env[0] = e0; v->env[1] = e1; v->env[2] = s1_on;
            break;
        }
        case VEH_TRACTOR: {
            float p0 = v->ph[0], tp = v->ph[1], lp = v->lp;
            float e0 = v->env[0], m0 = v->mul[0];
            float thump_inc = v->aux * (1.0f + .15f * press);
            float d0 = dt0 * .5f;
            for (unsigned n = 0; n < frames; ++n) {
                float s = sine_step_fast(&p0, d0);
                lp += .2f * (vrand(&rng) - lp);
                float out = (s * .8f + lp * .6f) * e0 * (t < .01f ? t * 100.0f : 1.0f);
                tp += thump_inc;
                if (tp >= 1.0f) {
                    tp -= 1.0f;
                    e0 = 1.0f;
                } else {
                    e0 *= m0;
                }
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = tp; v->lp = lp; v->env[0] = e0;
            break;
        }
        case VEH_POLICE: {
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp;
            float d_hi = dt0, inv_hi = d_hi > 1e-6f ? 1.0f / d_hi : 0.0f;
            float d_lo = dt0 * .79f, inv_lo = d_lo > 1e-6f ? 1.0f / d_lo : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                int lo = ((unsigned)(t * 2.4f)) & 1u;
                float d = lo ? d_lo : d_hi, inv_d = lo ? inv_lo : inv_hi;
                float s = saw_inv(&p0, d, inv_d) * .6f + sine_step_fast(&p1, d);
                lp += .3f * (s - lp);
                float out = lp * (t < (1.0f / 60.0f) ? t * 60.0f : 1.0f) * .42f;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp;
            break;
        }
        default: {   /* VEH_ROCKET */
            float p0 = v->ph[0], lp = v->lp, lp2 = v->lp2;
            float climb = v->env[0], climb_m = v->mul[0];
            float fade = v->env[1], fade_m = v->mul[1];
            float d_base = dt0 * .5f;
            float d = d_base * climb, inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 7u) == 0u) {
                    d = d_base * climb;
                    inv_d = d > 1e-6f ? 1.0f / d : 0.0f;
                }
                float s = saw_inv(&p0, d, inv_d);
                lp += .3f * (s - lp);
                lp2 += .12f * (vrand(&rng) - lp2);
                float a = (t < (1.0f / 30.0f) ? t * 30.0f : 1.0f) * fade;
                if (t < 1.3f) climb *= climb_m;
                if (t > 1.2f) fade *= fade_m;
                if (cut) rel *= .9945f;
                EMIT(n, (lp * .4f + lp2 * .9f) * a);
                t += INV_RATE;
                if (t > 1.9f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->lp = lp; v->lp2 = lp2; v->env[0] = climb; v->env[1] = fade;
            break;
        }
        }
    } else if (v->kind == SRC_SEA) {
        float dt0 = v->freq * INV_RATE * vib * (1.0f + .06f * press);
        if (press > 0.0f) vel *= 1.0f + .22f * press;
        switch (v->idx) {
        case SEA_WHALE: {          /* a low, slow song that scoops up into the note and sways */
            float p0 = v->ph[0], p1 = v->ph[1], lp = v->lp, lp2 = v->lp2;
            float es = v->env[0], ms = v->mul[0];
            float d0 = dt0 * .5f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    float sway = fast_sin_turns_i(t * .7f) * .025f;
                    d0 = dt0 * .5f * fast_exp2_small(-.18f * es + sway);
                }
                float s = sine_step_fast(&p0, d0);
                float s3 = s * (3.0f - 4.0f * s * s);
                float h = sine_step_fast(&p1, d0 * 2.0f);
                lp += .25f * (s + .35f * h + .12f * s3 - lp);
                lp2 += .03f * (vrand(&rng) - lp2);
                float a = t < .18f ? t * (1.0f / .18f) : 1.0f;
                es *= ms;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, (lp * .62f + lp2 * .5f) * a);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->lp = lp; v->lp2 = lp2; v->env[0] = es;
            break;
        }
        case SEA_DOLPHIN: {        /* quick high whistles that sweep up, over and over */
            float p0 = v->ph[0], d = dt0 * 2.0f, a = 0.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 7u) == 0u) {
                    float u = t * (1.0f / .15f);
                    u -= (float)(int32_t)u;
                    float w = u * (1.0f / .65f);                           /* 0..1 over the whistle, then a rest */
                    if (w < 1.0f) {
                        d = dt0 * 2.0f * fast_exp2_small(-.2f + .85f * w);
                        a = fast_sin_turns_i(w * .5f);
                    } else {
                        a = 0.0f;
                    }
                }
                float s = sine_step_fast(&p0, d);
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .5f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0;
            break;
        }
        case SEA_FISH: {           /* bubbles: little blips that rise in pitch, at a bubbly pace */
            float p0 = v->ph[0], e0 = v->env[0], m0 = v->mul[0];
            float next = v->aux, bend = v->env[1], since = v->env[2];
            float d = dt0;
            for (unsigned n = 0; n < frames; ++n) {
                next -= INV_RATE;
                if (next <= 0.0f && gate) {
                    next = .09f + .09f * (vrand(&rng) * .5f + .5f);
                    bend = 1.0f + .12f * vrand(&rng);
                    since = 0.0f;
                    e0 = 1.0f;
                }
                if ((n & 7u) == 0u) {
                    float u = c1_minf(since * (1.0f / .07f), 1.0f);
                    d = dt0 * bend * fast_exp2_small(u * .7f - .1f);
                }
                float s = sine_step_fast(&p0, d);
                float out = s * e0 * (since < .002f ? since * 500.0f : 1.0f) * .6f;
                e0 *= m0;
                since += INV_RATE;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (rel < .0005f || (!gate && e0 < .001f)) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->env[0] = e0; v->aux = next; v->env[1] = bend; v->env[2] = since;
            break;
        }
        case SEA_CRAB: {           /* snip snap: two clicky claw knocks */
            float p0 = v->ph[0], bp = v->bp, lp = v->lp;
            float e0 = v->env[0], e1 = v->env[1], m0 = v->mul[0], m1 = v->mul[1], second = v->env[2];
            float d = dt0 * 2.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if (second == 0.0f && t >= .16f) {
                    second = 1.0f;
                    e0 = 1.0f;
                    e1 = 1.0f;
                }
                float nz = vrand(&rng);
                lp += .5f * (nz - lp);
                bp = nz - lp;                                              /* a bright, hissy click */
                float tone = sine_step_fast(&p0, d);
                float out = bp * e0 * .9f + tone * e1 * .55f;
                e0 *= m0;
                e1 *= m1;
                if (cut) rel *= .9945f;
                EMIT(n, out);
                t += INV_RATE;
                if (t > .45f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->bp = bp; v->lp = lp; v->env[0] = e0; v->env[1] = e1; v->env[2] = second;
            break;
        }
        case SEA_JELLYFISH: {      /* a soft, wobbly glow of a sound */
            float p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2];
            float d = dt0, trem = 1.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if ((n & 15u) == 0u) {
                    d = dt0 * fast_exp2_small(fast_sin_turns_i(t * 5.5f) * .035f);
                    trem = 1.0f - .25f * (.5f + .5f * fast_sin_turns_i(t * 3.0f));
                }
                float s = sine_step_fast(&p0, d) + .25f * sine_step_fast(&p1, d * 2.01f) + .12f * sine_step_fast(&p2, d * 3.0f);
                float a = (t < .22f ? t * (1.0f / .22f) : 1.0f) * trem;
                if (!gate) rel *= rel_mul;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .45f);
                t += INV_RATE;
                if (rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2;
            break;
        }
        default: {                 /* SEA_SUBMARINE: a sonar ping and its echo */
            float p0 = v->ph[0], e0 = v->env[0], e1 = v->env[1], m0 = v->mul[0];
            float d = dt0 * 2.0f;
            for (unsigned n = 0; n < frames; ++n) {
                if (e1 == 0.0f && t >= .45f) e1 = .35f;
                float s = sine_step_fast(&p0, d);
                float a = (t < .003f ? t * (1.0f / .003f) : 1.0f) * e0;
                if (t >= .45f) a += (t < .453f ? (t - .45f) * (1.0f / .003f) : 1.0f) * e1;
                if (t > 1.3f) a *= (1.45f - t) * (1.0f / .15f);           /* a gentle end to the tail */
                e0 *= m0;
                e1 *= m0;
                if (cut) rel *= .9945f;
                EMIT(n, s * a * .5f);
                t += INV_RATE;
                if (t > 1.45f || rel < .0005f) { v->on = 0; break; }
            }
            v->ph[0] = p0; v->env[0] = e0; v->env[1] = e1;
            break;
        }
        }
    } else if (v->kind == SRC_SPACE || v->kind == SRC_MONSTER) {
        render_far_ptr(v, frames, out_l, out_r, st, vib, press, vel, gl, gr, gate, cut, rel_mul, &t, &rel, &rng);
    } else if (v->idx == KIT_STEEL) {
        float dt0 = v->freq * INV_RATE * vib;
        float p = v->ph[0], e0 = v->env[0], e1 = v->env[1], m0 = v->mul[0], m1 = v->mul[1];
        for (unsigned n = 0; n < frames; ++n) {
            float a = e0 * (t < (1.0f / 400.0f) ? t * 400.0f : 1.0f);
            float out = fast_sin_turns_i(p) + .45f * fast_sin_turns_i(2.0f * p) + .22f * fast_sin_turns_i(3.02f * p);
            if (e1 > 1e-4f) {
                out += .1f * fast_sin_turns_i(4.1f * p) * e1;
                e1 *= m1;
            }
            e0 *= m0;
            p += dt0; if (p >= 64.0f) p -= 64.0f;
            if (cut) rel *= .9945f;
            EMIT(n, out * a * .55f);
            t += INV_RATE;
            if (t > 2.2f || rel < .0005f) { v->on = 0; break; }
        }
        v->ph[0] = p; v->env[0] = e0; v->env[1] = e1;
    } else {
        /* Drum kits: flush spent sub-envelopes once per block and skip dead layers. */
        const Drum *d = &kits[v->idx][v->slot];
        float k = v->aux;
        if (v->env[0] < 1e-5f) v->env[0] = 0.0f;
        if (v->env[1] < 1e-5f) v->env[1] = 0.0f;
        if (!d->claps && v->env[2] < 1e-5f) v->env[2] = 0.0f;
        if (v->env[3] < 1e-5f) v->env[3] = 0.0f;

        int do_tone = d->tone > 0.0f && v->env[0] > 0.0f;
        int do_noise = d->noise > 0.0f && (d->claps || v->env[2] > 0.0f);
        int do_metal = d->metal > 0.0f && v->env[3] > 0.0f;
        int do_animal = d->animal >= 0 && v->smp != NULL;

        float p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph3;
        float lp = v->lp, lp2 = v->lp2, bp = v->bp;
        float e0 = v->env[0], e1 = v->env[1], e2 = v->env[2], e3 = v->env[3];
        float m0 = v->mul[0], m1 = v->mul[1], m2 = v->mul[2], m3 = v->mul[3];
        float F = d->noise_cut * .9f;
        if (F > 1.0f) F = 1.0f;
        float mf = d->metal_f * k * INV_RATE, mf2 = mf * 1.483f, mf3 = mf * 1.932f;
        float f1k = d->f1 * k * INV_RATE, dfk = (d->f0 - d->f1) * k * INV_RATE;
        float gap = d->claps > 3 ? .028f : .011f;
        float last_clap = d->claps ? (float)(d->claps - 1u) * gap : 0.0f;

        for (unsigned n = 0; n < frames; ++n) {
            float out = 0.0f;
            if (do_tone) {
                float df = f1k + dfk * e1;
                float sn = sine_step_fast(&p0, df) * 1.4f;
                sn = sn / (1.0f + c1_fabsf(sn) * .4f);
                out += sn * e0 * d->tone;
                e0 *= m0;
                e1 *= m1;
                if (d->f0 < 220.0f && t < .006f)
                    out += vrand(&rng) * (1.0f - t * (1.0f / .006f)) * .25f * d->tone;
            }
            if (do_noise) {
                float nz = vrand(&rng), env = e2;
                if (d->claps) {
                    if (t < last_clap) {
                        p0 += INV_RATE;
                        if (p0 >= gap) { p0 -= gap; e2 = 1.0f; }
                        else e2 *= m1;
                        env = e2;
                    } else {
                        if (p0 < 10.0f) { p0 = 10.0f; e2 = 1.0f; }
                        env = e2;
                        e2 *= m2;
                    }
                } else {
                    e2 *= m2;
                }
                float hp = nz - lp - .9f * bp;
                bp += F * hp;
                lp += F * bp;
                float shaped = d->noise_high ? hp * .3f + bp * .85f : lp;
                out += shaped * env * d->noise;
            }
            if (do_metal) {
                p1 += mf; if (p1 >= 1.0f) p1 -= 1.0f;
                p2 += mf2; if (p2 >= 1.0f) p2 -= 1.0f;
                p3 += mf3; if (p3 >= 1.0f) p3 -= 1.0f;
                float sq = (p1 < .5f ? 1.0f : -1.0f) + (p2 < .5f ? 1.0f : -1.0f) + (p3 < .5f ? .45f : -.45f);
                lp2 += .35f * (sq - lp2);
                out += (sq - lp2) * .3f * e3 * d->metal;
                e3 *= m3;
            }
            if (do_animal) {
                out += sample_read(v->smp, v->len, v->pos) * e0 * 1.1f;
                e0 *= m0;
                v->pos += v->rate;
                if ((uint32_t)v->pos + 1u >= v->len) { v->on = 0; do_animal = 0; }
            }
            if (t > v->decay && !do_animal)
                v->on = 0;
            if (cut) rel *= .9945f;
            EMIT(n, out);
            t += INV_RATE;
            if (rel < .0005f) v->on = 0;
            if (!v->on) break;
        }
        v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph3 = p3;
        v->lp = lp; v->lp2 = lp2; v->bp = bp;
        v->env[0] = e0; v->env[1] = e1; v->env[2] = e2; v->env[3] = e3;
    }
    v->t = t;
    v->rel = rel;
    v->rng = rng;
}
#undef EMIT

#ifdef PLAT_HOST
static uint64_t cost_ticks[SRC_KINDS], cost_frames[SRC_KINDS];
static uint32_t render_ns_max;
static float mix_min = 1.0f, peak_toy, peak_echo, peak_room, peak_seen, peak_mix, peak_pre, lim_min = 1.0f, stereo_diff;
static unsigned inner_clips;
#define MEASURE(v, slot) do { if (fm_fabsf(v) > (slot)) (slot) = fm_fabsf(v); } while (0)
#define INNER(v) do { if (fm_fabsf(v) > 1.0f) ++inner_clips; } while (0)
#else
#define MEASURE(v, slot) do { } while (0)
#define INNER(v) do { } while (0)
#endif

/* Core 1 worker (odd voices 1, 3, ..., 15) and Core 0 helper (even voices 0, 2, ..., 14). */
C1_CODE static void render_odd_job(uint32_t frames)
{
    int st = render_stereo_flag;
    for (unsigned n = 0; n < frames; ++n) {
        block_l1[n] = 0.0f;
        if (st) block_r1[n] = 0.0f;
    }
    for (unsigned i = 1; i < VOICE_COUNT; i += 2u) {
        if (voices[i].on) {
#ifdef PLAT_HOST
            uint32_t t0 = plat_ticks24();
            unsigned k = voices[i].kind == SRC_DRUM && voices[i].idx != KIT_STEEL ? 2u : voices[i].kind;
            render_voice(&voices[i], i, frames, block_l1, block_r1, st);
            cost_ticks[k] += plat_ticks24() - t0;
            cost_frames[k] += frames;
#else
            render_voice(&voices[i], i, frames, block_l1, block_r1, st);
#endif
        }
    }
}

C1_CODE static void render_even_job(uint32_t frames)
{
    int st = render_stereo_flag;
    for (unsigned n = 0; n < frames; ++n) {
        block_l0[n] = 0.0f;
        if (st) block_r0[n] = 0.0f;
    }
    for (unsigned i = 0; i < VOICE_COUNT; i += 2u) {
        if (voices[i].on) {
#ifdef PLAT_HOST
            uint32_t t0 = plat_ticks24();
            unsigned k = voices[i].kind == SRC_DRUM && voices[i].idx != KIT_STEEL ? 2u : voices[i].kind;
            render_voice(&voices[i], i, frames, block_l0, block_r0, st);
            cost_ticks[k] += plat_ticks24() - t0;
            cost_frames[k] += frames;
#else
            render_voice(&voices[i], i, frames, block_l0, block_r0, st);
#endif
        }
    }
}

/* Precomputed note frequencies for TOY_SPARKLE/STAR (C6 major arpeggio) and TOY_PARTY (C5). */
static const float sparkle_hz[8] = {
    1046.50f, 1318.51f, 1567.98f, 2093.00f, 2637.02f, 3135.96f, 4186.01f, 5274.04f,
};
static const float party_hz[8] = {
    523.25f, 659.25f, 783.99f, 1046.50f, 783.99f, 1046.50f, 1318.51f, 2093.00f,
};

static float toy_sample(Toy *y)
{
    float t = y->t, out = 0.0f;
    switch (y->kind) {
    case TOY_BOING: {
        float f = 110.0f + 330.0f * y->env[0] + 45.0f * fast_sin_turns_i(t * 14.0f) * y->env[1];
        out = sine_step_fast(&y->ph, f * INV_RATE) * y->env[2];
        y->env[0] *= y->mul[0];
        y->env[1] *= y->mul[1];
        y->env[2] *= y->mul[2];
        if (t > 1.2f) y->kind = 0;
        break;
    }
    case TOY_SPARKLE:
    case TOY_STAR: {
        float inv_rate = y->kind == TOY_STAR ? (1.0f / .045f) : (1.0f / .065f);
        float rate = y->kind == TOY_STAR ? .045f : .065f;
        unsigned i = (unsigned)(t * inv_rate);
        if (i >= 8u) {
            if (t > rate * 8.0f + .4f) y->kind = 0;
            i = 7u;
        }
        if (i != y->step) { y->step = (uint8_t)i; y->env[0] = 1.0f; }
        out = sine_step_fast(&y->ph, sparkle_hz[i] * INV_RATE) * y->env[0] * .55f;
        y->env[0] *= y->mul[0];
        break;
    }
    case TOY_SIREN: {
        float f = ((unsigned)(t * 4.0f) & 1u) ? 650.0f : 950.0f;
        float s = sine_step_fast(&y->ph, f * INV_RATE);
        float s3 = s * (3.0f - 4.0f * s * s);
        out = (s + .3f * s3) * .35f * fm_minf(1.0f, (1.6f - t) * 6.0f);
        if (t > 1.6f) y->kind = 0;
        break;
    }
    case TOY_WHOOSH: {
        float c = .02f + .5f * fm_minf(1.0f, t * 1.3f);
        y->lp += c * (frand() - y->lp);
        y->aux += c * .5f * (y->lp - y->aux);
        out = (y->lp - y->aux) * fast_sin_turns_i(fm_minf(t, 1.0f) * .5f) * 1.4f;
        if (t > 1.0f) y->kind = 0;
        break;
    }
    case TOY_PARTY: {
        unsigned i = (unsigned)(t * (1.0f / .09f));
        if (i >= 8u) i = 7u;
        if (i != y->step) { y->step = (uint8_t)i; y->env[0] = 1.0f; }
        out = sine_step_fast(&y->ph, party_hz[i] * INV_RATE) * y->env[0] * .5f;
        if (y->env[1] > 1e-4f) {
            out += frand() * y->env[1] * .5f;
            y->env[1] *= y->mul[1];
        }
        y->env[0] *= y->mul[0];
        if (t > 1.2f) y->kind = 0;
        break;
    }
    case TOY_POP: {
        float local = t;
        if (t >= .16f) {
            if (!y->step) { y->step = 1; y->env[0] = 1.0f; }
            local = t - .16f;
        }
        float f = 350.0f + 1400.0f * fm_minf(1.0f, local * 25.0f);
        out = sine_step_fast(&y->ph, f * INV_RATE) * y->env[0] * .7f;
        y->env[0] *= y->mul[0];
        if (t > .4f) y->kind = 0;
        break;
    }
    case TOY_HONK: {
        y->ph += 330.0f * INV_RATE;
        y->ph2 += 415.0f * INV_RATE;
        if (y->ph >= 1.0f) y->ph -= 1.0f;
        if (y->ph2 >= 1.0f) y->ph2 -= 1.0f;
        float sq = (y->ph < .5f ? 1.0f : -1.0f) + (y->ph2 < .5f ? 1.0f : -1.0f);
        y->lp += .18f * (sq - y->lp);
        out = y->lp * .3f * fm_minf(1.0f, t * 60.0f) * fm_minf(1.0f, (.38f - t) * 20.0f);
        if (t > .38f) y->kind = 0;
        break;
    }
    case TOY_ZAP: {
        float f = 2200.0f * y->env[0] + 90.0f;
        out = saw_slow(&y->ph, f * INV_RATE) * y->env[1] * .35f;
        y->env[0] *= y->mul[0];
        y->env[1] *= y->mul[1];
        if (t > .5f) y->kind = 0;
        break;
    }
    case TOY_SLIDE_UP:
    case TOY_SLIDE_DOWN:
    case TOY_WAKE: {
        float len = y->kind == TOY_WAKE ? .25f : .6f;
        float inv_len = y->kind == TOY_WAKE ? 4.0f : (1.0f / .6f);
        float x = fm_minf(1.0f, t * inv_len);
        float f = y->kind == TOY_SLIDE_DOWN ? 1300.0f - 950.0f * x : 330.0f + (y->kind == TOY_WAKE ? 700.0f : 950.0f) * x;
        f *= 1.0f + .02f * fast_sin_turns_i(t * 7.0f);
        out = sine_step_fast(&y->ph, f * INV_RATE) * .5f * fm_minf(1.0f, (len + .08f - t) * 12.0f);
        if (t > len + .08f) y->kind = 0;
        break;
    }
    case TOY_DRUMROLL: {
        if (t < .9f) {
            float rate = 14.0f + 16.0f * t;
            y->ph2 += rate * INV_RATE;
            if (y->ph2 >= 1.0f) { y->ph2 -= 1.0f; y->env[0] = 1.0f; }
            else y->env[0] *= y->mul[0];
            y->lp += .4f * (frand() - y->lp);
            out = (frand() - y->lp) * y->env[0] * (.3f + .4f * t);
        } else {
            y->lp += .6f * (frand() - y->lp);
            out = (frand() - y->lp) * y->env[1] * .7f;
            out += sine_step_fast(&y->ph, 120.0f * INV_RATE) * y->env[2] * .6f;
            y->env[1] *= y->mul[1];
            y->env[2] *= y->mul[2];
        }
        if (t > 2.2f) y->kind = 0;
        break;
    }
    case TOY_TADA: {
        float f1 = 523.25f, f2 = t < .14f ? 523.25f : t < .3f ? 659.25f : 783.99f;
        float s = saw_slow(&y->ph, f1 * INV_RATE) * (t < .12f || t > .3f ? 1.0f : 0.0f);
        float s2 = saw_slow(&y->ph2, f2 * INV_RATE);
        float a = t < .3f ? 1.0f : y->env[0];
        if (t >= .3f) y->env[0] *= y->mul[0];
        y->lp += .12f * ((s + s2) - y->lp);
        out = y->lp * .32f * a;
        if (t > 1.8f) y->kind = 0;
        break;
    }
    case TOY_YAWN: {
        float f = 290.0f - 110.0f * fm_minf(1.0f, t * (1.0f / 1.2f));
        float s = saw_slow(&y->ph, f * INV_RATE);
        float open = fast_sin_turns_i(fm_minf(t * (1.0f / 1.3f), 1.0f) * .5f);
        y->lp += (.02f + .12f * open) * (s - y->lp);
        out = y->lp * open * .6f;
        if (t > 1.3f) y->kind = 0;
        break;
    }
    case TOY_SNORE: {
        y->lp += .03f * (frand() - y->lp);
        float in = t < 1.0f ? fast_sin_turns_i(t * .5f) : 0.0f;
        out = y->lp * in * .9f;
        if (t > 1.1f && t < 1.8f)
            out += sine_step_fast(&y->ph, (1100.0f - 300.0f * (t - 1.1f)) * INV_RATE) * .05f * fast_sin_turns_i((t - 1.1f) * (1.0f / 1.4f));
        if (t > 1.9f) y->kind = 0;
        break;
    }
    default:
        y->kind = 0;
    }
    y->t = t + INV_RATE;
    return out;
}

static void song_trigger(void)
{
    const Song *s = &songs[song_index];
    unsigned i = song_pos;
    sound_note_off(SONG_OWNER);
    sound_note_on(SONG_OWNER, song_source_kind, song_source_idx, song_note(s, i), .82f * friends_norm(), 1);
    sound_friends_off(31);
    sound_friends_on(31, song_source_kind, song_source_idx, song_note(s, i), .82f);
    float ms = (float)s->unit_ms * (float)song_len(s, i);
    song_samples_left = (uint32_t)(ms * SAMPLE_RATE * .001f);
    song_gate_left = song_samples_left * 4u / 5u;
}

static void song_tick(unsigned frames)
{
    if (!song_playing)
        return;

    if (song_gate_left) {
        song_gate_left = song_gate_left > frames ? song_gate_left - frames : 0;
        if (!song_gate_left) {
            sound_note_off(SONG_OWNER);
            sound_friends_off(31);
        }
    }
    if (song_samples_left > frames) {
        song_samples_left -= frames;
        return;
    }
    if (++song_pos >= songs[song_index].count) {
        song_playing = 0;
        song_pos = 0;
        sound_note_off(SONG_OWNER);
        toy_start(TOY_TADA);
        return;
    }
    song_trigger();
}

void song_set_source(int kind, int idx)
{
    song_source_kind = kind;
    song_source_idx = idx;
    if (kind == SRC_DRUM)
        song_source_idx = KIT_STEEL;
}

void song_start(int kind, int idx)
{
    song_set_source(kind, idx);
    song_pos = 0;
    song_playing = 1;
    song_trigger();
}

void song_stop(void)
{
    song_playing = 0;
    sound_note_off(SONG_OWNER);
    sound_friends_off(31);
}

#include "tune.c"

static void sound_midi(void)
{
    uint32_t pkt;
    int port;
    for (unsigned i = 0; i < 32 && plat_midi_in(&pkt, &port); ++i)
        (void)pkt;
}

/* ---- spoken names: 4-bit IMA ADPCM clips at 8 kHz ---- */
static const int16_t ima_steps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
    5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767};
static const int8_t ima_index[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
volatile int say_clip = -1, say_soft;
static uint32_t say_pos;
static int say_pred, say_step;
static float say_frac, say_prev, say_cur, say_lp, say_gain, say_duck = 1.0f;
static int then_kind = -1, then_idx, then_note;

static int sound_busy(void)
{
    if (song_playing)
        return 1;
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on && voices[i].owner != PREVIEW_OWNER)
            return 1;
    return 0;
}

void sound_say(int clip)
{
    if (clip < 0 || clip >= VOICE_CLIPS)
        return;
    say_soft = sound_busy();
    say_gain = say_soft ? .20f : .42f;
    say_pos = 0;
    say_pred = say_step = 0;
    say_frac = say_prev = say_cur = 0;
    then_kind = -1;
    say_clip = clip;
}

void sound_preview(int kind, int idx, int note)
{
    sound_note_off(PREVIEW_OWNER);
    if (say_clip >= 0 && !say_soft) {
        then_kind = kind;
        then_idx = idx;
        then_note = note;
        return;
    }
    then_kind = -1;
    sound_note_on(PREVIEW_OWNER, kind, idx, note, .8f, 1);
    sound_note_off(PREVIEW_OWNER);
}

static float say_decode(void)
{
    const uint32_t *c = voice_clips[say_clip];
    uint8_t b = voice_data[c[0] + (say_pos >> 1)];
    int code = say_pos & 1u ? b >> 4 : b & 15;
    int step = ima_steps[say_step], delta = step >> 3;
    if (code & 4) delta += step;
    if (code & 2) delta += step >> 1;
    if (code & 1) delta += step >> 2;
    say_pred += code & 8 ? -delta : delta;
    say_pred = say_pred > 32767 ? 32767 : say_pred < -32768 ? -32768 : say_pred;
    say_step += ima_index[code & 7];
    say_step = say_step < 0 ? 0 : say_step > 88 ? 88 : say_step;
    ++say_pos;
    return (float)say_pred * (1.0f / 32768.0f);
}

static inline float say_sample(void)
{
    if (say_clip < 0) {
        if (say_duck < .9999f)
            say_duck += (1.0f - say_duck) * .0004f;
        else
            say_duck = 1.0f;
        return 0.0f;
    }
    say_duck += ((say_soft ? .72f : 1.0f) - say_duck) * .0004f;
    say_frac += (float)VOICE_RATE * INV_RATE;
    while (say_frac >= 1.0f) {
        say_frac -= 1.0f;
        say_prev = say_cur;
        if (say_pos < voice_clips[say_clip][1]) {
            say_cur = say_decode();
        } else if (say_cur != 0.0f || say_prev != 0.0f) {
            say_cur = 0.0f;
        } else {
            say_clip = -1;
            say_lp = 0.0f;
            if (then_kind >= 0) {
                int k = then_kind;
                then_kind = -1;
                sound_note_on(PREVIEW_OWNER, k, then_idx, then_note, .8f, 1);
                sound_note_off(PREVIEW_OWNER);
            }
            return 0.0f;
        }
    }
    say_lp += .42f * (say_prev + (say_cur - say_prev) * say_frac - say_lp);
    return say_lp * say_gain;
}

#define LIM_THRESH .6f
#define MIX_THRESH .55f
#define MAKEUP 1.25f
static float lim_env, mix_env;
/* Lookahead peak envelope scratch buffer (only used when a block actually exceeds MIX_THRESH). */
static float mix_ahead[APP_BLOCK];

/* When everything has died away the engine rests: it writes silence and skips the echo, the room and the limiters.
   It waits longer than the whole echo and room take to pass, so no tail is ever cut. */
#define REST_AFTER (2u * ECHO_SIZE * 4u)
#define REST_LEVEL .000001f

void app_render(int32_t *stereo, uint32_t frames, uint32_t master_q12)
{
    cpu_load = plat_cpu_pct();
    if (cpu_load > cpu_peak)
        cpu_peak = cpu_load;

    /* Flush all decaying state below hearing to zero so the FPU never hits denormals. */
    if (fm_fabsf(mix_env) < 1e-5f) mix_env = 0.0f;
    if (fm_fabsf(lim_env) < 1e-5f) lim_env = 0.0f;
    if (fm_fabsf(warm_lp_l) < 1e-9f) warm_lp_l = 0.0f;
    if (fm_fabsf(warm_lp_r) < 1e-9f) warm_lp_r = 0.0f;
    if (fm_fabsf(dc_y_l) < 1e-9f) dc_y_l = 0.0f;
    if (fm_fabsf(dc_y_r) < 1e-9f) dc_y_r = 0.0f;
    if (fm_fabsf(echo_in_l) < 1e-9f) echo_in_l = 0.0f;
    if (fm_fabsf(echo_in_r) < 1e-9f) echo_in_r = 0.0f;
    if (fm_fabsf(echo_wet) < 1e-5f) echo_wet = 0.0f;
    if (fm_fabsf(echo_feedback) < 1e-5f) echo_feedback = 0.0f;
    if (fm_fabsf(amb_env) < 1e-5f) amb_env = 0.0f;
    if (fm_fabsf(rain_lp) < 1e-9f) rain_lp = 0.0f;
    if (fm_fabsf(rain_lp2) < 1e-9f) rain_lp2 = 0.0f;
    if (fm_fabsf(drip_amp) < 1e-5f) drip_amp = 0.0f;
    if (fm_fabsf(wah_lp_l) < 1e-9f) wah_lp_l = 0.0f;
    if (fm_fabsf(wah_bp_l) < 1e-9f) wah_bp_l = 0.0f;
    if (fm_fabsf(wah_lp_r) < 1e-9f) wah_lp_r = 0.0f;
    if (fm_fabsf(wah_bp_r) < 1e-9f) wah_bp_r = 0.0f;
    for (unsigned c = 0; c < 3; ++c)
        if (fm_fabsf(room_lp[c]) < 1e-9f) room_lp[c] = 0.0f;

#ifdef PLAT_HOST
    uint32_t render_t0 = plat_ticks24();
#endif
    if (cpu_load > 85u) {
        Voice *shed = NULL;
        unsigned best = 0;
        for (unsigned i = 0; i < VOICE_COUNT; ++i) {
            Voice *v = &voices[i];
            if (!v->on || v->cut)
                continue;
            unsigned rank = 1u + (!v->gate ? 4u : 0) + (v->owner >= FRIEND_OWNER && v->owner < 500 ? 2u : 0);
            if (!shed || rank > best || (rank == best && v->serial < shed->serial)) {
                shed = v;
                best = rank;
            }
        }
        if (shed)
            shed->cut = 1;
    }

    sound_midi();
    song_tick(frames);
    tune_tick(frames);

    /* Silly stays in tune: every trick lands on the note that was played, or on its octave or fifth.
         >0   a slide-whistle scoop up into each note (up to a fifth) and a gentle tuned vibrato (<= 30 cents)
         >25  a bouncy tremolo in eighth-note time (it gets choppier, like a toy robot, past 75)
         >40  a wah that opens and closes
         >50  notes yodel: they hop up an octave and back on the beat
         >75  the hop becomes a little arpeggio: note, octave, fifth, octave
       The old fuzz, ring modulator and bit crusher made noise that wasn't any note, so they are gone. */
    vib_phase += (float)frames * INV_RATE * 6.0f;
    if (vib_phase >= 1.0f)
        vib_phase -= 1.0f;
    float silly = (float)knob_silly * .01f;
    float vib = silly > 0.0f ? fm_exp2f(fast_sin_turns_i(vib_phase) * silly * .025f) : 1.0f;
    float trem_depth = silly > .25f ? (silly - .25f) * .6f : 0.0f;
    float trem_makeup = 1.0f / (1.0f - trem_depth * .5f);         /* keeps the average level steady */
    float trem_sq = silly > .75f ? (silly - .75f) * 24.0f : 0.0f;   /* 0..6: how square the chop gets */
    float wah = silly > .4f ? fm_minf(1.0f, (silly - .4f) * 2.5f) * .8f : 0.0f;
    float scoop = -silly * (7.0f / 12.0f);                          /* octaves below the note it starts */
    int hop = knob_silly > 75 ? 2 : knob_silly > 50 ? 1 : 0;

    float wx[WX_COUNT];
    weather_weights(knob_night, wx);
    float cutoff = 14000.0f * wx[WX_SUN] + 8000.0f * wx[WX_RAIN] + 3800.0f * wx[WX_SNOW] + 5500.0f * wx[WX_SUNSET] + 3000.0f * wx[WX_NIGHT];
    warm_coeff = 1.0f - fm_expf(-6.2831853f * cutoff * INV_RATE);

    float echo = fm_maxf((float)knob_echo * .01f, .3f * wx[WX_NIGHT]);
    /* Scale smoothing rate proportionally to block size (same time constant at 128 or 256 frames). */
    float echo_smooth = .05f * (float)frames * (1.0f / 128.0f);
    if (echo_smooth > .25f) echo_smooth = .25f;
    echo_wet += echo_smooth * (echo * .7f - echo_wet);
    echo_feedback += echo_smooth * ((echo > 0.0f ? .25f + .4f * echo : 0.0f) - echo_feedback);
    if (echo > 0.0f || echo_wet > 1e-4f || echo_feedback > 1e-4f)
        echo_active = ECHO_SIZE * 4u;
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;

    /* Precompute per-voice silly pitch swoop and check if core 1 has any odd voices to render. */
    int any_odd = 0, any_even = 0;
    for (unsigned i = 0; i < VOICE_COUNT; ++i) {
        if (!voices[i].on)
            continue;
        float vv = vib;
        if (knob_silly) {
            float t = voices[i].t, oct = scoop * fm_expf(-t * 14.0f);
            if (hop && voices[i].kind != SRC_DRUM) {
                /* eighth notes at 120 bpm; the first one is always the note itself */
                static const float hops[2][4] = {{0.0f, 1.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 7.0f / 12.0f, 1.0f}};
                oct += hops[hop - 1][(unsigned)(t * 4.0f) & 3u];
            }
            vv *= fm_exp2f(oct);
        }
        voices[i].block_vib = vv;
        if (i & 1u) any_odd = 1;
        else any_even = 1;
    }

    if (any_odd || any_even || toys[0].kind || toys[1].kind || click_gain > .0005f || say_clip >= 0 || say_duck < 1.0f ||
        ambience_hold || amb_env > .001f)
        quiet_samples = 0;
    resting = quiet_samples >= REST_AFTER;
    if (resting) {
        float fall = fm_expf(-.00011f * (float)frames);
        mix_env *= fall;
        lim_env *= fall;
        echo_active = 0;
        memset(stereo, 0, 2u * frames * sizeof *stereo);
        return;
    }
    float loudest = 0;

    int st = headphones_in;
    render_stereo_flag = st;

    /* Dual-core voice rendering: odd voices on core 1, even voices on core 0 (in RAM .c1_text). */
    int on2 = 0;
    if (any_odd) {
        plat_cpu2_sync();
        on2 = plat_cpu2_on() && plat_cpu2_run(render_odd_job, frames);
    }
    if (any_even) {
        PLAT_FAR(render_even_job)(frames);
    } else {
        for (unsigned n = 0; n < frames; ++n) {
            block_l0[n] = 0.0f;
            if (st) block_r0[n] = 0.0f;
        }
    }
    if (any_odd) {
        if (!on2 || plat_cpu2_wait() != 0)
            PLAT_FAR(render_odd_job)(frames);
        for (unsigned n = 0; n < frames; ++n) {
            block_l0[n] += block_l1[n];
            if (st) block_r0[n] += block_r1[n];
        }
    }

    /* Block-lookahead voice-mix limiter: scan block peak first.
       Normal single notes (peak <= MIX_THRESH) pay zero lookahead cost and pass untouched.
       Big stacks smoothly ramp down BEFORE the transient peak instead of squaring off single cycles. */
    float blk_peak = 0.0f;
    for (unsigned n = 0; n < frames; ++n) {
        block_l0[n] *= .42f;
        float ax = fm_fabsf(block_l0[n]);
        if (st) {
            block_r0[n] *= .42f;
            float ar = fm_fabsf(block_r0[n]);
            if (ar > ax) ax = ar;
        }
        MEASURE(ax, peak_mix);
        if (ax > blk_peak) blk_peak = ax;
    }
    int use_ahead = blk_peak > MIX_THRESH;
    if (use_ahead) {
        /* Backward peak lookahead (~1.5 ms smooth attack ramp leading into any transient > MIX_THRESH). */
        float pk = 0.0f;
        for (int n = (int)frames - 1; n >= 0; --n) {
            float ax = fm_fabsf(block_l0[n]);
            if (st) {
                float ar = fm_fabsf(block_r0[n]);
                if (ar > ax) ax = ar;
            }
            pk *= .985f;
            if (ax > pk) pk = ax;
            mix_ahead[n] = pk;
        }
    }

    int any_toys = toys[0].kind || toys[1].kind;
    int run_echo = echo_active > 0u;
    if (echo_active > frames) echo_active -= frames;
    else echo_active = 0u;

    /* Hoist slow LFOs (tremolo 6.5 Hz, wah 1.6 Hz) to 16-sample sub-blocks. */
    float trem_g = 1.0f, wah_F = .1f;
    static const unsigned rlen[5] = {ROOM_A, ROOM_B, ROOM_C, ROOM_D, ROOM_E};
    static const unsigned rbase[5] = {0, ROOM_A, ROOM_A + ROOM_B, ROOM_A + ROOM_B + ROOM_C, ROOM_A + ROOM_B + ROOM_C + ROOM_D};

    for (unsigned n = 0; n < frames; ++n) {
        float xl = block_l0[n];
        float xr = st ? block_r0[n] : xl;

        /* Voice-mix limiter (smooth lookahead when hot; cheap decay otherwise). */
        {
            float target = use_ahead ? mix_ahead[n] : fm_fabsf(xl);
            if (!use_ahead && st) {
                float ar = fm_fabsf(xr);
                if (ar > target) target = ar;
            }
            mix_env = target > mix_env ? target : mix_env * .99989f;
            if (mix_env > MIX_THRESH) {
                float mg = MIX_THRESH / mix_env;
                xl *= mg;
                if (st) xr *= mg;
#ifdef PLAT_HOST
                if (mg < mix_min) mix_min = mg;
#endif
            }
        }

        if (trem_depth > 0.0f) {
            if ((n & 15u) == 0u) {
                float w = fast_sin_turns_i(trem_phase) * (1.0f + trem_sq);
                w = w > 1.0f ? 1.0f : w < -1.0f ? -1.0f : w;
                trem_g = (1.0f - trem_depth * (.5f + .5f * w)) * trem_makeup;
            }
            trem_phase += 4.0f * INV_RATE;
            if (trem_phase >= 1.0f) trem_phase -= 1.0f;
            xl *= trem_g;
            if (st) xr *= trem_g;
        }
        if (wah > 0.0f) {
            if ((n & 15u) == 0u)
                wah_F = 6.2831853f * (350.0f + 1900.0f * (.5f + .5f * fast_sin_turns_i(wah_phase))) * INV_RATE;
            wah_phase += 1.6f * INV_RATE;
            if (wah_phase >= 1.0f) wah_phase -= 1.0f;
            wah_lp_l += wah_F * wah_bp_l;
            float hp_l = xl - wah_lp_l - .22f * wah_bp_l;
            wah_bp_l += wah_F * hp_l;
            xl += (wah_bp_l * .5f - xl) * wah;   /* .5 ~ 2.3x at the resonance (1/.22) */
            if (st) {
                wah_lp_r += wah_F * wah_bp_r;
                float hp_r = xr - wah_lp_r - .22f * wah_bp_r;
                wah_bp_r += wah_F * hp_r;
                xr += (wah_bp_r * .5f - xr) * wah;
            }
        }
        if (any_toys) {
            float toy = 0.0f;
            for (unsigned j = 0; j < TOY_COUNT; ++j)
                if (toys[j].kind)
                    toy += toy_sample(&toys[j]) * .32f;
            MEASURE(toy, peak_toy);
            xl += toy;
            if (st) xr += toy;
        }
        if (click_gain > .0005f) {
            float ck = fast_sin_turns_i(click_phase) * click_gain;
            xl += ck;
            if (st) xr += ck;
            click_phase += 2600.0f * INV_RATE;
            if (click_phase >= 1.0f) click_phase -= 1.0f;
            click_gain *= .9965f;
        }

        /* Echo: quarter-rate interpolated delay line. Skipped completely when dry & silent.
           On headphones, ping-pongs gently L <-> R (L 326 ms, R 245 ms). */
        float yl = xl, yr = st ? xr : xl;
        if (run_echo) {
            float qf = (float)quarter * .25f;
            float older_l = (float)echo_buf_l[(echo_head - 3601u) & (ECHO_SIZE - 1u)];
            float newer_l = (float)echo_buf_l[(echo_head - 3600u) & (ECHO_SIZE - 1u)];
            float tap_l = (older_l + (newer_l - older_l) * qf) * (1.0f / 32768.0f);
            if (st) {
                float older_r = (float)echo_buf_r[(echo_head - 2701u) & (ECHO_SIZE - 1u)];
                float newer_r = (float)echo_buf_r[(echo_head - 2700u) & (ECHO_SIZE - 1u)];
                float tap_r = (older_r + (newer_r - older_r) * qf) * (1.0f / 32768.0f);
                echo_in_l += .2f * (xl * .5f + tap_r * echo_feedback - echo_in_l);
                echo_in_r += .2f * (xr * .5f + tap_l * echo_feedback - echo_in_r);
                if (++quarter == 4u) {
                    quarter = 0;
                    INNER(echo_in_l);
                    INNER(echo_in_r);
                    echo_buf_l[echo_head] = (int16_t)(clip(echo_in_l) * 32767.0f);
                    echo_buf_r[echo_head] = (int16_t)(clip(echo_in_r) * 32767.0f);
                    echo_head = (echo_head + 1u) & (ECHO_SIZE - 1u);
                }
                yl += tap_l * echo_wet * 2.0f;
                yr += tap_r * echo_wet * 2.0f;
                MEASURE(tap_l * echo_wet * 2.0f, peak_echo);
                MEASURE(tap_r * echo_wet * 2.0f, peak_echo);
            } else {
                echo_in_l += .2f * (xl * .5f + tap_l * echo_feedback - echo_in_l);
                if (++quarter == 4u) {
                    quarter = 0;
                    INNER(echo_in_l);
                    echo_buf_l[echo_head] = (int16_t)(clip(echo_in_l) * 32767.0f);
                    echo_head = (echo_head + 1u) & (ECHO_SIZE - 1u);
                }
                yl += tap_l * echo_wet * 2.0f;
                MEASURE(tap_l * echo_wet * 2.0f, peak_echo);
            }
        }

        /* Small playroom reverb: float buffers in .pool (zero int16 conversions).
           On headphones, opposite comb polarities + second allpass create wide stereo reflections. */
        {
            float xin = st ? (xl + xr) * .5f : xl;
            float d0, d1, d2;
            {
                float *b = &room_buf[rbase[0] + room_pos[0]];
                d0 = *b;
                room_lp[0] += .45f * (d0 - room_lp[0]);
                float w = xin * .3f + room_lp[0] * .72f;
                INNER(w);
                *b = clip(w);
                if (++room_pos[0] >= rlen[0]) room_pos[0] = 0;
            }
            {
                float *b = &room_buf[rbase[1] + room_pos[1]];
                d1 = *b;
                room_lp[1] += .45f * (d1 - room_lp[1]);
                float w = xin * .3f + room_lp[1] * .72f;
                INNER(w);
                *b = clip(w);
                if (++room_pos[1] >= rlen[1]) room_pos[1] = 0;
            }
            {
                float *b = &room_buf[rbase[2] + room_pos[2]];
                d2 = *b;
                room_lp[2] += .45f * (d2 - room_lp[2]);
                float w = xin * .3f + room_lp[2] * .72f;
                INNER(w);
                *b = clip(w);
                if (++room_pos[2] >= rlen[2]) room_pos[2] = 0;
            }
            if (st) {
                float ain_l = (d0 + d1 - d2) * .33f;
                float *ab_l = &room_buf[rbase[3] + room_pos[3]];
                float ad_l = *ab_l;
                INNER(ain_l + ad_l * .5f);
                *ab_l = clip(ain_l + ad_l * .5f);
                if (++room_pos[3] >= rlen[3]) room_pos[3] = 0;
                float r_l = (ad_l - ain_l * .5f) * .28f;

                float ain_r = (d0 - d1 + d2) * .33f;
                float *ab_r = &room_buf[rbase[4] + room_pos[4]];
                float ad_r = *ab_r;
                INNER(ain_r + ad_r * .5f);
                *ab_r = clip(ain_r + ad_r * .5f);
                if (++room_pos[4] >= rlen[4]) room_pos[4] = 0;
                float r_r = (ad_r - ain_r * .5f) * .28f;

                yl += r_l;
                yr += r_r;
                MEASURE(r_l, peak_room);
                MEASURE(r_r, peak_room);
            } else {
                float ain = (d0 + d1 + d2) * .33f;
                float *ab = &room_buf[rbase[3] + room_pos[3]];
                float ad = *ab;
                INNER(ain + ad * .5f);
                *ab = clip(ain + ad * .5f);
                if (++room_pos[3] >= rlen[3]) room_pos[3] = 0;
                float r_m = (ad - ain * .5f) * .28f;
                yl += r_m;
                MEASURE(r_m, peak_room);
            }
        }

        /* Weather ambience: only updates when holding or audibly fading (zero denormals when idle). */
        if (ambience_hold) {
            --ambience_hold;
            amb_env += (1.0f - amb_env) * .00005f;
        } else if (amb_env > 0.0f) {
            amb_env *= .99995f;
        }
        if (amb_env > .001f && !amb_space) {
            if (wx[WX_RAIN] > 0.0f) {
                float nz = frand();
                rain_lp += .45f * (nz - rain_lp);
                rain_lp2 += .04f * (rain_lp - rain_lp2);
                float hiss = amb_sea ? 0.0f : (rain_lp - rain_lp2) * .035f;   /* underwater: no hiss, only bloops */
                if (drip_amp < .002f && (noise_seed & (amb_sea ? 2047u : 4095u)) < 1u) {
                    drip_amp = .05f;
                    drip_freq = amb_sea ? 260.0f + (float)(noise_seed >> 20) * .5f : 900.0f + (float)(noise_seed >> 20) * 1.4f;
                }
                drip_phase += drip_freq * INV_RATE;
                if (drip_phase >= 1.0f) drip_phase -= 1.0f;
                drip_freq *= amb_sea ? 1.00006f : 1.00012f;   /* a bubble's bloop rises */
                float drip = fast_sin_turns_i(drip_phase) * drip_amp;
                drip_amp *= .9985f;
                float amb = (hiss + drip) * wx[WX_RAIN] * amb_env;
                yl += amb;
                if (st) yr += amb;
            }
            if (wx[WX_NIGHT] > 0.0f && !amb_sea) {
                cricket_t += INV_RATE;
                if (cricket_t >= 1.4f) cricket_t -= 1.4f;
                float c = 0.0f;
                if (cricket_t < .12f) {
                    for (int pulse = 0; pulse < 3; ++pulse) {
                        float u = cricket_t - .045f * (float)pulse;
                        if (u >= 0.0f && u < .03f)
                            c = fast_sin_turns_i(u * 4300.0f) * fast_sin_turns_i(u * (1.0f / .06f));
                    }
                }
                float amb = c * .018f * wx[WX_NIGHT] * amb_env;
                yl += amb;
                if (st) yr += amb;
            }
        }

        /* Spoken names: duck music gently while speaking. */
        float sv = say_sample();
        yl = yl * say_duck + sv;
        if (st) yr = yr * say_duck + sv;

        /* Gentle DC blocker (~10.5 Hz): removes DC/sub-sonic offset to protect the FM-1's speaker. */
        {
            float hp_l = yl - dc_x_l + .9985f * dc_y_l;
            dc_x_l = yl; dc_y_l = hp_l; yl = hp_l;
            if (st) {
                float hp_r = yr - dc_x_r + .9985f * dc_y_r;
                dc_x_r = yr; dc_y_r = hp_r; yr = hp_r;
            }
        }

        /* Output limiter (linked L/R on headphones so stereo image never shifts). */
        {
            yl *= MAKEUP;
            float a = fm_fabsf(yl);
            MEASURE(yl, peak_pre);
            if (st) {
                yr *= MAKEUP;
                float ar = fm_fabsf(yr);
                if (ar > a) a = ar;
                MEASURE(yr, peak_pre);
            }
            if (a > loudest) loudest = a;
            lim_env = a > lim_env ? a : lim_env * .99989f;
            float g = lim_env > LIM_THRESH ? LIM_THRESH / lim_env : 1.0f;
            yl *= g;
            if (st) yr *= g;
#ifdef PLAT_HOST
            if (g < lim_min) lim_min = g;
#endif
        }

        warm_lp_l += warm_coeff * (yl - warm_lp_l);
#ifdef PLAT_HOST
        if (fm_fabsf(warm_lp_l * 1.1f) > peak_seen) peak_seen = fm_fabsf(warm_lp_l * 1.1f);
#endif
        float out_l = clip(warm_lp_l * 1.1f) * gain;
        if (st) {
            warm_lp_r += warm_coeff * (yr - warm_lp_r);
#ifdef PLAT_HOST
            if (fm_fabsf(warm_lp_r * 1.1f) > peak_seen) peak_seen = fm_fabsf(warm_lp_r * 1.1f);
            float d = fm_fabsf(warm_lp_l - warm_lp_r);
            if (d > stereo_diff) stereo_diff = d;
#endif
            float out_r = clip(warm_lp_r * 1.1f) * gain;
            stereo[2 * n] = (int32_t)out_l;
            stereo[2 * n + 1] = (int32_t)out_r;
        } else {
            stereo[2 * n] = (int32_t)out_l;
            stereo[2 * n + 1] = (int32_t)out_l;
        }
    }
    quiet_samples = loudest < REST_LEVEL ? quiet_samples + frames : 0;
#ifdef PLAT_HOST
    {
        uint32_t ns = (plat_ticks24() - render_t0) * 1000u / 24u / (frames ? frames : 1u);
        if (ns > render_ns_max) render_ns_max = ns;
    }
#endif
}

#ifdef PLAT_HOST
int sound_expect(const char *what, int *got)
{
    if (!strncmp(what, "cost", 4)) {
        unsigned k = (unsigned)(what[4] - '0');
        if (k >= SRC_KINDS) k = 0;
        *got = cost_frames[k] ? (int)(cost_ticks[k] * 1000u / 24u / cost_frames[k]) : 0;
        cost_ticks[k] = cost_frames[k] = 0;
    }
    else if (!strcmp(what, "resting")) *got = resting;
    else if (!strcmp(what, "tune_notes")) *got = (int)tune_count;
    else if (!strcmp(what, "render_ns")) { *got = (int)render_ns_max; render_ns_max = 0; }
    else if (!strcmp(what, "peak")) { *got = (int)(peak_seen * 100.0f); peak_seen = 0; }
    else if (!strcmp(what, "clean")) { *got = peak_seen < .7f && inner_clips == 0; peak_seen = 0; inner_clips = 0; }
    else if (!strcmp(what, "mix_min")) { *got = (int)(mix_min * 100.0f); mix_min = 1.0f; }
    else if (!strcmp(what, "pk_toy")) { *got = (int)(peak_toy * 100.0f); peak_toy = 0; }
    else if (!strcmp(what, "pk_echo")) { *got = (int)(peak_echo * 100.0f); peak_echo = 0; }
    else if (!strcmp(what, "pk_room")) { *got = (int)(peak_room * 100.0f); peak_room = 0; }
    else if (!strcmp(what, "pk_mix")) { *got = (int)(peak_mix * 100.0f); peak_mix = 0; }
    else if (!strcmp(what, "pk_pre")) { *got = (int)(peak_pre * 100.0f); peak_pre = 0; }
    else if (!strcmp(what, "lim_min")) { *got = (int)(lim_min * 100.0f); lim_min = 1.0f; }
    else if (!strcmp(what, "inner_clips")) { *got = (int)inner_clips; inner_clips = 0; }
    else if (!strcmp(what, "stereo_diff")) { *got = (int)(stereo_diff * 1000.0f); stereo_diff = 0; }
    else return 0;
    return 1;
}
#endif
