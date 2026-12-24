/* Playroom: a toy firmware for the M-VAVE FM-1.
   PRESET picks a bank of sounds (Animals, Instruments, Drums, Vehicles, Under the sea, Outer space, Monsters), ALGORITHM picks who plays,
   SELECT picks a song, PLAY plays it in that sound, REC plays along with it (the next key lights up).
   K1-K4 are Weather, Friends, Silly and Echo.
   Every other button is a toy sound. Nothing is ever saved. */
#include <stddef.h>
#include "fastmath.h"
#include "sound.h"

enum { BANK_ANIMALS, BANK_INSTRUMENTS, BANK_DRUMS, BANK_VEHICLES, BANK_SEA, BANK_SPACE, BANK_MONSTERS, BANK_COUNT };
static const char *const bank_names[BANK_COUNT] = {"ANIMALS", "INSTRUMENTS", "DRUMS", "VEHICLES", "UNDER THE SEA", "OUTER SPACE", "MONSTERS"};
static const uint8_t bank_sizes[BANK_COUNT] = {ANIMAL_COUNT, INST_COUNT, KIT_COUNT, VEH_COUNT, SEA_COUNT, SPACE_COUNT, MON_COUNT};

#define NAP_MS 60000u
#define DEEP_NAP_MS 120000u          /* two minutes into a nap: lowest backlight, every light off */
#define MASH_COUNT 6
#define MASH_WINDOW_MS 800u
#define PARTY_MS 2600u

static uint8_t bank, items[BANK_COUNT], song;
static int show_load;            /* the engine's load on screen (both OCT buttons held) */
static unsigned teach_pos;
static int teach_on;                    /* REC: play along with the song SELECT shows */
static int octave, chord_mode;          /* chord_mode: ARP makes every key play a chord */                     /* OCT- and OCT+: -2 .. +2 octaves for the panel keys */
static uint32_t select_at;             /* last SELECT turn: PLAY blinks to say "press me" */
static const char *const octave_names[5] = {"LOW LOW", "LOW", "MIDDLE", "HIGH", "HIGH HIGH"};
static uint32_t panel_buttons, panel_keys;
static uint32_t last_input, wake_at, party_at, nap_at;
static uint32_t mash_times[MASH_COUNT];
static unsigned mash_cursor;
static int sleeping, deep_sleep, was_playing;
static uint32_t fx_at[TOY_KINDS];
#define HOLD_MS 700u
static uint32_t rec_down_at, seq_down_at;      /* REC and SEQ do something else when held; 0 once that has happened */

/* Light runs out along the keys from every note you play. */
#define RIPPLES 4u
#define RIPPLE_MS 34u
static struct { uint32_t at; uint8_t key; } ripples[RIPPLES];
static unsigned ripple_cursor;
static uint32_t previous_lights = UINT32_MAX, previous_keys = UINT32_MAX, previous_mid = UINT32_MAX, previous_dim = UINT32_MAX;

static int wrap(int value, int step, int count) { return ((value + step) % count + count) % count; }

static void current_source(int *kind, int *idx)
{
    int item = items[bank];
    switch (bank) {
    case BANK_ANIMALS: *kind = SRC_ANIMAL; *idx = item; break;
    case BANK_INSTRUMENTS: *kind = SRC_INST; *idx = item; break;
    case BANK_DRUMS: *kind = SRC_DRUM; *idx = item; break;
    case BANK_SEA: *kind = SRC_SEA; *idx = item; break;
    case BANK_SPACE: *kind = SRC_SPACE; *idx = item; break;
    case BANK_MONSTERS: *kind = SRC_MONSTER; *idx = item; break;
    default: *kind = SRC_VEHICLE; *idx = item; break;
    }
}

void app_say(const char *a, const char *b);
static void toy_visual(int kind, uint32_t now);
static void start_party(uint32_t now);

#include "display.c"

static const char *item_name(void)
{
    int kind, idx;
    current_source(&kind, &idx);
    return kind == SRC_ANIMAL ? animal_names[idx] : kind == SRC_INST ? instrument_names[idx] :
           kind == SRC_VEHICLE ? vehicle_names[idx] : kind == SRC_SEA ? sea_names[idx] :
           kind == SRC_SPACE ? space_names[idx] :
           kind == SRC_MONSTER ? monster_names[idx] : kit_names[idx];
}


