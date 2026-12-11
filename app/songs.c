/* Public-domain nursery songs, written as (MIDI note, length in sixteenths) pairs.
   Every note sits on the panel's 27 keys, F3 (53) to G5 (79), so the key lights can teach it. */

typedef struct {
    const char *name;
    uint16_t unit_ms;          /* one sixteenth */
    uint16_t count;
    const uint8_t *notes;      /* note, length, note, length ... */
} Song;

#define C3 48
#define G3 55
#define A3 57
#define B3 59
#define C4 60
#define D4 62
#define E4 64
#define F4 65
#define G4 67
#define A4 69
#define B4 71
#define C5 72
#define D5 74
#define E5 76
#define F5 77

static const uint8_t twinkle_notes[] = {
    C4,4, C4,4, G4,4, G4,4, A4,4, A4,4, G4,8,  F4,4, F4,4, E4,4, E4,4, D4,4, D4,4, C4,8,
    G4,4, G4,4, F4,4, F4,4, E4,4, E4,4, D4,8,  G4,4, G4,4, F4,4, F4,4, E4,4, E4,4, D4,8,
    C4,4, C4,4, G4,4, G4,4, A4,4, A4,4, G4,8,  F4,4, F4,4, E4,4, E4,4, D4,4, D4,4, C4,8,
};
static const uint8_t mary_notes[] = {
    E4,4, D4,4, C4,4, D4,4, E4,4, E4,4, E4,8,  D4,4, D4,4, D4,8,  E4,4, G4,4, G4,8,
    E4,4, D4,4, C4,4, D4,4, E4,4, E4,4, E4,4, E4,4,  D4,4, D4,4, E4,4, D4,4, C4,16,
};
static const uint8_t macdonald_notes[] = {
    C4,4, C4,4, C4,4, G3,4, A3,4, A3,4, G3,8,  E4,4, E4,4, D4,4, D4,4, C4,8, G3,4,
    C4,4, C4,4, C4,4, G3,4, A3,4, A3,4, G3,8,  E4,4, E4,4, D4,4, D4,4, C4,8, G3,2, G3,2,
    C4,4, C4,4, C4,8, G3,2, G3,2, C4,4, C4,4, C4,8,
    C4,2, C4,2, C4,4, C4,2, C4,2, C4,4,  C4,2, C4,2, C4,2, C4,2, C4,4, C4,4,
    C4,4, C4,4, C4,4, G3,4, A3,4, A3,4, G3,8,  E4,4, E4,4, D4,4, D4,4, C4,12,
};
static const uint8_t row_notes[] = {
    C4,6, C4,6, C4,4, D4,2, E4,6, E4,4, D4,2, E4,4, F4,2, G4,12,
    C5,2, C5,2, C5,2, G4,2, G4,2, G4,2, E4,2, E4,2, E4,2, C4,2, C4,2, C4,2,
    G4,4, F4,2, E4,4, D4,2, C4,12,
};
static const uint8_t birthday_notes[] = {
    G3,3, G3,1, A3,4, G3,4, C4,4, B3,8,  G3,3, G3,1, A3,4, G3,4, D4,4, C4,8,
    G3,3, G3,1, G4,4, E4,4, C4,4, B3,4, A3,8,  F4,3, F4,1, E4,4, C4,4, D4,4, C4,12,
};
static const uint8_t bridge_notes[] = {
    G4,6, A4,2, G4,4, F4,4, E4,4, F4,4, G4,8,  D4,4, E4,4, F4,8,  E4,4, F4,4, G4,8,
    G4,6, A4,2, G4,4, F4,4, E4,4, F4,4, G4,8,  D4,8, G4,8, E4,4, C4,12,
};
static const uint8_t jacques_notes[] = {
    C4,4, D4,4, E4,4, C4,4,  C4,4, D4,4, E4,4, C4,4,  E4,4, F4,4, G4,8,  E4,4, F4,4, G4,8,
    G4,2, A4,2, G4,2, F4,2, E4,4, C4,4,  G4,2, A4,2, G4,2, F4,2, E4,4, C4,4,
    C4,4, G3,4, C4,8,  C4,4, G3,4, C4,8,
};
static const uint8_t spider_notes[] = {
    G3,2, C4,4, C4,2, C4,4, D4,2, E4,6, E4,4, E4,2, D4,4, C4,2, D4,4, E4,2, C4,10,
    E4,6, E4,4, F4,2, G4,6, G4,6, F4,4, E4,2, F4,4, G4,2, E4,10,
    C4,6, C4,4, D4,2, E4,6, E4,6, D4,4, C4,2, D4,4, E4,2, C4,6, G3,4,
    G3,2, C4,4, C4,2, C4,4, D4,2, E4,6, E4,4, E4,2, D4,4, C4,2, D4,4, E4,2, C4,10,
};

