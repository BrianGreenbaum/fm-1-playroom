/* My tune: Playroom always remembers the last thing you played, up to 64 notes. Hold SEQ and it plays it back,
   in whatever sound is picked now. A new tune starts after four quiet seconds, and nothing is saved. */
#define TUNE_MAX 64u
#define TUNE_NEW (4u * 44118u)          /* this long without a key, and the next one starts a new tune */
#define TUNE_GAP (5u * 44118u / 2u)     /* a longer pause than this plays back as this long */
#define TUNE_LEAD (2 * 44118 / 5)       /* let the drum roll finish first */

typedef struct { uint32_t at, began, length; uint8_t key, note, velocity; } TuneNote;

static TuneNote tune[TUNE_MAX];
static unsigned tune_count, tune_pos;
static uint32_t tune_clock, tune_heard;
static int32_t tune_time, tune_off[NKEYS];
static int tune_kind, tune_idx;
volatile int tune_playing, tune_done;
volatile uint32_t tune_lit;

static void tune_reset(void)
{
    tune_count = tune_pos = 0;
    tune_clock = tune_heard = 0;
    tune_playing = tune_done = 0;
    tune_lit = 0;
    memset(tune_off, 0, sizeof tune_off);
}

void tune_note_on(int key, int note, float velocity)
{
    if (tune_playing)
        return;
    if (tune_count && tune_clock - tune_heard > TUNE_NEW)
        tune_count = 0;
    tune_heard = tune_clock;
    if (tune_count == TUNE_MAX)
        return;
    uint32_t at = 0;
    if (tune_count) {
        const TuneNote *last = &tune[tune_count - 1u];
        uint32_t gap = tune_clock - last->began;
        at = last->at + (gap > TUNE_GAP ? TUNE_GAP : gap);
    }
    tune[tune_count++] = (TuneNote){.at = at, .began = tune_clock, .key = (uint8_t)key, .note = (uint8_t)note,
                                    .velocity = (uint8_t)(velocity * 127.0f)};
}

void tune_note_off(int key)
{
    if (tune_playing)
        return;
    tune_heard = tune_clock;
    for (unsigned i = tune_count; i > 0; --i)
        if (tune[i - 1u].key == key) {
            if (!tune[i - 1u].length) {
                uint32_t held = tune_clock - tune[i - 1u].began;
                tune[i - 1u].length = held < 1u ? 1u : held > TUNE_GAP ? TUNE_GAP : held;
            }
            return;
        }
}

void tune_set_source(int kind, int idx)
{
    tune_kind = kind;
    tune_idx = idx;
}

/* 0: nothing has been played yet. */
int tune_start(int kind, int idx)
{
    if (!tune_count)
        return 0;
    tune_set_source(kind, idx);
    tune_time = -TUNE_LEAD;
    tune_pos = 0;
    tune_done = 0;
    tune_playing = 1;
    return 1;
}

static void tune_key_off(unsigned key)
{
    tune_off[key] = 0;
    tune_lit &= ~(1u << key);
    sound_note_off(TUNE_OWNER + (int)key);
}

void tune_stop(void)
{
    for (unsigned k = 0; k < NKEYS; ++k)
        if (tune_off[k])
            tune_key_off(k);
    tune_playing = 0;
}

static void tune_tick(unsigned frames)
{
    tune_clock += frames;
    if (!tune_playing)
        return;
    tune_time += (int32_t)frames;
    int ringing = 0;
    for (unsigned k = 0; k < NKEYS; ++k) {
        if (tune_off[k] && tune_time >= tune_off[k])
            tune_key_off(k);
        ringing |= tune_off[k] != 0;
    }
    while (tune_pos < tune_count && tune_time >= (int32_t)tune[tune_pos].at) {
        const TuneNote *n = &tune[tune_pos++];
        uint32_t length = n->length ? n->length : 44118u / 3u;
        if (tune_off[n->key])
            tune_key_off(n->key);
        sound_note_on(TUNE_OWNER + n->key, tune_kind, tune_idx, n->note, (float)n->velocity * (1.0f / 127.0f), 0);
        tune_off[n->key] = tune_time + (int32_t)length;
        tune_lit |= 1u << n->key;
        ringing = 1;
    }
    if (tune_pos >= tune_count && !ringing) {
        tune_playing = 0;
        tune_done = 1;
        toy_start(TOY_TADA);
    }
}
