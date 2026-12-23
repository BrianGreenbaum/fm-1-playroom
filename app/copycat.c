/* Copycat (hold REC): Playroom plays a few notes and lights their keys, then it's your turn to copy them.
   Each one you get right makes the next one a note longer. A wrong key only gets a boing and another look. */
enum { CC_OFF, CC_SHOW, CC_TURN, CC_WIN, CC_OOPS };
#define CC_START 2u
#define CC_MAX 8u
#define CC_PADS 5u
#define CC_IDLE_MS 15000u

static int cc_state;
static uint8_t cc_steps[CC_MAX];
static unsigned cc_len, cc_pos;
static uint32_t cc_at, cc_off_at, cc_lit, cc_seed, cc_wait_from;
static int cc_reminded;

/* C D E G A sound sweet in any order; a drum kit has one drum on each of C D E F G. */
static const uint8_t cc_melody_keys[CC_PADS] = {7, 9, 11, 14, 16}, cc_drum_keys[CC_PADS] = {7, 9, 11, 12, 14};

static const uint8_t *copycat_pads(void)
{
    return bank == BANK_DRUMS && items[BANK_DRUMS] != KIT_STEEL ? cc_drum_keys : cc_melody_keys;
}

static uint32_t copycat_pad_mask(void)
{
    const uint8_t *pads = copycat_pads();
    uint32_t mask = 0;
    for (unsigned i = 0; i < CC_PADS; ++i)
        mask |= 1u << pads[i];
    return mask;
}

static void copycat_add(void)
{
    unsigned pad;
    do {
        cc_seed ^= cc_seed << 13;
        cc_seed ^= cc_seed >> 17;
        cc_seed ^= cc_seed << 5;
        pad = (cc_seed >> 8) % CC_PADS;
    } while (cc_len >= 1u && cc_steps[cc_len - 1u] == pad && (cc_len == 1u || cc_steps[cc_len - 2u] == pad));
    cc_steps[cc_len++] = (uint8_t)pad;
}

static void copycat_new(void)
{
    cc_len = 0;
    while (cc_len < CC_START)
        copycat_add();
}

static void copycat_hush(void)
{
    if (!cc_lit)
        return;
    uint32_t lock = plat_lock();
    for (int k = 0; k < NKEYS; ++k)
        if (cc_lit & (1u << k))
            sound_note_off(TUNE_OWNER + k);
    plat_unlock(lock);
    cc_lit = 0;
}

static void copycat_enter(int state, uint32_t at)
{
    cc_state = state;
    cc_pos = 0;
    cc_at = at;
    frame_pending = 1;
}

static void copycat_start(uint32_t now)
{
    cc_seed = now * 2654435761u | 1u;
    copycat_new();
    cc_reminded = 0;
    copycat_enter(CC_SHOW, now + 900u);
    app_say("COPY ME", NULL);
}

static void copycat_stop(void)
{
    copycat_hush();
    cc_state = CC_OFF;
    frame_pending = 1;
}

static void copycat_toy(int kind, uint32_t now)
{
    uint32_t lock = plat_lock();
    toy_start(kind);
    plat_unlock(lock);
    toy_visual(kind, now);
}

/* A panel key went down. Only the five glowing keys count; the rest just play. */
static void copycat_key(unsigned key, uint32_t now)
{
    if (cc_state != CC_TURN)
        return;
    const uint8_t *pads = copycat_pads();
    unsigned pad = 0;
    while (pad < CC_PADS && pads[pad] != key)
        ++pad;
    if (pad == CC_PADS)
        return;
    cc_wait_from = now;
    if (pad != cc_steps[cc_pos]) {
        copycat_toy(TOY_BOING, now);
        copycat_enter(CC_OOPS, now + 1500u);
        app_say("TRY AGAIN", NULL);
        return;
    }
    teach_ok_at = now;
    frame_pending = 1;
    if (++cc_pos < cc_len)
        return;
    cc_reminded = 0;
    if (cc_len == CC_MAX) {
        start_party(now);
        copycat_toy(TOY_TADA, now);
        copycat_new();
        copycat_enter(CC_WIN, now + 3400u);
    } else {
        copycat_toy(TOY_SPARKLE, now);
        copycat_add();
        copycat_enter(CC_WIN, now + 1700u);
    }
    app_say("YOU DID IT", NULL);
}

static void copycat_tick(uint32_t now)
{
    if (cc_state == CC_OFF)
        return;
    if (cc_lit && (int32_t)(now - cc_off_at) >= 0)
        copycat_hush();
    if (cc_state == CC_TURN) {
        if (panel_keys)
            cc_wait_from = now;
        if (!cc_reminded && now - cc_wait_from > CC_IDLE_MS) {   /* forgot it? here it is once more */
            cc_reminded = 1;
            copycat_enter(CC_SHOW, now + 500u);
        }
        return;
    }
    if ((int32_t)(now - cc_at) < 0)
        return;
    if (cc_state != CC_SHOW) {
        copycat_enter(CC_SHOW, now + 300u);
        return;
    }
    copycat_hush();
    if (cc_pos == cc_len) {
        copycat_enter(CC_TURN, now);
        cc_wait_from = now;
        app_say("YOUR TURN", NULL);
        return;
    }
    int kind, idx, key = copycat_pads()[cc_steps[cc_pos++]];
    current_source(&kind, &idx);
    uint32_t lock = plat_lock();
    sound_note_on(TUNE_OWNER + key, kind, idx, 53 + key + 12 * octave, .85f, 0);
    plat_unlock(lock);
    cc_lit = 1u << key;
    uint32_t step = 720u - 30u * cc_len;                          /* longer ones go a little quicker */
    cc_off_at = now + step * 2u / 3u;
    cc_at = now + step;
}

/* The banner: what to do now, and a star for each note of this turn. */
static int copycat_banner(uint32_t now)
{
    if (cc_state == CC_OFF)
        return 0;
    static const char *const words[] = {"", "COPY ME!", "YOUR TURN!", "YOU DID IT!", "TRY AGAIN!"};
    static const uint8_t papers[] = {0, C_PURPLE, C_GRN, C_YELLOW, C_ORANGE};
    Xf screen = xf(0, 0, 1, 1, 0);
    float ok = age_s(teach_ok_at, now);
    int paper = cc_state == CC_TURN && ok < .25f ? C_YELLOW : papers[cc_state];
    rounded(&screen, -10, -12, 260, 66, 14, paper, 1);
    text_center(120, cc_state == CC_SHOW || cc_state == CC_TURN ? 16 : 27, &FONT_M, words[cc_state], paper == C_YELLOW ? C_DARK : C_LIGHT);
    if (cc_state == CC_SHOW || cc_state == CC_TURN)
        for (unsigned i = 0; i < cc_len; ++i) {
            float x = 120.0f + ((float)i - (float)(cc_len - 1u) * .5f) * 20.0f;
            star_shape(&screen, x, 40, 8, 3.8f, 5, 0, i < cc_pos ? C_YELLOW : C_DARK, 0);
        }
    return 58;
}
