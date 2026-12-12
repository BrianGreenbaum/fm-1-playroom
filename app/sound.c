/* Playroom's sound: recorded animal calls, eight small instrument models, eight drum kits,
   toy-button noises, an echo and the day-to-night warmth. Everything runs in app_render. */

#define VOICE_COUNT 16
#define SAMPLE_RATE 44117.647f
#define INV_RATE (1.0f / SAMPLE_RATE)
#define KS_SIZE 1024u
#define ECHO_SIZE 4096u
#define SONG_OWNER 200
#define CHORD_OWNER 100     /* 100..159: the extra notes of a chord, two per key */
static int quiet_owner(int owner) { return (owner >= CHORD_OWNER && owner < SONG_OWNER) || owner > 201; }
#define TOY_COUNT 2

enum { SRC_ANIMAL, SRC_INST, SRC_DRUM, SRC_VEHICLE };
enum { VEH_CAR, VEH_TRAIN, VEH_FIRE, VEH_PLANE, VEH_BOAT, VEH_BIKE, VEH_TRACTOR, VEH_ROCKET, VEH_POLICE, VEH_COUNT };
enum { INST_PIANO, INST_GUITAR, INST_BANJO, INST_VIOLIN, INST_XYLO, INST_FLUTE, INST_TRUMPET, INST_MUSICBOX,
       INST_SAX, INST_BASS, INST_EGUITAR, INST_CLARINET, INST_COUNT };
enum { KIT_TOY, KIT_BONGO, KIT_POTS, KIT_BODY, KIT_ROCK, KIT_MARCH, KIT_STEEL, KIT_LATIN, KIT_COUNT };
enum { AN_COW, AN_DUCK, AN_CAT, AN_DOG, AN_SHEEP, AN_FROG, AN_BIRD, AN_LION, AN_PIG, AN_HORSE, AN_CHICK, AN_OWL,
       AN_ELEPHANT, AN_DONKEY, AN_GOAT, AN_ROOSTER, ANIMAL_COUNT };
enum { TOY_NONE, TOY_BOING, TOY_SPARKLE, TOY_SIREN, TOY_WHOOSH, TOY_PARTY, TOY_POP, TOY_HONK, TOY_ZAP,
       TOY_SLIDE_UP, TOY_SLIDE_DOWN, TOY_DRUMROLL, TOY_TADA, TOY_YAWN, TOY_SNORE, TOY_WAKE, TOY_STAR, TOY_KINDS };

#include "samples_gen.h"
#include "voice_gen.h"

typedef struct {
    uint8_t on, gate, kind, idx, choke, slot, cut, held_off;
    uint16_t owner;
    uint32_t wait;      /* samples before it starts: friends come in just after the note */
    float t, vel, freq, rel;
    float ph[3];
    float lp, lp2, aux;
    const int8_t *smp;
    uint32_t len;
    float pos, rate, decay;
    float env[4], mul[4];   /* drums: tone, sweep, noise, metal envelopes, each multiplied down every sample */
    float bp, ph3;          /* drums: the noise filter's band state, the extra metal oscillators */
    uint16_t ks_len, ks_pos;
    uint32_t serial;
} Voice;

typedef struct {
    uint8_t kind;
    float t, ph, ph2, lp, aux;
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
static PLAT_POOL int16_t echo_buf[ECHO_SIZE];
/* a small playroom: three damped combs and an allpass give every sound a little space around it */
#define ROOM_A 1117u
#define ROOM_B 1361u
#define ROOM_C 1621u
#define ROOM_D 557u
static PLAT_POOL int16_t room_buf[ROOM_A + ROOM_B + ROOM_C + ROOM_D];
static unsigned room_pos[4];
static float room_lp[3];
static float mulaw_table[256];
static uint32_t echo_head, quarter, noise_seed = 0x2545f491u, voice_serial;
static float echo_in, echo_feedback, echo_wet, warm_lp_l, warm_coeff = 1, vib_phase, click_gain, click_phase;
static float block_mix[APP_BLOCK];

/* Read by the render, written by the panel. */
static volatile uint8_t knob_size = 50, knob_silly, knob_night = 10, knob_echo, knob_friends;

/* Knob 3 is the weather: sunny, rainy, snowy, sunset, night, centred on 10, 30, 50, 70 and 90.
   Neighbouring zones blend, so the weights always add up to one. */
enum { WX_SUN, WX_RAIN, WX_SNOW, WX_SUNSET, WX_NIGHT, WX_COUNT };
static void weather_weights(int knob, float w[WX_COUNT])
{
    float k = fm_clampf((float)knob, 10.0f, 90.0f);
    for (int i = 0; i < WX_COUNT; ++i)
        w[i] = fm_clampf(1.0f - fm_fabsf(k - (10.0f + 20.0f * (float)i)) * .05f, 0, 1.0f);
}
static uint32_t ambience_hold;          /* samples of rain or crickets left after the last note */
static float amb_env, rain_lp, rain_lp2, drip_amp, drip_phase, drip_freq, cricket_t;
static float trem_phase, crush_hold, wah_phase, wah_lp, wah_bp, ring_phase;
static unsigned crush_count;

/* Note events for the picture, filled by both the keys and the song player. */
typedef struct { uint8_t note, key, song; } NoteEvent;
static NoteEvent note_events[16];
static volatile uint32_t note_serial;

/* The song player runs on the audio clock. */
static volatile int song_playing;
static volatile unsigned song_index, song_pos;
static uint32_t song_samples_left, song_gate_left;
static int song_source_kind, song_source_idx;

static float frand(void)
{
    noise_seed ^= noise_seed << 13;
    noise_seed ^= noise_seed >> 17;
    noise_seed ^= noise_seed << 5;
    return (float)(int32_t)noise_seed * (1.0f / 2147483648.0f);
}

/* Clean below 0.7, then a soft knee that never passes 1.0: ordinary levels pass untouched. */
static float clip(float x)
{
    float a = fm_fabsf(x);
    if (a <= .7f)
        return x;
    float over = (a - .7f) * (1.0f / .3f);
    float y = .7f + .3f * over / (1.0f + over);
    return x < 0 ? -y : y;
}

static float note_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }
/* whole semitones only, so every key stays in tune: -5 (big) .. +5 (small) */
static float size_semis(void) { return fm_floorf(((float)50 - (float)knob_size) * .1f + .5f); }

static void sound_kill(void)
{
    memset(voices, 0, sizeof voices);
    memset(toys, 0, sizeof toys);
    memset(echo_buf, 0, sizeof echo_buf);
    echo_in = warm_lp_l = 0;
    song_playing = 0;
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    sound_kill();
    plat_unlock(lock);
}

static void sound_reset(void)
{
    sound_kill();
    for (int i = 0; i < 256; ++i) {
        float y = (float)(int8_t)(uint8_t)i / 127.0f;
        float a = (fm_exp2f(8.0f * fm_fabsf(y)) - 1.0f) / 255.0f;
        mulaw_table[i] = y < 0 ? -a : a;
    }
    echo_head = quarter = 0;
    note_serial = voice_serial = 0;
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
        unsigned rank = !v->gate ? 2u : v->owner >= 300 && v->owner < 500 ? 1u : 0u;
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
        float n = frand();
        lp += bright * (n - lp);
        /* pluck near the bridge: a little of the shape repeated half a string later */
        ks_buf[index][i] = (int16_t)(lp * 26000.0f);
    }
}