/* Christmas songs (all public domain) */
static const uint8_t jingle_notes[] = {
    E4,4, E4,4, E4,8,  E4,4, E4,4, E4,8,  E4,4, G4,4, C4,6, D4,2, E4,16,
    F4,4, F4,4, F4,6, F4,2,  F4,4, E4,4, E4,4, E4,2, E4,2,  E4,4, D4,4, D4,4, E4,4, D4,8, G4,8,
    E4,4, E4,4, E4,8,  E4,4, E4,4, E4,8,  E4,4, G4,4, C4,6, D4,2, E4,16,
    F4,4, F4,4, F4,6, F4,2,  F4,4, E4,4, E4,4, E4,2, E4,2,  G4,4, G4,4, F4,4, D4,4, C4,16,
};
static const uint8_t deck_notes[] = {
    G4,6, F4,2, E4,4, D4,4,  C4,4, D4,4, E4,4, C4,4,  D4,2, E4,2, F4,2, D4,2, E4,6, D4,2,  C4,4, B3,4, C4,8,
    G4,6, F4,2, E4,4, D4,4,  C4,4, D4,4, E4,4, C4,4,  D4,2, E4,2, F4,2, D4,2, E4,6, D4,2,  C4,4, B3,4, C4,8,
    D4,6, E4,2, F4,4, D4,4,  E4,6, F4,2, G4,4, D4,4,  E4,2, F4,2, G4,4, A4,2, B4,2, C5,4,  B4,4, A4,4, G4,8,
    G4,6, F4,2, E4,4, D4,4,  C4,4, D4,4, E4,4, C4,4,  A4,2, A4,2, A4,2, A4,2, G4,6, F4,2,  E4,4, D4,4, C4,8,
};
static const uint8_t wish_notes[] = {
    G3,4,  C4,4, C4,2, D4,2, C4,2, B3,2,  A3,4, A3,4, A3,4,  D4,4, D4,2, E4,2, D4,2, C4,2,  B3,4, G3,4, G3,4,
    E4,4, E4,2, F4,2, E4,2, D4,2,  C4,4, A3,4, G3,2, G3,2,  A3,4, D4,4, B3,4,  C4,12,
};
static const uint8_t silent_notes[] = {
    G4,3, A4,1, G4,2, E4,6,  G4,3, A4,1, G4,2, E4,6,  D5,4, D5,2, B4,6,  C5,4, C5,2, G4,6,
    A4,4, A4,2, C5,3, B4,1, A4,2,  G4,3, A4,1, G4,2, E4,6,  A4,4, A4,2, C5,3, B4,1, A4,2,  G4,3, A4,1, G4,2, E4,6,
    D5,4, D5,2, F5,3, D5,1, B4,2,  C5,6, E5,6,  C5,2, G4,2, E4,2, G4,3, F4,1, D4,2,  C4,12,
};

#define SONG(name, ms, notes) {name, ms, sizeof notes / 2u, notes}
static const Song songs[] = {
    SONG("TWINKLE TWINKLE", 135, twinkle_notes),
    SONG("MARY'S LAMB", 125, mary_notes),
    SONG("OLD MACDONALD", 115, macdonald_notes),
    SONG("ROW YOUR BOAT", 105, row_notes),
    SONG("HAPPY BIRTHDAY", 135, birthday_notes),
    SONG("LONDON BRIDGE", 115, bridge_notes),
    SONG("FRERE JACQUES", 125, jacques_notes),
    SONG("ITSY BITSY SPIDER", 105, spider_notes),
    SONG("JINGLE BELLS", 100, jingle_notes),
    SONG("DECK THE HALLS", 110, deck_notes),
    SONG("MERRY CHRISTMAS", 110, wish_notes),
    SONG("SILENT NIGHT", 170, silent_notes),
};
#define SONG_COUNT ((int)(sizeof songs / sizeof songs[0]))
#undef SONG

static int song_note(const Song *s, unsigned i) { return s->notes[2u * (i % s->count)]; }
static unsigned song_len(const Song *s, unsigned i) { return s->notes[2u * (i % s->count) + 1u]; }