void app_init(void)
{
    bank = BANK_ANIMALS;
    memset(items, 0, sizeof items);
    song = 0;
    teach_pos = 0;
    teach_on = 0;
    octave = 0;
    chord_mode = 0;
    select_at = 0;
    knob_size = 50;
    knob_friends = 0;
    knob_silly = 0;
    knob_night = 10;
    knob_echo = 0;
    panel_buttons = panel_keys = 0;
    sleeping = was_playing = 0;
    mash_cursor = 0;
    memset(mash_times, 0, sizeof mash_times);
    memset(fx_at, 0, sizeof fx_at);
    party_at = wake_at = nap_at = 0;
    rec_down_at = seq_down_at = 0;
    memset(ripples, 0, sizeof ripples);
    ripple_cursor = 0;
    cc_state = CC_OFF;
    cc_lit = 0;
    sound_reset();
    plat_cpu2_set(1);
}

void app_say(const char *a, const char *b)
{
    ann_say(a, b, 0);
}

static void toy_visual(int kind, uint32_t now)
{
    fx_at[kind] = now ? now : 1u;
    frame_pending = 1;
}

static void wake_up(uint32_t now)
{
    last_input = now;
    if (!sleeping)
        return;
    sleeping = 0;
    deep_sleep = 0;
    wake_at = now;
    plat_backlight(PLAT_BACKLIGHT_FULL);
    uint32_t lock = plat_lock();
    toy_start(TOY_WAKE);
    plat_unlock(lock);
    frame_pending = 1;
}

/* The song, My tune and Copycat take turns: starting one stops the others. */
static void stop_shows(void)
{
    copycat_stop();
    uint32_t lock = plat_lock();
    if (song_playing)
        song_stop();
    if (tune_playing)
        tune_stop();
    plat_unlock(lock);
    was_playing = 0;
}

static void fall_asleep(uint32_t now)
{
    stop_shows();
    sleeping = 1;
    nap_at = now;   /* the nap is silent: Zz on screen only */
    plat_backlight(8);
    frame_pending = 1;
}

static void start_party(uint32_t now)
{
    party_at = now ? now : 1u;
    uint32_t lock = plat_lock();
    toy_start(TOY_PARTY);
    plat_unlock(lock);
    frame_pending = 1;
}

static void preview_item(void)
{
    int kind, idx;
    current_source(&kind, &idx);
    uint32_t lock = plat_lock();
    if (song_playing) {               /* the song itself shows off the new sound */
        plat_unlock(lock);
        return;
    }
    sound_preview(kind, idx, kind == SRC_DRUM && idx != KIT_STEEL ? 60 : 65 + 12 * octave);
    plat_unlock(lock);
}

/* the friendly voice says the picked sound (or song) */
static void say_name(int clip)
{
    uint32_t lock = plat_lock();
    sound_say(clip);
    plat_unlock(lock);
}

static int item_clip(void)
{
    static const uint8_t first[BANK_COUNT] = {VOICE_ANIMALS, VOICE_INSTRUMENTS, VOICE_DRUMS, VOICE_VEHICLES, VOICE_SEA, VOICE_SPACE, VOICE_MONSTERS};
    return first[bank] + items[bank];
}

