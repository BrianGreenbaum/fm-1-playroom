#pragma once
#include <stdint.h>
#include "plat.h"

#define VOICE_COUNT 16
#define TOY_COUNT 2
#define SONG_OWNER 200
#define CHORD_OWNER 100     /* 100..159: the extra notes of a chord, two per key */
#define PREVIEW_OWNER 201
#define TUNE_OWNER 210      /* 210..236: a key played by My tune or Copycat */
#define FRIEND_OWNER 300

/* Drum kits play on two groups of five white keys, C D E F G in each octave: the lit keys. */
#define DRUM_KEYS (0x5A80000u | 0x5A80u)   /* bits 7 9 11 12 14 and 19 21 23 24 26 */

enum { SRC_ANIMAL, SRC_INST, SRC_DRUM, SRC_VEHICLE, SRC_SEA, SRC_SPACE, SRC_MONSTER, SRC_KINDS };
enum { VEH_CAR, VEH_TRAIN, VEH_FIRE, VEH_PLANE, VEH_BOAT, VEH_BIKE, VEH_TRACTOR, VEH_ROCKET, VEH_POLICE, VEH_COUNT };
enum { SEA_WHALE, SEA_DOLPHIN, SEA_FISH, SEA_CRAB, SEA_JELLYFISH, SEA_SUBMARINE, SEA_COUNT };
enum { SPACE_ALIEN, SPACE_ROBOT, SPACE_UFO, SPACE_ASTRONAUT, SPACE_PLANET, SPACE_STAR, SPACE_COUNT };
enum { MON_FUZZY, MON_SLIME, MON_GHOST, MON_DRAGON, MON_YETI, MON_GIGGLE, MON_COUNT };
enum { INST_PIANO, INST_GUITAR, INST_BANJO, INST_VIOLIN, INST_XYLO, INST_FLUTE, INST_TRUMPET, INST_MUSICBOX,
       INST_SAX, INST_BASS, INST_EGUITAR, INST_CLARINET, INST_COUNT };
enum { KIT_TOY, KIT_BONGO, KIT_POTS, KIT_BODY, KIT_ROCK, KIT_MARCH, KIT_STEEL, KIT_LATIN, KIT_COUNT };
enum { AN_COW, AN_DUCK, AN_CAT, AN_DOG, AN_SHEEP, AN_FROG, AN_BIRD, AN_LION, AN_PIG, AN_HORSE, AN_CHICK, AN_OWL,
       AN_ELEPHANT, AN_DONKEY, AN_GOAT, AN_ROOSTER, ANIMAL_COUNT };
enum { TOY_NONE, TOY_BOING, TOY_SPARKLE, TOY_SIREN, TOY_WHOOSH, TOY_PARTY, TOY_POP, TOY_HONK, TOY_ZAP,
       TOY_SLIDE_UP, TOY_SLIDE_DOWN, TOY_DRUMROLL, TOY_TADA, TOY_YAWN, TOY_SNORE, TOY_WAKE, TOY_STAR, TOY_KINDS };
enum { WX_SUN, WX_RAIN, WX_SNOW, WX_SUNSET, WX_NIGHT, WX_COUNT };

/* Voice clip bank offsets (must match app/voice_gen.h). */
#define VOICE_ANIMALS 0
#define VOICE_INSTRUMENTS 16
#define VOICE_DRUMS 28
#define VOICE_VEHICLES 36
#define VOICE_SONGS 45
#define VOICE_SEA 57         /* after the songs */
#define VOICE_SPACE 63       /* after the sea */
#define VOICE_MONSTERS 69    /* after space; silent until sounds/voice/monsters.mp3 is added */

typedef struct {
    const char *name;
    uint16_t unit_ms;          /* one sixteenth */
    uint16_t count;
    const uint8_t *notes;      /* note, length, note, length ... */
} Song;

#define SONG_COUNT 12
extern const Song songs[SONG_COUNT];

static inline int song_note(const Song *s, unsigned i) { return s->notes[2u * (i % s->count)]; }
static inline unsigned song_len(const Song *s, unsigned i) { return s->notes[2u * (i % s->count) + 1u]; }

/* Note events for the picture, filled by both the keys and the song player. */
typedef struct { uint8_t note, key, song; } NoteEvent;
extern NoteEvent note_events[16];
extern volatile uint32_t note_serial;

extern const int8_t drum_key_slot[NKEYS];

/* Read by the render, written by the panel. */
extern volatile uint8_t knob_size, knob_silly, knob_night, knob_echo, knob_friends;
extern volatile uint8_t active_pressure;   /* 0..127 max pressure on held keys, for visual feedback */

/* The song player runs on the audio clock. */
extern volatile int song_playing;
extern volatile unsigned song_index, song_pos;

/* My tune: the last thing played on the keys, and its replay on the audio clock. */
extern volatile int tune_playing, tune_done;
extern volatile uint32_t tune_lit;      /* the keys it is holding */

/* Engine diagnostics and speech state. */
extern volatile uint32_t cpu_load, cpu_peak;
extern volatile int say_clip, say_soft;

void weather_weights(int knob, float w[WX_COUNT]);
void sound_reset(void);
void sound_note_on(int owner, int kind, int idx, int note, float velocity, int choke);
void sound_note_off(int owner);
float friends_norm(void);
void sound_friends_on(int slot, int kind, int idx, int note, float velocity);
void sound_friends_off(int slot);
void sound_set_pressure(int owner, float press);
void sound_set_headphones(int plugged);
void toy_start(int kind);
void sound_click(void);
void song_set_source(int kind, int idx);
void song_start(int kind, int idx);
void song_stop(void);
void tune_note_on(int key, int note, float velocity);
void tune_note_off(int key);
void tune_set_source(int kind, int idx);
int tune_start(int kind, int idx);
void tune_stop(void);
void sound_say(int clip);
void sound_preview(int kind, int idx, int note);
int sound_active_voices(void);
int sound_active_toys(void);
float fast_sin_turns(float ph);

#ifdef PLAT_HOST
int sound_expect(const char *what, int *got);
#endif