/* Drum kits play on two groups of five white keys, C D E F G in each octave: the lit keys.
   The other keys stay silent so each lit key is its own drum. -1: not a drum key. */
static const int8_t drum_key_slot[NKEYS] = {
    -1, -1, -1, -1, -1, -1, -1, 0, -1, 1, -1, 2, 3, -1, 4, -1, -1, -1, -1, 0, -1, 1, -1, 2, 3, -1, 4,
};
#define DRUM_KEYS 0x5A80000u | 0x5A80u   /* bits 7 9 11 12 14 and 19 21 23 24 26 */

static int drum_key(int owner, int note)
{
    return owner < NKEYS ? owner : (int)fm_clampf((float)(note - 53), 0, NKEYS - 1);
}

/* Start a sound. kind/idx name the source; note is MIDI; owner is the key (0..26) or the song. */
static float note_detune;   /* semitones added to the next sound_note_on, for friends */
/* Level trims, measured: each sound's loudest single note at full velocity, brought to the same peak
   (about 0.30 of full scale at the voice mix), so chords, friends and songs stack with headroom.
   Re-measure with tools/level_audit.py after changing a sound. */
static const float trim_animal[ANIMAL_COUNT] = {0.70f, 0.70f, 0.68f, 0.68f, 0.68f, 0.70f, 0.70f, 0.70f, 0.70f, 0.70f, 0.71f, 0.68f, 0.68f, 0.68f, 0.70f, 0.68f};
static const float trim_inst[INST_COUNT] = {0.94f, 1.30f, 0.23f, 1.15f, 0.71f, 0.97f, 1.30f, 0.83f, 0.83f, 0.83f, 1.30f, 1.30f};
static const float trim_kit[KIT_COUNT] = {0.78f, 0.82f, 1.17f, 0.87f, 0.66f, 0.72f, 0.91f, 0.70f};   /* drums peak a little hotter (0.37): short hits, the limiter has room */
static const float trim_vehicle[VEH_COUNT] = {0.86f, 0.70f, 1.30f, 0.70f, 0.59f, 0.97f, 0.68f, 0.86f, 2.40f};
static float level_trim(int kind, int idx)
{
    return kind == SRC_ANIMAL ? trim_animal[idx] : kind == SRC_INST ? trim_inst[idx] : kind == SRC_DRUM ? trim_kit[idx] : trim_vehicle[idx];
}


static void sound_note_on(int owner, int kind, int idx, int note, float velocity, int choke)
{
    if (kind == SRC_DRUM && idx != KIT_STEEL && drum_key_slot[drum_key(owner, note)] < 0)
        return;
    if (kind == SRC_ANIMAL && !quiet_owner(owner))   /* one animal sings at a time: the last call fades out fast, so runs sound like a tune */
        for (unsigned i = 0; i < VOICE_COUNT; ++i)
            if (voices[i].on && voices[i].kind == SRC_ANIMAL) {
                voices[i].cut = 1;
                voices[i].owner = 255;
            }
    velocity *= level_trim(kind, idx);
    Voice *v = voice_for(owner);
    unsigned index = (unsigned)(v - voices);
    float semis = size_semis() + note_detune;
    *v = (Voice){.on = 1, .gate = 1, .kind = (uint8_t)kind, .idx = (uint8_t)idx, .owner = (uint16_t)owner,
                 .choke = (uint8_t)choke, .vel = velocity, .rel = 1, .serial = ++voice_serial};
    v->freq = note_hz((float)note + semis);
    if (kind == SRC_ANIMAL) {
        int black = owner < NKEYS && ((0x252A52Au >> owner) & 1u);
        v->smp = black ? animal_alt_samples[idx] : animal_samples[idx];
        v->len = black ? animal_alt_lengths[idx] : animal_lengths[idx];
        float shift = black ? animal_alt_shift[idx] : animal_shift[idx];
        v->rate = 11025.0f * INV_RATE * fm_exp2f(((float)note - 66.0f - shift + semis) * (1.0f / 12.0f));
    } else if (kind == SRC_INST) {
        if (idx == INST_GUITAR)
            ks_pluck(v, index, .28f);        /* soft nylon pluck */
        else if (idx == INST_BANJO)
            ks_pluck(v, index, 1.0f);        /* hard, bright pick */
        else if (idx == INST_EGUITAR)
            ks_pluck(v, index, .6f);
        else if (idx == INST_BASS)
            v->freq *= .5f;                  /* an octave down */
        else if (idx == INST_MUSICBOX)
            v->freq *= 2.0f;
    } else {
        int key = drum_key(owner, note);
        int slot = idx == KIT_STEEL ? 0 : drum_key_slot[key];
        float spread = 0;
        v->slot = (uint8_t)slot;
        v->aux = fm_exp2f((spread + semis) * (1.0f / 12.0f));
        const Drum *d = &kits[idx][slot];
        if (idx != KIT_STEEL) {
            /* envelopes run as multipliers (no exp per sample), and the voice ends as soon as every part is
               inaudible instead of after a fixed 3 s: drums were the busiest, longest-living voices */
            const float rate[4] = {d->tone_decay, fm_fabsf(d->sweep), d->noise_decay, d->metal_decay};
            float life = .05f;
            for (int i = 0; i < 4; ++i) {
                v->env[i] = 1.0f;
                v->mul[i] = fm_expf(-rate[i] * INV_RATE);
            }
            if (d->tone > 0) life = fm_maxf(life, 6.9f / d->tone_decay);
            if (d->noise > 0) life = fm_maxf(life, 6.9f / d->noise_decay + (float)d->claps * .03f);
            if (d->metal > 0) life = fm_maxf(life, 6.9f / d->metal_decay);
            v->decay = fm_minf(life, 2.5f);
        }
        if (idx != KIT_STEEL && d->animal >= 0) {
            v->smp = animal_samples[d->animal];
            v->len = animal_lengths[d->animal];
            v->rate = 11025.0f * INV_RATE * fm_exp2f(((float)d->semis + spread + semis) * (1.0f / 12.0f));
        }
    }
    if (quiet_owner(owner))            /* chord notes don't make the cast jump */
        return;
    NoteEvent *e = &note_events[note_serial & 15u];
    e->note = (uint8_t)note;
    e->key = (uint8_t)(owner < NKEYS ? owner : note - 53);
    e->song = owner == SONG_OWNER;
    ++note_serial;
    ambience_hold = (uint32_t)(8.0f / INV_RATE);   /* the weather sounds for a while after playing, then rests */
}

/* A quick tap still gets a whole note: a key let go early is held until the note is this old. */
#define MIN_NOTE_S .5f

static void sound_note_off(int owner)
{
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on && voices[i].owner == owner) {
            if (voices[i].t < MIN_NOTE_S && owner != SONG_OWNER)
                voices[i].held_off = 1;
            else
                voices[i].gate = 0;
        }
}

/* Friends (K2): up to four more of the same sound sing each note with you, like a little choir.
   Each is tuned a hair off (a few cents sharp or flat) and starts a moment later, so together
   they shimmer like a real ensemble instead of one louder voice. Drums' friends make a soft flam. */
#define FRIEND_OWNER 300
static int friend_owner(int f, int slot) { return FRIEND_OWNER + 32 * f + slot; }

/* With friends on, everyone plays a little softer so the choir is fuller, not louder. */
static float friends_norm(void) { return 1.0f / (1.0f + .22f * (float)knob_friends); }