static void key_down(unsigned key, unsigned velocity, uint32_t now)
{
    int kind, idx, note = 53 + (int)key;
    current_source(&kind, &idx);
    float v = .45f + .55f * (float)velocity / 127.0f;
    uint32_t lock = plat_lock();
    sound_note_on((int)key, kind, idx, note + 12 * octave, v * friends_norm(), 0);
    sound_friends_on((int)key, kind, idx, note + 12 * octave, v);
    if (chord_mode && kind != SRC_DRUM) {
        /* a chord that always fits the C major keys: the 3rd and 5th up the white-key scale; black keys get a major chord */
        static const int8_t scale[7] = {0, 2, 4, 5, 7, 9, 11};
        int pc = note % 12, third = 4, fifth = 7;
        for (int i = 0; i < 7; ++i)
            if (scale[i] == pc) {
                third = (scale[(i + 2) % 7] - pc + 12) % 12;
                fifth = (scale[(i + 4) % 7] - pc + 12) % 12;
            }
        sound_note_on(CHORD_OWNER + (int)key, kind, idx, note + 12 * octave + third, v * .7f * friends_norm(), 0);
        sound_note_on(CHORD_OWNER + 30 + (int)key, kind, idx, note + 12 * octave + fifth, v * .7f * friends_norm(), 0);
    }
    if (cc_state == CC_OFF)
        tune_note_on((int)key, note + 12 * octave, v);
    int playing = song_playing;
    plat_unlock(lock);
    hit_key(key, now);
    ripples[ripple_cursor++ % RIPPLES].at = now ? now : 1u;
    ripples[(ripple_cursor - 1u) % RIPPLES].key = (uint8_t)key;
    copycat_key(key, now);
    song_card_at = 0;                 /* playing brings you back to your sound */
    if (teach_on && !playing) {
        const Song *s = &songs[song];
        if (note == song_note(s, teach_pos)) {
            ++teach_pos;
            teach_ok_at = now;
            if (teach_pos >= s->count) {
                teach_pos = 0;
                start_party(now);
                lock = plat_lock();
                toy_start(TOY_TADA);
                plat_unlock(lock);
            }
        }
    }
    mash_times[mash_cursor++ % MASH_COUNT] = now ? now : 1u;
    unsigned recent = 0;
    for (unsigned i = 0; i < MASH_COUNT; ++i)
        recent += mash_times[i] && now - mash_times[i] < MASH_WINDOW_MS;
    if (cc_state == CC_OFF && recent >= MASH_COUNT && now - party_at > PARTY_MS) {
        start_party(now);
        memset(mash_times, 0, sizeof mash_times);
    }
}

static void press_toy(unsigned button, uint32_t now)
{
    static const uint8_t toy_of[NB] = {
        [B_FX] = TOY_BOING, [B_SEL] = TOY_POP, [B_ENV] = TOY_WHOOSH, [B_LFO] = TOY_SIREN, [B_EDIT] = TOY_HONK,
        [B_GLO] = TOY_PARTY, [B_HOME] = TOY_YAWN, [B_SAVE] = TOY_TADA, [B_ARP] = TOY_SPARKLE, [B_SEQ] = TOY_DRUMROLL,
        [B_REC] = TOY_ZAP, [B_OCTDN] = TOY_SLIDE_DOWN, [B_OCTUP] = TOY_SLIDE_UP,
    };
    int kind = toy_of[button];
    if (button == B_HOME) {
        if (!sleeping)
            fall_asleep(now);
        return;
    }
    wake_up(now);
    if (kind == TOY_PARTY) {
        start_party(now);
        return;
    }
    uint32_t lock = plat_lock();
    toy_start(kind);
    plat_unlock(lock);
    toy_visual(kind, now);
}

static void shift_octave(int step, uint32_t now)
{
    wake_up(now);
    octave = clamp(octave + step, -2, 2);
    show_card(octave_names[octave + 2], CARD_ITEM, now);
    app_say(octave_names[octave + 2], NULL);
    preview_item();
}

static void toggle_song(uint32_t now)
{
    int kind, idx;
    current_source(&kind, &idx);
    uint32_t lock = plat_lock();
    if (song_playing) {
        song_stop();
    } else {
        song_index = song;            /* always start the song SELECT shows */
        song_start(kind, idx);
    }
    int playing = song_playing;
    plat_unlock(lock);
    if (playing) {
        teach_pos = 0;
        app_say(songs[song].name, NULL);
    }
    frame_pending = 1;
}

/* a playing song carries on in whatever sound is picked now */
static void follow_sound(void)
{
    int kind, idx;
    current_source(&kind, &idx);
    uint32_t lock = plat_lock();
    if (song_playing)
        song_set_source(kind, idx);
    tune_set_source(kind, idx);
    plat_unlock(lock);
}

static void turn_knob(volatile uint8_t *value, int steps, const char *label, uint32_t now)
{
    *value = (uint8_t)clamp((int)*value + steps * 4, 0, 100);
    show_meter(label, *value, now);
}

static void update_lights(uint32_t now, uint32_t buttons, uint32_t keys)
{
    uint32_t all_keys = (1u << NKEYS) - 1u;
    uint32_t lit = keys, mid = 0, dim = all_keys;
    int glow = 1;
    uint32_t lock = plat_lock();
    int playing = song_playing;
    unsigned pos = song_pos, index = song_index;
    uint32_t replay = tune_playing ? tune_lit : 0;
    plat_unlock(lock);
    if (sleeping) {
        unsigned at = (now / 160u) % (2u * NKEYS - 2u);
        unsigned k = at < NKEYS ? at : 2u * NKEYS - 2u - at;
        mid = 1u << k;
        dim = 0;
    } else if (now - party_at < PARTY_MS) {
        uint32_t seed = (now / 80u) * 2654435761u;
        for (unsigned i = 0; i < NKEYS; ++i) {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            if (seed & 1u) lit |= 1u << i;
        }
    } else if (cc_state != CC_OFF) {
        lit |= cc_lit;
        mid = cc_state == CC_TURN ? copycat_pad_mask() : 0;   /* only the keys that count glow */
        dim = 0;
    } else if (replay) {
        lit |= replay;
    } else if (playing) {
        const Song *s = &songs[index];
        int now_key = song_note(s, pos) - 53, next_key = song_note(s, pos + 1u) - 53;
        if (now_key >= 0 && now_key < NKEYS) lit |= 1u << now_key;
        if (next_key >= 0 && next_key < NKEYS && next_key != now_key) mid |= 1u << next_key;
    } else if (teach_on) {
        int target = song_note(&songs[song], teach_pos) - 53;
        if (target >= 0 && target < NKEYS)
            lit |= 1u << target;          /* steady and full: Brian preferred solid to blinking */
        dim = 0;
        glow = 0;
    } else if (bank == BANK_DRUMS && items[BANK_DRUMS] != KIT_STEEL) {
        mid |= DRUM_KEYS;                 /* only the drum keys glow; the rest are dark and silent */
        dim = 0;
    } else {
        for (unsigned i = 0; i < RIPPLES; ++i) {
            unsigned reach = (now - ripples[i].at) / RIPPLE_MS;
            if (!ripples[i].at || reach < 1u || reach > 8u)
                continue;
            uint32_t ring = (1u << ripples[i].key) << reach | (1u << ripples[i].key) >> reach;
            if (reach <= 4u)
                lit |= ring & all_keys;
            else
                mid |= ring & all_keys;
        }
    }
    uint32_t toys_lit = buttons & ~(1u << B_PLAY);
    if (octave < 0) toys_lit |= 1u << B_OCTDN;      /* a lit OCT button says the keys are shifted */
    if (octave > 0) toys_lit |= 1u << B_OCTUP;
    if (chord_mode) toys_lit |= 1u << B_ARP;        /* a lit ARP says chords are on */
    if (teach_on || cc_state != CC_OFF) toys_lit |= 1u << B_REC;          /* a lit REC says you're playing along */
    uint32_t button_dim = (((1u << NB) - 1u) & ~(1u << B_PLAY)) | LED_PLAY_GREEN;
    if (sleeping)
        button_dim = 0;
    if (playing)
        toys_lit |= LED_PLAY_GREEN;
    else if (select_at && now - select_at < 6000u && ((now / 250u) & 1u) == 0)
        toys_lit |= LED_PLAY_GREEN;           /* a song was just picked: PLAY blinks green until pressed */
    if (deep_sleep) {
        toys_lit = lit = mid = dim = 0;
        button_dim = 0;
        glow = 0;
    }
    if (toys_lit != previous_lights || lit != previous_keys || mid != previous_mid || dim != previous_dim) {
        plat_lights(toys_lit, lit, button_dim, dim, glow);
        plat_lights_mid(0, mid & ~lit);
        previous_lights = toys_lit;
        previous_keys = lit;
        previous_mid = mid;
        previous_dim = dim;
    }
}

/* a grown-up's check on the sound engine: hold both OCT buttons for two seconds to show (or hide) its load */
static uint32_t both_oct_at;