static volatile uint32_t cpu_load, cpu_peak;   /* the audio render's load, % of its budget (device; ~0 elsewhere) */

static void sound_friends_on(int slot, int kind, int idx, int note, float velocity)
{
    if (cpu_load > 70u)
        return;                       /* the FM-1 is busy: friends sit this note out rather than overload it */
    static const float detune[5] = {0, .11f, -.13f, .21f, -.24f};   /* semitones: about 11 to 24 cents */
    static const float lag_s[5] = {0, .018f, .031f, .045f, .058f};
    for (int f = 1; f <= (int)knob_friends && f <= 4; ++f) {
        int owner = friend_owner(f, slot);
        note_detune = detune[f];
        sound_note_on(owner, kind, idx, note, velocity * .42f * friends_norm(), 0);
        note_detune = 0;
        for (unsigned j = 0; j < VOICE_COUNT; ++j)
            if (voices[j].on && voices[j].owner == owner && voices[j].t == 0)
                voices[j].wait = (uint32_t)(lag_s[f] * SAMPLE_RATE);
    }
}

static void sound_friends_off(int slot)
{
    for (int f = 1; f <= 4; ++f)
        sound_note_off(friend_owner(f, slot));
}

static void toy_start(int kind)
{
    Toy *t = &toys[0];
    if (toys[0].kind && !toys[1].kind)
        t = &toys[1];
    else if (toys[0].kind && toys[1].kind)
        t = toys[0].t > toys[1].t ? &toys[0] : &toys[1];
    *t = (Toy){.kind = (uint8_t)kind};
}

static void sound_click(void) { click_gain = .10f; click_phase = 0; }