static void load_check(uint32_t buttons, uint32_t now)
{
    uint32_t both = (1u << B_OCTDN) | (1u << B_OCTUP);
    if ((buttons & both) != both) {
        both_oct_at = 0;
        return;
    }
    if (!both_oct_at) {
        both_oct_at = now ? now : 1u;
    } else if (now - both_oct_at > 2000u && both_oct_at != 1u) {
        show_load = !show_load;
        both_oct_at = 1u;             /* once per hold */
        frame_pending = 1;
    }
}

static void toggle_play_along(uint32_t now)
{
    if (cc_state != CC_OFF) {
        copycat_stop();
        show_card("BYE BYE!", CARD_ITEM, now);
        return;
    }
    teach_on = !teach_on;
    teach_pos = 0;
    select_at = 0;
    song_card_at = 0;
    show_card(teach_on ? "PLAY ALONG" : "PLAY ALONG OFF", CARD_ITEM, now);
    app_say(teach_on ? "PLAY ALONG" : "PLAY ALONG OFF", songs[song].name);
    frame_pending = 1;
}

static void start_copycat(uint32_t now)
{
    wake_up(now);
    stop_shows();
    teach_on = 0;
    select_at = song_card_at = 0;
    copycat_start(now);
}

static void play_my_tune(uint32_t now)
{
    int kind, idx;
    current_source(&kind, &idx);
    wake_up(now);
    stop_shows();
    uint32_t lock = plat_lock();
    int playing = tune_start(kind, idx);
    plat_unlock(lock);
    select_at = song_card_at = 0;
    const char *words = playing ? "MY TUNE!" : "PLAY A TUNE!";
    show_card(words, CARD_ITEM, now);
    app_say(words, NULL);
}