static float polyblep(float ph, float dt)
{
    if (ph < dt) {
        float x = ph / dt;
        return x + x - x * x - 1.0f;
    }
    if (ph > 1.0f - dt) {
        float x = (ph - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0;
}

static float saw(float *ph, float dt)
{
    float out = 2.0f * *ph - 1.0f - polyblep(*ph, dt);
    *ph += dt;
    if (*ph >= 1.0f)
        *ph -= 1.0f;
    return out;
}

static float sine_step(float *ph, float dt)
{
    float out = fm_sin_turns(*ph);
    *ph += dt;
    if (*ph >= 1.0f)
        *ph -= fm_floorf(*ph);
    return out;
}

static float sample_read(const int8_t *s, uint32_t len, float pos)
{
    uint32_t i = (uint32_t)pos;
    if (i + 1u >= len)
        return 0;
    float f = pos - (float)i;
    float a = mulaw_table[(uint8_t)s[i]], b = mulaw_table[(uint8_t)s[i + 1u]];
    return a + (b - a) * f;
}

/* release: every source fades this fast once its key is up (seconds to ~-60 dB) */
static float release_step(float seconds) { return fm_expf(-6.9f * INV_RATE / seconds); }

static void render_voice(Voice *v, unsigned index, float vib, unsigned frames)
{
    if (v->wait) {
        if (v->wait >= frames) {
            v->wait -= frames;
            return;
        }
        v->wait = 0;
    }
    /* Silly: every note swoops up into place like a cartoon, more the further the knob is turned */
    if (v->held_off && v->t >= MIN_NOTE_S) {
        v->held_off = 0;
        v->gate = 0;
    }
    if (knob_silly)
        vib *= fm_exp2f(-(float)knob_silly * .08f * fm_expf(-v->t * 12.0f) * (1.0f / 12.0f));
    float t = v->t, dt0 = v->freq * INV_RATE * vib;
    float rel = v->rel, vel = v->vel;
    for (unsigned n = 0; n < frames; ++n) {
        float out = 0;
        if (v->kind == SRC_ANIMAL) {
            out = sample_read(v->smp, v->len, v->pos) * 1.1f;
            v->pos += v->rate * vib;
            if ((uint32_t)v->pos + 1u >= v->len)
                v->on = 0;
            if (v->cut)
                rel *= .9945f;              /* about 30 ms to silence */
            else if (!v->gate && v->choke)
                rel *= .9991f;
        } else if (v->kind == SRC_INST) {
            float dt = dt0;
            switch (v->idx) {
            case INST_PIANO: {
                /* two slightly detuned strings, partials that fade faster the higher they are, a felt hammer */
                float k = 1.1f + v->freq * .0035f;
                float a = fm_minf(1.0f, t * 300.0f) * fm_expf(-t * k);
                float p = v->ph[0], q = v->ph[1];
                float s1 = fm_sin_turns(p) + .5f * fm_sin_turns(2.003f * p) * fm_expf(-t * k * .8f) +
                           .25f * fm_sin_turns(3.009f * p) * fm_expf(-t * k * 1.6f) + .12f * fm_sin_turns(4.02f * p) * fm_expf(-t * k * 3.0f);
                float s2 = fm_sin_turns(q) + .4f * fm_sin_turns(2.003f * q) * fm_expf(-t * k);
                out = (s1 * .6f + s2 * .4f) * a * .55f;
                v->lp += .3f * (frand() - v->lp);
                out += v->lp * fm_expf(-t * 70.0f) * .25f;
                v->ph[0] = p + dt;
                v->ph[1] = q + dt * 1.0012f;
                if (v->ph[0] >= 64.0f)
                    v->ph[0] -= 64.0f;
                if (v->ph[1] >= 64.0f)
                    v->ph[1] -= 64.0f;
                if (!v->gate)
                    rel *= .99955f;
                break;
            }
            case INST_GUITAR:
            case INST_BANJO:
            case INST_EGUITAR: {
                unsigned p = v->ks_pos, q = p + 1u < v->ks_len ? p + 1u : 0u;
                float a = ks_buf[index][p] * (1.0f / 32768.0f), b = ks_buf[index][q] * (1.0f / 32768.0f);
                float keep = v->idx == INST_GUITAR ? .4975f : v->idx == INST_BANJO ? .4890f : .4988f;
                ks_buf[index][p] = (int16_t)((a + b) * keep * 32767.0f);
                v->ks_pos = (uint16_t)q;
                if (v->idx == INST_GUITAR) {
                    v->lp += .35f * (a - v->lp);                 /* warm wooden body */
                    out = v->lp * 1.5f;
                } else if (v->idx == INST_BANJO) {
                    out = (a + (a - v->lp) * 1.4f) * 1.1f;       /* bright, twangy drumhead */
                    v->lp = a;
                    out += sine_step(&v->ph[0], dt * 3.0f) * fm_expf(-t * 14.0f) * .18f;
                } else {
                    float x = a * 4.0f;                          /* electric: overdriven and sustaining */
                    x = x / (1.0f + fm_fabsf(x));
                    v->lp += .25f * (x - v->lp);
                    out = v->lp * .75f;
                }
                if (!v->gate)
                    rel *= v->idx == INST_EGUITAR ? .99970f : .99985f;
                if (t > (v->idx == INST_EGUITAR ? 6.0f : 4.0f))
                    v->on = 0;
                break;
            }
            case INST_SAX: {
                /* a smoky, breathy tenor: a scoop up into the note, a wide slow vibrato, a honky
                   vocal formant around 1 kHz and plenty of air, nothing like the trumpet's bright buzz */
                float scoop = fm_exp2f(-.09f * fm_expf(-t * 9.0f));   /* about a semitone below, sliding up */
                float wob = t > .25f ? fm_sin_turns(t * 4.6f) * .016f * fm_minf(1.0f, (t - .25f) * 2.0f) : 0;
                float d = dt * scoop * (1.0f + wob);
                float s1 = saw(&v->ph[0], d);
                float ph2 = v->ph[0] + .3f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                float reed = s1 - (2.0f * ph2 - 1.0f);
                float a = fm_minf(1.0f, t * 14.0f) * (.85f + .15f * fm_expf(-t * 4.0f));
                v->lp += (.06f + .1f * a * vel) * (reed - v->lp);          /* dark */
                float F = .15f;                                              /* ~1 kHz honk */
                v->decay += F * v->aux;
                float hp = v->lp - v->decay - .35f * v->aux;
                v->aux += F * hp;
                v->lp2 += .3f * (frand() - v->lp2);
                out = (v->lp * .35f + v->aux * .35f + v->lp2 * .06f * (.6f + .4f * a)) * a;
                if (!v->gate)
                    rel *= release_step(.15f);
                break;
            }
            case INST_BASS: {
                float s1 = saw(&v->ph[0], dt);
                float sub = sine_step(&v->ph[1], dt);
                float a = fm_minf(1.0f, t * 200.0f) * (.55f + .45f * fm_expf(-t * 3.0f));
                float cut = .03f + .25f * fm_expf(-t * 9.0f);    /* the filter closes after the pluck */
                v->lp += cut * (s1 - v->lp);
                out = (v->lp * .9f + sub * .7f) * a;
                if (!v->gate)
                    rel *= release_step(.12f);
                if (t > 5.0f)
                    v->on = 0;
                break;
            }
            case INST_VIOLIN: {
                float wob = t > .25f ? fm_sin_turns(t * 5.5f) * .007f * fm_minf(1.0f, (t - .25f) * 3.0f) : 0;
                float s = saw(&v->ph[0], dt * (1.0f + wob)) * .6f + saw(&v->ph[1], dt * (1.0f - wob * .7f) * 1.004f) * .4f;
                v->lp += .32f * (s - v->lp);
                v->lp2 += .32f * (v->lp - v->lp2);
                float a = fm_minf(1.0f, t * 8.0f) * (.85f + .15f * fm_sin_turns(t * 1.3f));
                float body = v->lp - v->lp2;                      /* a little of the wooden body's brightness */
                out = (v->lp2 + body * .5f + frand() * .025f * a) * a * .75f;
                if (!v->gate)
                    rel *= release_step(.35f);
                break;
            }
            case INST_XYLO: {
                float p = v->ph[0];
                out = fm_sin_turns(p) * fm_expf(-t * 6.5f) + .30f * fm_sin_turns(3.0f * p) * fm_expf(-t * 22.0f) +
                      .18f * fm_sin_turns(9.8f * p) * fm_expf(-t * 70.0f) + frand() * fm_expf(-t * 300.0f) * .25f;
                out *= .8f;
                v->ph[0] = p + dt;
                if (v->ph[0] >= 64.0f)
                    v->ph[0] -= 64.0f;
                if (t > 1.6f)
                    v->on = 0;
                break;
            }
            case INST_FLUTE: {
                float wob = t > .2f ? fm_sin_turns(t * 5.0f) * .005f : 0;
                float s = sine_step(&v->ph[0], dt * (1.0f + wob));
                float n = frand();
                v->lp += .08f * (n - v->lp);
                float a = fm_minf(1.0f, t * 14.0f);
                float s2 = sine_step(&v->ph[1], dt * (1.0f - wob) * 1.003f);
                out = (s * .75f + s2 * .25f + .12f * fm_sin_turns(2.0f * v->ph[0]) + v->lp * (.06f + .45f * fm_expf(-t * 25.0f))) * a * .7f;   /* a little breath at the start, then a clear tone */
                if (!v->gate)
                    rel *= release_step(.25f);
                break;
            }
            case INST_TRUMPET: {
                float scoop = fm_exp2f(-.12f * fm_expf(-t * 40.0f)) * (1.0f + (t > .35f ? fm_sin_turns(t * 5.5f) * .006f * fm_minf(1.0f, (t - .35f) * 2.5f) : 0));
                float s = saw(&v->ph[0], dt * scoop);
                /* bright, buzzy brass: the filter blares wide open at the start, then settles bright */
                float a = fm_minf(1.0f, t * 40.0f) * (.82f + .18f * fm_expf(-t * 6.0f));
                float cut = fm_minf(.95f, .35f + .5f * fm_expf(-t * 10.0f) * vel + .1f * a);
                v->lp += cut * (s - v->lp);
                v->lp2 += cut * (v->lp - v->lp2);
                float x = v->lp2 * 1.8f;
                out = x / (1.0f + fm_fabsf(x)) * a * .7f;
                if (!v->gate)
                    rel *= release_step(.2f);
                break;
            }
            case INST_CLARINET: {
                /* hollow and woody: a square wave (odd harmonics only), soft and round, a touch of breath */
                float wob = t > .4f ? fm_sin_turns(t * 5.0f) * .004f : 0;
                float d = dt * (1.0f + wob);
                float s1 = saw(&v->ph[0], d);
                float ph2 = v->ph[0] + .5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                float sq = s1 - (2.0f * ph2 - 1.0f);
                float a = fm_minf(1.0f, t * 18.0f);
                float cut = .12f + .12f * vel;
                v->lp += cut * (sq - v->lp);
                v->lp2 += cut * (v->lp - v->lp2);
                v->aux += .2f * (frand() - v->aux);
                out = (v->lp2 * .36f + v->aux * .025f * a) * a;
                if (!v->gate)
                    rel *= release_step(.12f);
                break;
            }
            default: {   /* music box */
                float p = v->ph[0];
                out = fm_sin_turns(p) * fm_expf(-t * 1.9f) * (1.0f + .08f * fm_sin_turns(t * 4.0f)) +
                      .22f * fm_sin_turns(5.4f * p) * fm_expf(-t * 7.0f) + .12f * fm_sin_turns(2.0f * p) * fm_expf(-t * 3.0f);
                out *= .7f;
                v->ph[0] = p + dt;
                if (v->ph[0] >= 64.0f)
                    v->ph[0] -= 64.0f;
                if (t > 3.0f)
                    v->on = 0;
                break;
            }
            }
        } else if (v->kind == SRC_VEHICLE) {
            /* vehicles, every one played at the key's pitch */
            float dt = dt0;
            switch (v->idx) {
            case VEH_CAR: {                                    /* beep beep: two horns a third apart */
                float s = saw(&v->ph[0], dt) + saw(&v->ph[1], dt * 1.26f);
                v->lp += .22f * (s - v->lp);
                v->lp2 += .5f * (v->lp - v->lp2);
                out = v->lp2 * fm_minf(1.0f, t * 200.0f) * .45f;
                if (!v->gate) rel *= release_step(.06f);
                break;
            }
            case VEH_TRAIN: {                                  /* a steam whistle chord with breath */
                float scoop = fm_exp2f(-.08f * fm_expf(-t * 12.0f));
                float s = sine_step(&v->ph[0], dt * scoop) + .8f * sine_step(&v->ph[1], dt * scoop * 1.19f) +
                          .6f * sine_step(&v->ph[2], dt * scoop * 1.5f);
                v->lp += .15f * (frand() - v->lp);
                float a = fm_minf(1.0f, t * 12.0f);
                out = (s * .32f + v->lp * .5f) * a;
                if (!v->gate) rel *= release_step(.3f);
                break;
            }
            case VEH_FIRE: {                                   /* wee-oo: the siren wails up and down */
                float u = t * .9f - fm_floorf(t * .9f), tri = u < .5f ? u * 2.0f : 2.0f - u * 2.0f;
                float d = dt * fm_exp2f(tri * .6f);
                float s = sine_step(&v->ph[0], d);
                out = (s + .25f * fm_sin_turns(3.0f * v->ph[0])) * fm_minf(1.0f, t * 40.0f) * .5f;
                if (!v->gate) rel *= release_step(.2f);
                break;
            }
            case VEH_PLANE: {                                  /* a fly-by: engine hum and a whoosh that swells and dips in pitch */
                float k = fm_minf(t / 1.8f, 1.0f), swell = fm_sin_turns(k * .5f);
                float d = dt * .5f * (1.06f - .12f * k);
                float s = saw(&v->ph[0], d);
                v->lp += .08f * (s - v->lp);
                float nz = frand();
                v->lp2 += (.05f + .2f * swell) * (nz - v->lp2);
                out = (v->lp * .6f + v->lp2 * .7f) * swell;
                if (t > 1.8f) v->on = 0;
                break;
            }
            case VEH_BOAT: {                                   /* toot: a deep, slow foghorn */
                float s = saw(&v->ph[0], dt * .5f) + saw(&v->ph[1], dt * .5f * 1.003f);
                v->lp += .06f * (s - v->lp);
                v->lp2 += .3f * (v->lp - v->lp2);
                out = v->lp2 * fm_minf(1.0f, t * 5.0f) * .7f;
                if (!v->gate) rel *= release_step(.4f);
                break;
            }
            case VEH_BIKE: {                                   /* ring ring: a little bell struck twice */
                float out2 = 0;
                for (int strike = 0; strike < 2; ++strike) {
                    float u = t - .18f * (float)strike;
                    if (u < 0) continue;
                    float p = u * v->freq * 2.0f;
                    out2 += (fm_sin_turns(p) * fm_expf(-u * 3.0f) + .5f * fm_sin_turns(p * 2.76f) * fm_expf(-u * 6.0f) +
                             .25f * fm_sin_turns(p * 5.4f) * fm_expf(-u * 12.0f)) * fm_minf(1.0f, u * 800.0f);
                }
                out = out2 * .35f;
                if (t > 1.6f) v->on = 0;
                break;
            }
            case VEH_TRACTOR: {                                /* putt-putt: the engine thumps faster on higher keys */
                float rate = 5.0f + v->freq * (1.0f / 60.0f);
                float local = t - fm_floorf(t * rate) / rate, env = fm_expf(-local * 28.0f);
                float s = sine_step(&v->ph[0], dt * .5f);
                v->lp += .2f * (frand() - v->lp);
                out = (s * .8f + v->lp * .6f) * env * fm_minf(1.0f, t * 100.0f);
                if (!v->gate) rel *= release_step(.12f);
                break;
            }
            case VEH_POLICE: {                                 /* woo-woo: a bright two-tone siren, high then low */
                float d = dt * ((((unsigned)(t * 2.4f)) & 1u) ? .79f : 1.0f);
                float s = saw(&v->ph[0], d) * .6f + sine_step(&v->ph[1], d);
                v->lp += .3f * (s - v->lp);
                out = v->lp * fm_minf(1.0f, t * 60.0f) * .42f;
                if (!v->gate) rel *= release_step(.15f);
                break;
            }
            default: {                                         /* blast off: a roar and a tone that climbs */
                float d = dt * .5f * fm_exp2f(fm_minf(t, 1.3f) * 2.4f);
                float s = saw(&v->ph[0], d);
                v->lp += .3f * (s - v->lp);
                v->lp2 += .12f * (frand() - v->lp2);
                float a = fm_minf(1.0f, t * 30.0f) * (t > 1.2f ? fm_expf(-(t - 1.2f) * 6.0f) : 1.0f);
                out = (v->lp * .4f + v->lp2 * .9f) * a;
                if (t > 1.9f) v->on = 0;
                break;
            }
            }
        } else if (v->idx == KIT_STEEL) {
            float p = v->ph[0], a = fm_expf(-t * 3.2f) * fm_minf(1.0f, t * 400.0f);
            out = (fm_sin_turns(p) + .45f * fm_sin_turns(2.0f * p) + .22f * fm_sin_turns(3.02f * p) +
                   .1f * fm_sin_turns(4.1f * p) * fm_expf(-t * 10.0f)) * a * .55f;
            v->ph[0] = p + dt0;
            if (v->ph[0] >= 64.0f)
                v->ph[0] -= 64.0f;
            if (t > 2.2f)
                v->on = 0;
        } else {
            const Drum *d = &kits[v->idx][v->slot];
            float k = v->aux;
            if (d->tone > 0) {
                /* a pitch-swept sine, gently rounded (warmer, punchier) */
                float f = (d->f1 + (d->f0 - d->f1) * v->env[1]) * k;
                float sn = sine_step(&v->ph[0], f * INV_RATE) * 1.4f;
                sn = sn / (1.0f + fm_fabsf(sn) * .4f);
                out += sn * v->env[0] * d->tone;
                v->env[0] *= v->mul[0];
                v->env[1] *= v->mul[1];
                if (d->f0 < 220.0f && t < .006f)
                    out += frand() * (1.0f - t * (1.0f / .006f)) * .25f * d->tone;   /* the beater's click */
            }
            if (d->noise > 0) {
                /* noise through a state-variable filter: low-pass for thuds, band-pass for snares and shakers */
                float n = frand(), env = v->env[2];
                if (d->claps) {
                    float gap = d->claps > 3 ? .028f : .011f;
                    float last = (float)(d->claps - 1u) * gap;
                    if (t < last) env = fm_expf(-(t - gap * fm_floorf(t / gap)) * 140.0f);
                    else env = fm_expf(-(t - last) * d->noise_decay);
                } else {
                    v->env[2] *= v->mul[2];
                }
                float F = d->noise_cut * .9f;
                if (F > 1.0f) F = 1.0f;
                float hp = n - v->lp - .9f * v->bp;
                v->bp += F * hp;
                v->lp += F * v->bp;
                float shaped = d->noise_high ? hp * .3f + v->bp * .85f : v->lp;
                out += shaped * env * d->noise;
            }
            if (d->metal > 0) {
                /* four detuned square waves, high-passed: a cymbal or cowbell's clang */
                float f = d->metal_f * k * INV_RATE;
                v->ph[1] += f;
                v->ph[2] += f * 1.483f;
                v->ph3 += f * 1.932f;
                if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
                if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
                if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                float sq = (v->ph[1] < .5f ? 1.0f : -1.0f) + (v->ph[2] < .5f ? 1.0f : -1.0f) + (v->ph3 < .5f ? .45f : -.45f);
                v->lp2 += .35f * (sq - v->lp2);
                out += (sq - v->lp2) * .3f * v->env[3] * d->metal;
                v->env[3] *= v->mul[3];
            }
            if (d->animal >= 0 && v->smp) {
                out += sample_read(v->smp, v->len, v->pos) * fm_expf(-t * d->sample_decay) * 1.1f;   /* rare: animal drums */
                v->pos += v->rate;
                if ((uint32_t)v->pos + 1u >= v->len)
                    v->on = 0;
            }
            if (t > v->decay && !(d->animal >= 0 && v->smp))
                v->on = 0;
        }
        if (v->cut && v->kind != SRC_ANIMAL)
            rel *= .9945f;                  /* stolen or shed: about 30 ms to silence */
        block_mix[n] += out * vel * rel;
        t += INV_RATE;
        if (rel < .0005f)
            v->on = 0;
        if (!v->on)
            break;
    }
    v->t = t;
    v->rel = rel;
}

static float toy_sample(Toy *y)
{
    float t = y->t, out = 0;
    switch (y->kind) {
    case TOY_BOING: {
        float f = 110.0f + 330.0f * fm_expf(-t * 5.0f) + 45.0f * fm_sin_turns(t * 14.0f) * fm_expf(-t * 2.0f);
        out = sine_step(&y->ph, f * INV_RATE) * fm_expf(-t * 3.2f);
        if (t > 1.2f) y->kind = 0;
        break;
    }
    case TOY_SPARKLE:
    case TOY_STAR: {
        static const uint8_t steps[] = {0, 4, 7, 12, 16, 19, 24, 28};
        float rate = y->kind == TOY_STAR ? .045f : .065f;
        unsigned i = (unsigned)(t / rate);
        if (i >= sizeof steps) {
            if (t > rate * sizeof steps + .4f) y->kind = 0;
            i = sizeof steps - 1u;
        }
        float local = t - (float)i * rate, f = 1046.5f * fm_exp2f((float)steps[i] / 12.0f);
        float tri = sine_step(&y->ph, f * INV_RATE);
        out = tri * fm_expf(-local * 9.0f) * .55f;
        break;
    }
    case TOY_SIREN: {
        float f = ((unsigned)(t * 4.0f) & 1u) ? 650.0f : 950.0f;
        float s = sine_step(&y->ph, f * INV_RATE);
        out = (s + .3f * fm_sin_turns(3.0f * y->ph)) * .35f * fm_minf(1.0f, (1.6f - t) * 6.0f);
        if (t > 1.6f) y->kind = 0;
        break;
    }
    case TOY_WHOOSH: {
        float c = .02f + .5f * fm_minf(1.0f, t * 1.3f);
        y->lp += c * (frand() - y->lp);
        y->aux += c * .5f * (y->lp - y->aux);
        out = (y->lp - y->aux) * fm_sin_turns(fm_minf(t, 1.0f) * .5f) * 1.4f;
        if (t > 1.0f) y->kind = 0;
        break;
    }
    case TOY_PARTY: {
        static const uint8_t steps[] = {0, 4, 7, 12, 7, 12, 16, 24};
        unsigned i = (unsigned)(t / .09f);
        if (i >= sizeof steps) i = sizeof steps - 1u;
        float f = 523.25f * fm_exp2f((float)steps[i] / 12.0f);
        out = sine_step(&y->ph, f * INV_RATE) * fm_expf(-(t - (float)i * .09f) * 7.0f) * .5f;
        out += frand() * fm_expf(-t * 18.0f) * .5f;
        if (t > 1.2f) y->kind = 0;
        break;
    }
    case TOY_POP: {
        float local = t < .16f ? t : t - .16f;
        float f = 350.0f + 1400.0f * fm_minf(1.0f, local * 25.0f);
        out = sine_step(&y->ph, f * INV_RATE) * fm_expf(-local * 35.0f) * .7f;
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
        float f = 2200.0f * fm_expf(-t * 11.0f) + 90.0f;
        out = saw(&y->ph, f * INV_RATE) * fm_expf(-t * 6.0f) * .35f;
        if (t > .5f) y->kind = 0;
        break;
    }
    case TOY_SLIDE_UP:
    case TOY_SLIDE_DOWN:
    case TOY_WAKE: {
        float len = y->kind == TOY_WAKE ? .25f : .6f, x = fm_minf(1.0f, t / len);
        float f = y->kind == TOY_SLIDE_DOWN ? 1300.0f - 950.0f * x : 330.0f + (y->kind == TOY_WAKE ? 700.0f : 950.0f) * x;
        f *= 1.0f + .02f * fm_sin_turns(t * 7.0f);
        out = sine_step(&y->ph, f * INV_RATE) * .5f * fm_minf(1.0f, (len + .08f - t) * 12.0f);
        if (t > len + .08f) y->kind = 0;
        break;
    }
    case TOY_DRUMROLL: {
        if (t < .9f) {
            float rate = 14.0f + 16.0f * t, local = t - fm_floorf(t * rate) / rate;
            y->lp += .4f * (frand() - y->lp);
            out = (frand() - y->lp) * fm_expf(-local * 50.0f) * (.3f + .4f * t);
        } else {
            y->lp += .6f * (frand() - y->lp);
            out = (frand() - y->lp) * fm_expf(-(t - .9f) * 2.6f) * .7f;
            out += sine_step(&y->ph, 120.0f * INV_RATE) * fm_expf(-(t - .9f) * 6.0f) * .6f;
        }
        if (t > 2.2f) y->kind = 0;
        break;
    }
    case TOY_TADA: {
        float f1 = 523.25f, f2 = t < .14f ? 523.25f : t < .3f ? 659.25f : 783.99f;
        float s = saw(&y->ph, (t < .3f ? f1 : f1) * INV_RATE) * (t < .12f || t > .3f ? 1.0f : 0);
        float s2 = saw(&y->ph2, f2 * INV_RATE);
        float a = t < .3f ? 1.0f : fm_expf(-(t - .3f) * 1.8f);
        y->lp += .12f * ((s + s2) - y->lp);
        out = y->lp * .32f * a;
        if (t > 1.8f) y->kind = 0;
        break;
    }
    case TOY_YAWN: {
        float f = 290.0f - 110.0f * fm_minf(1.0f, t / 1.2f);
        float s = saw(&y->ph, f * INV_RATE);
        float open = fm_sin_turns(fm_minf(t / 1.3f, 1.0f) * .5f);
        y->lp += (.02f + .12f * open) * (s - y->lp);
        out = y->lp * open * .6f;
        if (t > 1.3f) y->kind = 0;
        break;
    }
    case TOY_SNORE: {
        y->lp += .03f * (frand() - y->lp);
        float in = t < 1.0f ? fm_sin_turns(t * .5f) : 0;
        out = y->lp * in * .9f;
        if (t > 1.1f && t < 1.8f)
            out += sine_step(&y->ph, (1100.0f - 300.0f * (t - 1.1f)) * INV_RATE) * .05f * fm_sin_turns((t - 1.1f) / .7f * .5f);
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
    sound_friends_on(31, song_source_kind, song_source_idx, song_note(s, i), .82f);   /* friends sing the song too */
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

/* who sings the song: the current sound; drum kits sing on the steel drum */
static void song_set_source(int kind, int idx)
{
    song_source_kind = kind;
    song_source_idx = idx;
    if (kind == SRC_DRUM)
        song_source_idx = KIT_STEEL;
}

static void song_start(int kind, int idx)
{
    song_set_source(kind, idx);
    song_pos = 0;
    song_playing = 1;
    song_trigger();
}

static void song_stop(void)
{
    song_playing = 0;
    sound_note_off(SONG_OWNER);
    sound_friends_off(31);
}

static void sound_midi(void)
{
    uint32_t pkt;
    int port;
    for (unsigned i = 0; i < 32 && plat_midi_in(&pkt, &port); ++i)
        (void)pkt;   /* MIDI in is ignored: the toy plays from its own panel */
}

/* ---- spoken names: a friendly voice says the sound or song you pick (ElevenLabs takes, tools/make_voice.py).
   When nothing is sounding it speaks up and the sound's preview waits for it; when something is playing it
   says it softly over the top, the music dipping only a little and never stopping. */
#define PREVIEW_OWNER 201
static const int16_t ima_steps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
    5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767};
static const int8_t ima_index[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static volatile int say_clip = -1, say_soft;
static uint32_t say_pos;
static int say_pred, say_step;
static float say_frac, say_prev, say_cur, say_lp, say_gain, say_duck = 1.0f;
static int then_kind = -1, then_idx, then_note;   /* a preview waiting for the name to finish */

/* is anything sounding apart from a preview? (a song, a held key, a ringing tail) */
static int sound_busy(void)
{
    if (song_playing)
        return 1;
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on && voices[i].owner != PREVIEW_OWNER)
            return 1;
    return 0;
}

static void sound_say(int clip)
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

/* play a sound's preview now, or right after the name when the name is spoken out loud */
static void sound_preview(int kind, int idx, int note)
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
    sound_note_off(PREVIEW_OWNER);   /* a short preview: held for the minimum note length, then released */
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

/* the next output sample of the spoken name (0 when quiet) */
static float say_sample(void)
{
    say_duck += ((say_clip >= 0 && say_soft ? .72f : 1.0f) - say_duck) * .0004f;
    if (say_clip < 0)
        return 0;
    say_frac += (float)VOICE_RATE * INV_RATE;
    while (say_frac >= 1.0f) {
        say_frac -= 1.0f;
        say_prev = say_cur;
        if (say_pos < voice_clips[say_clip][1]) {
            say_cur = say_decode();
        } else if (say_cur != 0 || say_prev != 0) {
            say_cur = 0;
        } else {
            say_clip = -1;
            say_lp = 0;
            if (then_kind >= 0) {
                int k = then_kind;
                then_kind = -1;
                sound_note_on(PREVIEW_OWNER, k, then_idx, then_note, .8f, 1);
                sound_note_off(PREVIEW_OWNER);
            }
            return 0;
        }
    }
    say_lp += .42f * (say_prev + (say_cur - say_prev) * say_frac - say_lp);   /* smooths the 8 kHz steps */
    return say_lp * say_gain;
}

#ifdef PLAT_HOST
static uint64_t cost_ticks[4], cost_frames[4];
static uint32_t render_ns_max;
/* measuring only: how hot each stage of the mix runs (read with expect, which resets them) */
static float mix_min = 1.0f, peak_toy, peak_echo, peak_room, peak_seen, peak_mix, peak_pre, lim_min = 1.0f;
static unsigned inner_clips;
#define MEASURE(v, slot) do { if (fm_fabsf(v) > (slot)) (slot) = fm_fabsf(v); } while (0)
#define INNER(v) do { if (fm_fabsf(v) > 1.0f) ++inner_clips; } while (0)
#else
#define MEASURE(v, slot) do { } while (0)
#define INNER(v) do { } while (0)
#endif
#define LIM_THRESH .6f
#define MIX_THRESH .55f
#define MAKEUP 1.25f
static float lim_env, mix_env;
void app_render(int32_t *stereo, uint32_t frames, uint32_t master_q12)
{
    /* CPU guard: if the last renders ran hot, fade out the least important voice (one let go, or a friend's,
       or the oldest) so the audio never runs late, which on the FM-1 sounds like a stuck buzz */
    cpu_load = plat_cpu_pct();
    if (cpu_load > cpu_peak)
        cpu_peak = cpu_load;
    /* no denormals: decaying state is snapped to zero once it is far below hearing, because tiny
       floats can be very slow on an embedded FPU and would eat the render's budget in silence */
    if (fm_fabsf(mix_env) < 1e-5f) mix_env = 0;
    if (fm_fabsf(lim_env) < 1e-5f) lim_env = 0;
    if (fm_fabsf(warm_lp_l) < 1e-9f) warm_lp_l = 0;
    if (fm_fabsf(echo_in) < 1e-9f) echo_in = 0;
    if (fm_fabsf(wah_lp) < 1e-9f) wah_lp = 0;
    if (fm_fabsf(wah_bp) < 1e-9f) wah_bp = 0;
    for (unsigned c = 0; c < 3; ++c)
        if (fm_fabsf(room_lp[c]) < 1e-9f) room_lp[c] = 0;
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
    vib_phase += (float)frames * INV_RATE * 5.0f;
    if (vib_phase >= 1.0f)
        vib_phase -= 1.0f;
    float silly = (float)knob_silly * .01f;
    float vib = fm_exp2f(fm_sin_turns(vib_phase) * silly * .2f);   /* up to about 1.5 semitones of wobble */
    /* Silly also brings a wah-wah tremolo from a quarter of the way, and a crunchy toy-robot voice past 60 */
    float trem_depth = silly > .25f ? (silly - .25f) * .75f : 0;
    /* past 40 a wah-wah filter sweeps the sound, past 50 it goes fuzzy, past 80 an alien ring-modulator joins */
    float wah = silly > .4f ? fm_minf(1.0f, (silly - .4f) * 3.0f) : 0;
    float fuzz = silly > .5f ? 1.0f + (silly - .5f) * 16.0f : 0;
    float ring = silly > .8f ? (silly - .8f) * 5.0f : 0;
    unsigned crush = knob_silly > 60 ? 1u + (unsigned)(knob_silly - 60) / 8u : 1u;
    float steps = knob_silly > 60 ? 64.0f - (float)(knob_silly - 60) * .8f : 0;
    float wx[WX_COUNT];
    weather_weights(knob_night, wx);
    /* bright in the sun, a little dull in the rain, soft and muffled in the snow, warm at sunset and night */
    float cutoff = 14000.0f * wx[WX_SUN] + 8000.0f * wx[WX_RAIN] + 3800.0f * wx[WX_SNOW] + 5500.0f * wx[WX_SUNSET] + 3000.0f * wx[WX_NIGHT];
    warm_coeff = 1.0f - fm_expf(-6.2831853f * cutoff * INV_RATE);
    float echo = fm_maxf((float)knob_echo * .01f, .3f * wx[WX_NIGHT]);   /* night adds a little room */
    echo_wet += .05f * (echo * .7f - echo_wet);
    echo_feedback += .05f * ((echo > 0 ? .25f + .4f * echo : 0) - echo_feedback);
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;

    memset(block_mix, 0, frames * sizeof block_mix[0]);
    for (unsigned i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].on) {
#ifdef PLAT_HOST
            uint32_t t0 = plat_ticks24();
            unsigned k = voices[i].kind == SRC_DRUM && voices[i].idx != KIT_STEEL ? 2u : voices[i].kind;
            render_voice(&voices[i], i, vib, frames);
            cost_ticks[k] += plat_ticks24() - t0;
            cost_frames[k] += frames;
#else
            render_voice(&voices[i], i, vib, frames);
#endif
        }

    for (unsigned n = 0; n < frames; ++n) {
        float x = block_mix[n] * .42f;
        MEASURE(x, peak_mix);
        /* the voice mix gets its own limiter, before the echo and the room, so a big stack (chords, friends,
           a mash) turns down smoothly and never drives the effects into distortion */
        {
            float ax = fm_fabsf(x);
            mix_env = ax > mix_env ? ax : mix_env * .99989f;
            if (mix_env > MIX_THRESH) x *= MIX_THRESH / mix_env;
#ifdef PLAT_HOST
            if (mix_env > MIX_THRESH && MIX_THRESH / mix_env < mix_min) mix_min = MIX_THRESH / mix_env;
#endif
        }
        if (trem_depth > 0) {
            trem_phase += 6.5f * INV_RATE;
            if (trem_phase >= 1.0f) trem_phase -= 1.0f;
            x *= 1.0f - trem_depth * (.5f + .5f * fm_sin_turns(trem_phase));
        }
        if (wah > 0) {
            wah_phase += 1.6f * INV_RATE;
            if (wah_phase >= 1.0f) wah_phase -= 1.0f;
            float F = 6.2831853f * (350.0f + 1900.0f * (.5f + .5f * fm_sin_turns(wah_phase))) * INV_RATE;
            wah_lp += F * wah_bp;
            float hp = x - wah_lp - .22f * wah_bp;
            wah_bp += F * hp;
            x += (wah_bp * 1.4f - x) * wah;
        }
        if (fuzz > 0) {
            float d = x * fuzz;
            x = d / (1.0f + fm_fabsf(d)) * .35f;
        }
        if (ring > 0) {
            ring_phase += 190.0f * INV_RATE;
            if (ring_phase >= 1.0f) ring_phase -= 1.0f;
            x *= 1.0f - ring + ring * fm_sin_turns(ring_phase) * 1.6f;
        }
        if (crush > 1u) {
            if (++crush_count >= crush) {
                crush_count = 0;
                crush_hold = fm_floorf(x * steps + .5f) / steps;
            }
            x = crush_hold;
        }
        {
            float toy = 0;
            for (unsigned j = 0; j < TOY_COUNT; ++j)
                if (toys[j].kind)
                    toy += toy_sample(&toys[j]) * .32f;
            MEASURE(toy, peak_toy);
            x += toy;
        }
        if (click_gain > .0005f) {
            x += fm_sin_turns(click_phase) * click_gain;
            click_phase += 2600.0f * INV_RATE;
            if (click_phase >= 1.0f)
                click_phase -= 1.0f;
            click_gain *= .9965f;
        }
        /* the echo line runs at a quarter rate: read it smoothly between its stored samples, since holding
           each one for four output samples left a fizzy, hissy edge on every echo */
        float tap;
        {
            float older = echo_buf[(echo_head - 3601u) & (ECHO_SIZE - 1u)], newer = echo_buf[(echo_head - 3600u) & (ECHO_SIZE - 1u)];
            tap = (older + (newer - older) * (float)quarter * .25f) * (1.0f / 32768.0f);
        }
        echo_in += .2f * (x * .5f + tap * echo_feedback - echo_in);   /* half in, twice out: the repeats never pile up past full scale */
        if (++quarter == 4u) {
            quarter = 0;
            INNER(echo_in);
            echo_buf[echo_head] = (int16_t)(clip(echo_in) * 32767.0f);
            echo_head = (echo_head + 1u) & (ECHO_SIZE - 1u);
        }
        float y = x + tap * echo_wet * 2.0f;
        MEASURE(tap * echo_wet * 2.0f, peak_echo);
        {
            static const unsigned len[4] = {ROOM_A, ROOM_B, ROOM_C, ROOM_D}, base[4] = {0, ROOM_A, ROOM_A + ROOM_B, ROOM_A + ROOM_B + ROOM_C};
            float wet = 0;
            for (unsigned c = 0; c < 3; ++c) {
                int16_t *b = &room_buf[base[c] + room_pos[c]];
                float d = (float)*b * (1.0f / 32768.0f);
                room_lp[c] += .45f * (d - room_lp[c]);
                INNER(x * .3f + room_lp[c] * .72f);
                *b = (int16_t)(clip(x * .3f + room_lp[c] * .72f) * 32767.0f);
                if (++room_pos[c] >= len[c]) room_pos[c] = 0;
                wet += d;
            }
            int16_t *ab = &room_buf[base[3] + room_pos[3]];
            float ad = (float)*ab * (1.0f / 32768.0f), ain = wet * .33f;
            INNER(ain + ad * .5f);
            *ab = (int16_t)(clip(ain + ad * .5f) * 32767.0f);
            if (++room_pos[3] >= len[3]) room_pos[3] = 0;
            y += (ad - ain * .5f) * .28f;
            MEASURE((ad - ain * .5f) * .28f, peak_room);
        }
        /* weather sounds, quiet and only for a few seconds after playing: rain patter and crickets */
        if (ambience_hold) --ambience_hold;
        amb_env += ((ambience_hold ? 1.0f : 0) - amb_env) * .00005f;
        if (amb_env > .001f) {
            if (wx[WX_RAIN] > 0) {
                float nz = frand();
                rain_lp += .45f * (nz - rain_lp);
                rain_lp2 += .04f * (rain_lp - rain_lp2);
                float hiss = (rain_lp - rain_lp2) * .035f;
                if (drip_amp < .002f && (noise_seed & 4095u) < 1u) {
                    drip_amp = .05f;
                    drip_freq = 900.0f + (float)(noise_seed >> 20) * 1.4f;
                }
                drip_phase += drip_freq * INV_RATE;
                if (drip_phase >= 1.0f) drip_phase -= 1.0f;
                drip_freq *= 1.00012f;
                float drip = fm_sin_turns(drip_phase) * drip_amp;
                drip_amp *= .9985f;
                y += (hiss + drip) * wx[WX_RAIN] * amb_env;
            }
            if (wx[WX_NIGHT] > 0) {
                cricket_t += INV_RATE;
                if (cricket_t >= 1.4f) cricket_t -= 1.4f;
                float c = 0;
                for (int pulse = 0; pulse < 3; ++pulse) {
                    float u = cricket_t - .045f * (float)pulse;
                    if (u >= 0 && u < .03f)
                        c = fm_sin_turns(u * 4300.0f) * fm_sin_turns(u * (1.0f / .03f) * .5f);
                }
                y += c * .018f * wx[WX_NIGHT] * amb_env;
            }
        }
        y = y * say_duck + say_sample();
        /* a gentle limiter: when many voices stack (friends, chords) the level is turned down smoothly
           instead of pushing the soft clipper into distortion. Instant attack, ~0.2 s release. */
        {
            y *= MAKEUP;
            MEASURE(y, peak_pre);
            float a = fm_fabsf(y);
            lim_env = a > lim_env ? a : lim_env * .99989f;
            float g = lim_env > LIM_THRESH ? LIM_THRESH / lim_env : 1.0f;
            y *= g;
#ifdef PLAT_HOST
            if (g < lim_min) lim_min = g;
#endif
        }
        warm_lp_l += warm_coeff * (y - warm_lp_l);
#ifdef PLAT_HOST
        if (fm_fabsf(warm_lp_l * 1.1f) > peak_seen) peak_seen = fm_fabsf(warm_lp_l * 1.1f);
#endif
        float out = clip(warm_lp_l * 1.1f) * gain;
        stereo[2 * n] = (int32_t)out;
        stereo[2 * n + 1] = (int32_t)out;
    }
#ifdef PLAT_HOST
    {
        uint32_t ns = (plat_ticks24() - render_t0) * 1000u / 24u / (frames ? frames : 1u);   /* per output sample */
        if (ns > render_ns_max) render_ns_max = ns;
    }
#endif
}