static void panel_input(void)
{
    touch_poll();
    uint32_t now = plat_ms();
    uint32_t buttons = plat_buttons();
    load_check(buttons, now);
    uint32_t pressed = buttons & ~panel_buttons;
    uint32_t keys = touch_keys();
    uint32_t changed = keys ^ panel_keys;
    int preset = plat_enc(EN_PRESET), algo = plat_enc(EN_ALGO), select = plat_enc(EN_SELECT);
    int knob[4];
    for (unsigned i = 0; i < 4; ++i)
        knob[i] = plat_enc(EN_K1 + i);
    int turned = preset || algo || select || knob[0] || knob[1] || knob[2] || knob[3];

    if (turned) {
        wake_up(now);
        uint32_t lock = plat_lock();
        sound_click();
        plat_unlock(lock);
    }
    if (preset) {
        bank = (uint8_t)wrap(bank, preset, BANK_COUNT);
        follow_sound();
        song_card_at = 0;
        show_card(bank_names[bank], CARD_BANK, now);
        app_say(bank_names[bank], item_name());
        say_name(item_clip());
        character_changed(now);
    }
    if (algo) {
        items[bank] = (uint8_t)wrap(items[bank], algo, bank_sizes[bank]);
        follow_sound();
        song_card_at = 0;
        show_card(item_name(), CARD_ITEM, now);
        app_say(item_name(), NULL);
        say_name(item_clip());
        character_changed(now);
        preview_item();
    }
    if (select) {
        song = (uint8_t)wrap(song, select, SONG_COUNT);
        select_at = now ? now : 1u;
        song_card_at = select_at;     /* the song card stays while you turn, then hides itself */
        teach_pos = 0;
        frame_pending = 1;
        app_say(songs[song].name, NULL);
        say_name(VOICE_SONGS + song);
        uint32_t lock = plat_lock();
        int playing = song_playing;
        plat_unlock(lock);
        if (playing) {
            toggle_song(now);
            toggle_song(now);
        }
    }
    /* K1 weather, K2 friends, K3 silly, K4 echo (Brian's order) */
    if (knob[0]) {
        /* five weathers, one per click: no in-between stops */
        static const char *const weather_names[5] = {"SUNNY", "RAINY", "SNOWY", "SUNSET", "NIGHT"};
        int zone = clamp(((int)knob_night - 10 + 10) / 20 + (knob[0] > 0 ? 1 : -1), 0, 4);
        knob_night = (uint8_t)(10 + zone * 20);
        static const char *const space_weather[5] = {"SUNNY", "METEORS", "STARDUST", "SUNSET", "NIGHT"};
        static const char *const sea_weather[5] = {"SUNBEAMS", "BUBBLES", "SPARKLES", "SUNSET", "DEEP SEA"};
        show_meter(bank == BANK_SPACE ? space_weather[zone] : bank == BANK_SEA ? sea_weather[zone] : weather_names[zone], knob_night, now);
    }
    if (knob[1]) {
        /* friends, one per click, up to four */
        static const char *const friend_names[5] = {"NO FRIENDS", "1 FRIEND", "2 FRIENDS", "3 FRIENDS", "4 FRIENDS"};
        knob_friends = (uint8_t)clamp((int)knob_friends + (knob[1] > 0 ? 1 : -1), 0, 4);
        show_meter(friend_names[knob_friends], knob_friends * 25u, now);
        frame_pending = 1;
    }
    if (knob[2]) turn_knob(&knob_silly, knob[2], "SILLY", now);
    if (knob[3]) turn_knob(&knob_echo, knob[3], "ECHO", now);

    for (unsigned i = 0; i < NB; ++i) {
        if (!(pressed & (1u << i)))
            continue;
        if (i == B_PLAY) {
            wake_up(now);
            uint32_t lock = plat_lock();
            song_index = song;
            plat_unlock(lock);
            select_at = 0;
            song_card_at = 0;
            if (cc_state != CC_OFF || tune_playing)
                stop_shows();         /* PLAY always stops what is going */
            else
                toggle_song(now);
        } else if (i == B_REC) {
            wake_up(now);
            rec_down_at = now ? now : 1u;
        } else if (i == B_SEQ && tune_playing) {
            wake_up(now);
            stop_shows();
        } else if (i == B_OCTDN || i == B_OCTUP) {
            shift_octave(i == B_OCTUP ? 1 : -1, now);
        } else if (i == B_ARP) {
            wake_up(now);
            chord_mode = !chord_mode;
            show_card(chord_mode ? "CHORDS ON" : "CHORDS OFF", CARD_ITEM, now);
            app_say(chord_mode ? "CHORDS ON" : "CHORDS OFF", NULL);
            frame_pending = 1;
        } else {
            press_toy(i, now);
            if (i == B_SEQ)
                seq_down_at = now ? now : 1u;
        }
    }
    /* A tap on REC plays along and a hold starts Copycat; SEQ's drum roll, held, leads into My tune. */
    if (rec_down_at && !(buttons & (1u << B_REC))) {
        rec_down_at = 0;
        toggle_play_along(now);
    } else if (rec_down_at && now - rec_down_at >= HOLD_MS) {
        rec_down_at = 0;
        start_copycat(now);
    }
    if (!(buttons & (1u << B_SEQ))) {
        seq_down_at = 0;
    } else if (seq_down_at && now - seq_down_at >= HOLD_MS) {
        seq_down_at = 0;
        play_my_tune(now);
    }
    copycat_tick(now);

    for (unsigned i = 0; changed && i < NKEYS; ++i) {
        uint32_t bit = 1u << i;
        if (!(changed & bit))
            continue;
        changed &= ~bit;
        if (keys & bit) {
            wake_up(now);
            unsigned velocity = touch_vel(i);
            key_down(i, velocity ? velocity : 90u, now);
        } else {
            uint32_t lock = plat_lock();
            sound_note_off((int)i);
            tune_note_off((int)i);
            sound_friends_off((int)i);
            sound_note_off(CHORD_OWNER + (int)i);
            sound_note_off(CHORD_OWNER + 30 + (int)i);
            plat_unlock(lock);
        }
    }

    uint32_t lock = plat_lock();
    int playing = song_playing, replaying = tune_playing, replayed = tune_done;
    tune_done = 0;
    plat_unlock(lock);
    if (replayed)
        toy_visual(TOY_TADA, now);
    if (was_playing && !playing && !sleeping)
        start_party(now);
    was_playing = playing;
    if (playing || replaying || keys)
        last_input = now;
    if (!sleeping && now - last_input > NAP_MS)
        fall_asleep(now);
    if (sleeping && !deep_sleep && now - nap_at > DEEP_NAP_MS) {
        deep_sleep = 1;               /* the FM-1 has no screen-off: dim it as far as it goes */
        plat_backlight(PLAT_BACKLIGHT_MIN);
        frame_pending = 1;
    }

    /* Headphone stereo & expressive key pressure (aftertouch). */
    int hp = plat_headphones();
    sound_set_headphones(hp == 1);
    uint8_t max_press = 0;
    if (keys) {
        uint32_t plock = plat_lock();
        for (unsigned i = 0; i < NKEYS; ++i) {
            if (!(keys & (1u << i)))
                continue;
            uint8_t pr = touch_down(i) ? touch_pressure(i) : 0;
            if (pr > max_press)
                max_press = pr;
            float pf = (float)pr * (1.0f / 127.0f);
            sound_set_pressure((int)i, pf);
            if (chord_mode) {
                sound_set_pressure(CHORD_OWNER + (int)i, pf);
                sound_set_pressure(CHORD_OWNER + 30 + (int)i, pf);
            }
            for (int f = 1; f <= (int)knob_friends && f <= 4; ++f)
                sound_set_pressure(FRIEND_OWNER + 32 * f + (int)i, pf);
        }
        plat_unlock(plock);
    }
    active_pressure = max_press;      /* the next stop-motion picture shows it: a finger always wavers, and must not redraw the screen */

    update_lights(now, buttons, keys);
    panel_buttons = buttons;
    panel_keys = keys;
}

void app_input_only(void)
{
    panel_input();
}

void app_ui_init(void)
{
    touch_on(1);
    plat_backlight(PLAT_BACKLIGHT_FULL);
    last_input = plat_ms();
    display_reset();
    show_card(bank_names[bank], CARD_BANK, plat_ms());
    app_say("PLAYROOM", bank_names[bank]);
}

void app_frame(void)
{
    panel_input();
    display_frame();
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t now = plat_ms();
    if (!strcmp(what, "canvas_cuts")) *got = (int)cv_cuts;
    else if (!strcmp(what, "bank")) *got = bank;
    else if (!strcmp(what, "item")) *got = items[bank];
    else if (!strcmp(what, "song")) *got = song;
    else if (!strcmp(what, "playing")) *got = song_playing;
    else if (!strcmp(what, "playing_song")) *got = (int)song_index;
    else if (!strcmp(what, "teach")) *got = (int)teach_pos;
    else if (!strcmp(what, "teach_on")) *got = teach_on;
    else if (!strcmp(what, "song_card")) *got = song_card_at && now - song_card_at < SONG_CARD_MS;
    else if (!strcmp(what, "octave")) *got = octave;
    else if (!strcmp(what, "copycat")) *got = cc_state;
    else if (!strcmp(what, "copy_len")) *got = (int)cc_len;
    else if (!strcmp(what, "copy_rig")) {           /* tests: the game asks for C D E G A C D E */
        for (unsigned i = 0; i < CC_MAX; ++i)
            cc_steps[i] = (uint8_t)(i % CC_PADS);
        *got = 0;
    }
    else if (!strcmp(what, "tune")) *got = tune_playing;
    else if (!strcmp(what, "visitor")) *got = visiting(now);
    else if (!strcmp(what, "lit_keys")) *got = __builtin_popcount(previous_keys);
    else if (!strcmp(what, "chords")) *got = chord_mode;
    else if (!strcmp(what, "sleeping")) *got = sleeping + deep_sleep;
    else if (!strcmp(what, "party")) *got = party_at && now - party_at < PARTY_MS;
    else if (!strcmp(what, "friends")) *got = knob_friends;
    else if (!strcmp(what, "silly")) *got = knob_silly;
    else if (!strcmp(what, "night")) *got = knob_night;
    else if (!strcmp(what, "echo")) *got = knob_echo;
    else if (!strcmp(what, "toys")) *got = sound_active_toys();
    else if (!strcmp(what, "voices")) *got = sound_active_voices();
    else if (!strcmp(what, "notes")) *got = (int)note_serial;
    else if (!strcmp(what, "saying")) *got = say_clip;
    else if (!strcmp(what, "show_load")) *got = show_load;
    else if (!strcmp(what, "say_soft")) *got = say_soft;
    else if (!strcmp(what, "pressure")) *got = active_pressure;
    else if (!strcmp(what, "redraws")) { *got = (int)redraws; redraws = 0; }
    else return sound_expect(what, got);
    return 1;
}
#endif
