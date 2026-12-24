/* The screen: a paper stage redrawn as stop-motion at 8 frames a second, and at once on every hit. */

#define STRIP_H 12
#define STEP_MS 125u

enum { CARD_BANK, CARD_ITEM, CARD_SONG };

#include "paper.c"
#include "characters.c"
#include "objects.c"
#include "vehicles.c"
#include "sea.c"
#include "space.c"
#include "monsters.c"

static PLAT_POOL uint16_t previous_image[SCREEN_W * SCREEN_H];
static PLAT_POOL uint16_t transfer_strip[SCREEN_W * STRIP_H];
static int have_previous, frame_pending;
static uint32_t step_from, last_step = UINT32_MAX, shown_serial;   /* step_from: the last hit, where the 8 a second count from */
static uint32_t hit_at, key_at[NKEYS], slot_at[5], teach_ok_at, swap_at;
static uint8_t hit_key_index, hit_slot, hit_black, hit_move;
static uint32_t hit_count;
static const char *card_text;
static uint8_t card_kind;
static uint32_t card_at;
static uint32_t song_card_at;           /* SELECT turned: the song card shows, then hides itself */
#define SONG_CARD_MS 3000u
static const char *meter_label;
static uint8_t meter_value;
static uint32_t meter_at;

typedef struct { uint32_t at; uint8_t key; } Bubble;
static Bubble bubbles[10];
static unsigned bubble_cursor;


static void show_card(const char *text, int kind, uint32_t now)
{
    card_text = text;
    card_kind = (uint8_t)kind;
    card_at = now ? now : 1u;
    frame_pending = 1;
}

static void show_meter(const char *label, unsigned value, uint32_t now)
{
    meter_label = label;
    meter_value = (uint8_t)value;
    meter_at = now ? now : 1u;
    frame_pending = 1;
}

static void hit_key(unsigned key, uint32_t now)
{
    (void)key;
    (void)now;
    frame_pending = 1;
}

static void character_changed(uint32_t now)
{
    swap_at = now ? now : 1u;
    hit_at = 0;
    frame_pending = 1;
}

static float wrapf(float x, float m) { return x - fm_floorf(x / m) * m; }
static float age_s(uint32_t at, uint32_t now) { return at ? (float)(now - at) * .001f : 99.0f; }

static struct { const char *word; uint32_t at; uint8_t paper, ink; } top;

/* One word at a time at the top of the screen: the newest wins. */
static void offer_top(const char *word, uint32_t at, float seconds, int paper, int inkc, uint32_t now)
{
    if (!at || age_s(at, now) >= seconds)
        return;
    if (!top.word || at >= top.at) {
        top.word = word;
        top.at = at;
        top.paper = (uint8_t)paper;
        top.ink = (uint8_t)inkc;
    }
}

static int item_card_up(uint32_t now) { return card_text && card_kind == CARD_ITEM && age_s(card_at, now) < 1.2f; }

static float bounce_lift(float a) { return a >= 0 && a < .42f ? fm_sin_turns(a / .42f * .5f) * 18.0f : 0; }

static float bounce_squash(float a)
{
    if (a < 0 || a > .52f) return 0;
    if (a < .07f) return .18f;
    if (a < .36f) return -.07f;
    if (a < .42f) return 0;
    return .14f * (1.0f - (a - .42f) / .1f);
}

#include "copycat.c"
#include "visitors.c"

/* ---- the stage behind the cast ---- */

static void sky(uint32_t now, int songs_stage)
{
    Xf screen = xf(0, 0, 1, 1, 0);
    paper_still = 1;
    if (night_mode) {
        unsigned stars = songs_stage ? 12u : 4u + (unsigned)(wx_w[WX_NIGHT] * 8.0f);
        for (unsigned i = 0; i < stars; ++i) {
            uint32_t h = i * 2654435761u;
            float x = 12.0f + (float)(h % 216u), y = 10.0f + (float)((h >> 8) % (songs_stage ? 140u : 90u));
            if (((now / 400u) + i) % 5u)
                star_shape(&screen, x, y, 4, 1.6f, 4, 0, C_LIGHT, 0);
        }
        if (!songs_stage) {
            circle(&screen, 198, 40, 17, C_YELLOW, 0);
            circle(&screen, 207, 34, 15, C_BG, 0);
        }
    } else {
        /* the sun rides high when it is sunny and sinks low and orange at sunset; rain and snow hide it */
        if (wx_w[WX_SUN] > .5f)
            circle(&screen, 190, 42, 18, C_YELLOW, 1);
        else if (wx_w[WX_SUNSET] > .5f)
            circle(&screen, 194, 150, 26, C_ORANGE, 0);
        float cx = (float)((now / 250u) % 320u) - 40.0f;
        paper_still = 0;
        int grey = wx_w[WX_RAIN] > .5f, snow = wx_w[WX_SNOW] > .5f;
        unsigned clouds = grey ? 3u : snow ? 2u : 1u;
        for (unsigned i = 0; i < clouds; ++i) {
            float x = cx + (float)i * 100.0f, y = grey ? 30.0f + (float)(i & 1u) * 10.0f : 52.0f;
            if (x > 280.0f) x -= 320.0f;
            float k = grey ? 1.5f : 1.0f;
            ellipse(&screen, x, y, 20 * k, 9 * k, grey ? C_GREY : C_LIGHT, 0);
            ellipse(&screen, x + 14 * k, y - 6 * k, 13 * k, 9 * k, grey ? C_DGREY : C_LIGHT, 0);
        }
        paper_still = 1;
    }
}

static void ground(int style)
{
    Xf screen = xf(0, 0, 1, 1, 0);
    paper_still = 1;
    if (style == 0) {
        float hill[] = {0, 190, 60, 178, 120, 174, 180, 178, 240, 188, 244, 244, -4, 244};
        poly(&screen, hill, 7, C_GR, 0);
        if (wx_w[WX_RAIN] > .5f)                    /* puddles */
            for (unsigned i = 0; i < 3; ++i)
                ellipse(&screen, 34.0f + (float)i * 86.0f, 218.0f + (float)(i & 1u) * 10.0f, 20, 4, C_BLUE, 0);
        else if (wx_w[WX_SNOW] < .5f)               /* flowers, buried in the snow */
            for (unsigned i = 0; i < 6; ++i)
                circle(&screen, 18.0f + (float)i * 42.0f, 214.0f + (float)(i & 1u) * 12.0f, 3, i & 1u ? C_PINK : C_YELLOW, 0);
    } else {
        rounded(&screen, -4, 200, 248, 48, 0, style == 1 ? C_WOOD : C_GR, 0);
        stroke(&screen, 0, 200, 240, 200, 3, C_SH);
    }
}

/* ---- the screen-wide toy effects ---- */

static void effects(uint32_t now, float t)
{
    Xf screen = xf(0, 0, 1, 1, 0);
    paper_still = 0;
    float pa = age_s(party_at, now);
    if (pa < 2.6f) {
        static const uint8_t colors[6] = {C_PINK, C_ORANGE, C_YELLOW, C_BLUE, C_RED, C_GREEN};
        for (unsigned i = 0; i < 40; ++i) {
            float r1 = jitter(i * 977u) + .5f, r2 = jitter(i * 3571u) + .5f;
            float y = -10.0f + pa * (110.0f + 120.0f * r2) - r1 * 120.0f;
            if (y < -8.0f || y > 240.0f) continue;
            float x = r1 * 240.0f + fm_sin_turns(pa * .5f + (float)i * .1f) * 10.0f;
            Xf c = xf(x, y, 1, 1, pa * 6.0f + (float)i);
            rounded(&c, -5, -3, 10, 6, 1, colors[i % 6u], 0);
        }
        if (pa < 1.6f)
            offer_top("PARTY!", party_at, 1.6f, C_YELLOW, C_DARK, now);
    }
    /* Weather in front of everyone: rain streaks and drifting snowflakes; in space, a meteor shower and star dust */
    if (bank == BANK_SPACE && wx_w[WX_RAIN] > .1f) {
        unsigned n = (unsigned)(7.0f * wx_w[WX_RAIN]);
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2654435761u;
            float u = wrapf((float)now * (.0007f + (float)(h & 3u) * .0002f) + (float)(h >> 8 & 255u) * (1.0f / 256.0f), 1.0f);
            float x = 260.0f - u * 300.0f + (float)(h % 120u), y = -20.0f + u * 200.0f + (float)(h >> 16 & 63u);
            stroke(&screen, x, y, x + 22.0f, y - 14.0f, 3, (i & 1u) ? C_ORANGE : C_PINK);
            star_shape(&screen, x, y, 6, 2.5f, 4, u, C_YELLOW, 0);
        }
    } else if (bank == BANK_SPACE && wx_w[WX_SNOW] > .1f) {
        unsigned n = (unsigned)(24.0f * wx_w[WX_SNOW]);
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2246822519u;
            float x = wrapf((float)(h % 240u) + (float)now * (.004f + (float)(h & 3u) * .002f), 240.0f);
            float y = 10.0f + (float)(h >> 8 & 127u) * 1.5f + fm_sin_turns(t * .2f + (float)i * .13f) * 6.0f;
            float r = 2.0f + 2.0f * (.5f + .5f * fm_sin_turns(t * 1.5f + (float)i * .37f));
            star_shape(&screen, x, y, r, r * .4f, 4, 0, (i % 3u) ? C_LIGHT : C_PINK, 0);
        }
    } else if (bank == BANK_SEA && wx_w[WX_RAIN] > .1f) {           /* under the sea, rain is a stream of bubbles */
        unsigned n = (unsigned)(26.0f * wx_w[WX_RAIN]);
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2654435761u;
            float y = 240.0f - wrapf((float)(h >> 8 & 255u) + (float)now * (.05f + (float)(h & 3u) * .015f), 250.0f);
            float x = (float)(h % 240u) + fm_sin_turns(t * .6f + (float)i * .23f) * 6.0f;
            float r = 4.0f + (float)(h >> 4 & 3u) * 1.6f;
            circle(&screen, x, y, r, C_LIGHT, 0);
            circle(&screen, x, y, r - 1.6f, C_SEAL, 0);
            circle(&screen, x - r * .35f, y - r * .35f, r * .25f + .6f, C_LIGHT, 0);
        }
    } else if (bank == BANK_SEA && wx_w[WX_SNOW] > .1f) {           /* and snow is a glittery drift of sparkles */
        unsigned n = (unsigned)(26.0f * wx_w[WX_SNOW]);
        static const uint8_t glints[4] = {C_LIGHT, C_YELLOW, C_LIGHT, C_PINK};
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2246822519u;
            float x = wrapf((float)(h % 240u) + (float)now * (.003f + (float)(h & 3u) * .0015f) + fm_sin_turns(t * .15f + (float)i * .19f) * 10.0f, 240.0f);
            float y = 20.0f + wrapf((float)(h >> 8 & 255u) + (float)now * .006f, 190.0f);
            float r = 1.5f + 2.5f * (.5f + .5f * fm_sin_turns(t * 1.2f + (float)i * .37f));
            if (i % 3u)
                star_shape(&screen, x, y, r + 2.0f, (r + 2.0f) * .4f, 4, 0, glints[i & 3u], 0);
            else
                circle(&screen, x, y, 1.5f, C_LIGHT, 0);
        }
    } else if (wx_w[WX_RAIN] > .1f) {
        unsigned n = (unsigned)(34.0f * wx_w[WX_RAIN]);
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2654435761u;
            float y = wrapf((float)(h >> 8 & 255u) + (float)now * .32f, 260.0f) - 20.0f;
            float x = wrapf((float)(h % 240u) - y * .2f + 240.0f, 240.0f);
            stroke(&screen, x, y, x - 3.0f, y + 12.0f, 2, C_LIGHT);
        }
    }
    if (wx_w[WX_SNOW] > .1f && bank != BANK_SPACE && bank != BANK_SEA) {
        unsigned n = (unsigned)(30.0f * wx_w[WX_SNOW]);
        for (unsigned i = 0; i < n; ++i) {
            uint32_t h = (i + 1u) * 2246822519u;
            float y = wrapf((float)(h >> 8 & 255u) + (float)now * (.025f + (float)(h & 7u) * .004f), 250.0f) - 8.0f;
            float x = (float)(h % 240u) + fm_sin_turns(t * .3f + (float)i * .17f) * 8.0f;
            circle(&screen, x, y, 2.0f + (float)(h >> 3 & 1u), C_LIGHT, 0);
        }
    }
    /* Silly past a quarter: every note throws a little burst of confetti, more as the knob goes up */
    float silly = (float)knob_silly * .01f, ha = age_s(hit_at, now);
    if (silly > .25f && ha < 1.0f && !sleeping) {
        static const uint8_t bits[5] = {C_PINK, C_YELLOW, C_BLUE, C_GREEN, C_PURPLE};
        unsigned count = bank == BANK_VEHICLES || bank == BANK_SEA ? 0u : 4u + (unsigned)(silly * 14.0f);   /* vehicles leave a rainbow, sea friends bubbles */
        for (unsigned i = 0; i < count; ++i) {
            uint32_t h = (hit_count * 131u + i) * 2654435761u;
            float ang = (float)(h >> 8 & 255u) * (1.0f / 256.0f), sp = 70.0f + (float)(h >> 16 & 63u) * 2.0f;
            float x = 120.0f + fm_sin_turns(ang + .25f) * sp * ha, y = 120.0f + fm_sin_turns(ang) * sp * ha * .8f + 120.0f * ha * ha;
            Xf c = xf(x, y, 1.0f - ha * .6f, 1.0f - ha * .6f, ha * 9.0f + (float)i);
            if (bank == BANK_INSTRUMENTS) {           /* hearts fly out of instruments */
                circle(&c, -2.5f, -1.5f, 3.2f, bits[i % 5u], 0);
                circle(&c, 2.5f, -1.5f, 3.2f, bits[i % 5u], 0);
                const float tip[6] = {-5.5f, -.5f, 5.5f, -.5f, 0, 6};
                poly(&c, tip, 3, bits[i % 5u], 0);
            } else if (bank == BANK_DRUMS || bank == BANK_SPACE || i % 3u == 0)   /* stars for drums and space */
                star_shape(&c, 0, 0, 6, 2.5f, 5, 0, bits[i % 5u], 0);
            else
                rounded(&c, -4, -2.5f, 8, 5, 1, bits[i % 5u], 0);
        }
    }
    float sp = age_s(fx_at[TOY_SPARKLE], now);
    if (sp < 1.3f)
        for (unsigned i = 0; i < 10; ++i) {
            float r = (3.0f + 6.0f * (jitter(i * 31u + paper_step) + .5f)) * (1.0f - sp / 1.3f);
            star_shape(&screen, 20.0f + (jitter(i * 131u) + .5f) * 200.0f, 16.0f + (jitter(i * 177u) + .5f) * 150.0f, r + 2, r * .4f + 1, 4, 0, C_LIGHT, 0);
        }
    float si = age_s(fx_at[TOY_SIREN], now);
    if (si < 1.6f) {
        int on = ((unsigned)(si * 4.0f)) & 1u;
        circle(&screen, 28, 26, 14, on ? C_RED : C_BLUE, 1);
        rounded(&screen, 18, 38, 20, 8, 2, C_DARK, 0);
        offer_top("WEE-OO!", fx_at[TOY_SIREN], 1.6f, C_LIGHT, on ? C_RED : C_BLUE, now);
    }
    float wh = age_s(fx_at[TOY_WHOOSH], now);
    if (wh < 1.1f)
        for (unsigned i = 0; i < 6; ++i) {
            float y = 40.0f + (float)i * 26.0f, x = -80.0f + wh * 420.0f - (jitter(i * 7u) + .5f) * 60.0f;
            stroke(&screen, x, y, x + 60.0f, y, 4, C_LIGHT);
        }
    float po = age_s(fx_at[TOY_POP], now);
    if (po < 1.4f)
        for (unsigned i = 0; i < 8; ++i) {
            float x = 30.0f + (float)i * 26.0f + fm_sin_turns(po + (float)i * .3f) * 6.0f, y = 220.0f - po * (120.0f + 40.0f * (jitter(i) + .5f));
            float r = 6.0f + (float)(i % 3u) * 3.0f;
            if (po < 1.2f || (i & 1u)) {
                circle(&screen, x, y, r, C_LIGHT, 0);
                circle(&screen, x, y, r - 2.5f, bank == BANK_SEA ? C_SEAL : night_mode ? C_BG : C_SKY2, 0);
                circle(&screen, x - r * .35f, y - r * .35f, 2, C_LIGHT, 0);
            }
        }
    float ho = age_s(fx_at[TOY_HONK], now);
    if (ho < .9f)
        offer_top("HONK!", fx_at[TOY_HONK], .9f, C_YELLOW, C_DARK, now);
    float za = age_s(fx_at[TOY_ZAP], now);
    if (za < .6f) {
        float bolt[12] = {110, 0, 140, 0, 122, 40, 146, 40, 96, 110, 112, 54};
        poly(&screen, bolt, 6, C_YELLOW, 1);
        offer_top("ZAP!", fx_at[TOY_ZAP], .6f, C_LIGHT, C_ORANGE, now);
    }
    float ta = fm_minf(age_s(fx_at[TOY_TADA], now), age_s(fx_at[TOY_STAR], now));
    float tok = age_s(teach_ok_at, now);
    float burst = fm_minf(ta, tok);
    if (burst < .8f) {
        float cy = 110.0f;
        for (unsigned j = 0; j < 8; ++j) {
            float a = (float)j / 8.0f, r = 60.0f + burst * 80.0f;
            star_shape(&screen, 120.0f + fm_sin_turns(a + .25f) * r, cy + fm_sin_turns(a) * r * .8f, 8, 3.2f, 4, 0, (j & 1u) ? C_LIGHT : C_PINK, 0);
        }
    }
    if (age_s(fx_at[TOY_TADA], now) < 1.3f)
        offer_top("TA-DA!", fx_at[TOY_TADA], 1.3f, C_PINK, C_DARK, now);
    float wake = age_s(wake_at, now);
    if (wake < 1.3f)
        offer_top("PEEKABOO!", wake_at, 1.3f, C_LIGHT, C_DARK, now);
    if (sleeping) {
        float z = fm_fabsf(t * .6f - fm_floorf(t * .6f)), z2 = t * .6f + .5f;
        z2 -= fm_floorf(z2);
        text_center((int)(176.0f + z * 16.0f), (int)(110.0f - z * 50.0f), z > .5f ? &FONT_L : &FONT_M, "Z", C_LIGHT);
        text_center((int)(176.0f + z2 * 16.0f), (int)(110.0f - z2 * 50.0f), &FONT_M, "Z", C_LIGHT);
    }
}

/* ---- the cards that name things ---- */

/* While a song plays or you play along (REC), a thin banner at the top names it.
   Play along also shows which key is next. */
static int song_banner(uint32_t now)
{
    uint32_t lock = plat_lock();
    int playing = song_playing;
    unsigned pos = song_pos, index = song_index;
    plat_unlock(lock);
    if (!playing && !teach_on)
        return 0;
    if (!playing) {
        pos = teach_pos;
        index = song;
    }
    const Song *sg = &songs[index];
    Xf screen = xf(0, 0, 1, 1, 0);
    float ok = fm_minf(age_s(teach_ok_at, now), 1.0f);
    rounded(&screen, -10, -12, 260, playing ? 42 : 56, 14, ok < .25f && !playing ? C_YELLOW : C_GRN, 1);
    const felucca_font_t *f = text_w(&FONT_B, sg->name) < 224 ? &FONT_B : &FONT_S;
    text_center(120, playing ? 13 : 10, playing ? f : &FONT_S, sg->name, C_LIGHT);
    if (!playing) {
        static const char *const note_names[12] = {"C", "C SHARP", "D", "E FLAT", "E", "F", "F SHARP", "G", "A FLAT", "A", "B FLAT", "B"};
        char line[24] = "PRESS ";
        const char *nn = note_names[song_note(sg, pos) % 12];
        unsigned n = 6;
        while (*nn && n < sizeof line - 1u) line[n++] = *nn++;
        line[n] = 0;
        text_center(120, 28, &FONT_B, line, ok < .25f ? C_DARK : C_LIGHT);
    }
    float done = (float)(pos % sg->count) / (float)sg->count;
    float y = playing ? 26.0f : 42.0f;
    stroke(&screen, 30, y, 210, y, 3, C_DGREEN);
    if (done > .01f)
        stroke(&screen, 30, y, 30.0f + 180.0f * done, y, 3, C_YELLOW);
    return playing ? 34 : 48;
}

/* SELECT: a big card with the song's picture and name, until it hides itself or you play. */
static void song_card(uint32_t now, float t)
{
    float a = age_s(song_card_at, now);
    if (!song_card_at || a * 1000.0f >= (float)SONG_CARD_MS)
        return;
    float pop = fm_minf(1.0f, a * 7.0f);
    float k = .7f + .3f * pop;
    Xf c = xf(120, 120, k, k, 0);
    rounded(&c, -96, -96, 192, 192, 22, C_ORANGE, 1);
    Pose p = {.t = t};
    Xf pic = xf(120, 120.0f - 18.0f * k, .86f * k, .82f * k, 0);
    draw_song_picture(&pic, song, fm_sin_turns(t * .25f) * .06f, &p);
    const felucca_font_t *f = text_w(&FONT_M, songs[song].name) < 176 ? &FONT_M : &FONT_B;
    paper_still = 1;
    text_center(120, 176, f, songs[song].name, C_LIGHT);
}

static void cards(uint32_t now)
{
    paper_still = 1;
    float t = (float)(now % 3600000u) * .001f;
    int banner = cc_state != CC_OFF ? copycat_banner(now) : song_banner(now);
    if (top.word && !item_card_up(now))
        word_card(120, 34.0f + (float)banner, fm_minf(1.0f, .5f + age_s(top.at, now) * 8.0f), top.word, top.paper, top.ink);
    float ca = age_s(card_at, now);
    float limit = card_kind == CARD_BANK ? 1.2f : card_kind == CARD_SONG ? 1.6f : 1.2f;
    if (card_text && ca < limit) {
        float pop = fm_minf(1.0f, ca * 7.0f);
        if (card_kind == CARD_BANK)
            word_card(120, 112, pop, card_text, C_LIGHT, C_DARK);
        else if (card_kind == CARD_SONG)
            word_card(120, 112, pop, card_text, C_ORANGE, C_LIGHT);
        else
            word_card(120, 30, pop, card_text, C_YELLOW, C_DARK);
    }
    song_card(now, t);
    paper_still = 1;
    float ma = age_s(meter_at, now);
    if (meter_label && ma < 1.1f) {
        Xf screen = xf(0, 0, 1, 1, 0);
        rounded(&screen, 16, 8, 208, 34, 17, C_LIGHT, 1);
        cv_text(30, 17, &FONT_S, meter_label, paper_rgb[C_DARK]);
        for (unsigned i = 0; i < 10; ++i)
            circle(&screen, 104.0f + (float)i * 11.0f, 25, 4, (unsigned)meter_value >= i * 10u + 5u ? C_ORANGE : C_CREAM, 0);
    }
}

/* ---- the cast on stage ---- */

typedef struct { float lift, sq, rot, scale, mouth, dx, flip; } Motion;

static Motion motion(uint32_t now, float t)
{
    Motion m = {0};
    m.flip = 1.0f;
    float size = .7f + .6f * (float)knob_size * .01f, silly = (float)knob_silly * .01f;
    float a = age_s(hit_at, now);
    /* each hit picks one of five small moves, never the same twice running; lean follows the key's side */
    float side = ((float)hit_key_index - 13.0f) / 13.0f, fade = a < .6f ? 1.0f - a / .6f : 0;
    if (side > -.4f && side < .4f)            /* the middle keys lean enough to see, too */
        side = side < 0 ? -.4f : .4f;
    float led = a + .07f;                     /* the stretch and the wiggle begin at rest: start them a moment in, so the first picture moves */
    switch (hit_move) {
    case 0:                                   /* a hop */
        m.lift = bounce_lift(a);
        m.sq = bounce_squash(a);
        break;
    case 1:                                   /* lean toward the key and settle */
        m.rot = side * .2f * fade * fm_cosf(a * 14.0f);
        m.lift = bounce_lift(a) * .3f;
        m.dx = side * 6.0f * fade;
        break;
    case 2:                                   /* stretch up tall */
        m.sq = led < .5f ? -.12f * fm_sin_turns(led / .5f * .5f) : 0;
        m.lift = bounce_lift(led) * .25f;
        break;
    case 3:                                   /* two little hops */
        m.lift = (bounce_lift(a * 2.0f) + bounce_lift(a * 2.0f - .5f)) * .5f;
        m.sq = bounce_squash(a * 2.0f) * .5f;
        break;
    default:                                  /* a wiggle */
        m.rot = .09f * fade * fm_sin_turns(led * 5.0f);
        m.lift = bounce_lift(led) * .3f;
        break;
    }
    m.mouth = a < .45f ? 1.0f - a / .45f : 0;
    if (knob_echo) {
        float e = (float)knob_echo * .01f;
        for (unsigned i = 1; i <= 2; ++i) {
            float ea = a - .33f * (float)i, k = e * (i == 1 ? .55f : .3f);
            m.lift += bounce_lift(ea) * k;
            m.sq += bounce_squash(ea) * k;
        }
    }
    float boing = age_s(fx_at[TOY_BOING], now);
    if (boing < 1.0f) {
        m.sq += fm_sin_turns(boing * 4.0f) * .3f * (1.0f - boing);
        m.lift += 20.0f * (1.0f - boing) * fm_fabsf(fm_sin_turns(boing * 2.0f));
    }
    float honk = age_s(fx_at[TOY_HONK], now);
    if (honk < .4f) m.lift += bounce_lift(honk) * .8f;
    float up = age_s(fx_at[TOY_SLIDE_UP], now), down = age_s(fx_at[TOY_SLIDE_DOWN], now);
    if (up < .8f) m.sq -= .3f * fm_sin_turns(fm_minf(up / .7f, 1.0f) * .5f);
    if (down < .8f) m.sq += .3f * fm_sin_turns(fm_minf(down / .7f, 1.0f) * .5f);
    float whoosh = age_s(fx_at[TOY_WHOOSH], now);
    if (whoosh < 1.1f) m.rot -= .25f * fm_sin_turns(whoosh / 1.1f * .5f);
    float roll = age_s(fx_at[TOY_DRUMROLL], now), zap = age_s(fx_at[TOY_ZAP], now);
    if (roll < .9f || zap < .5f) m.rot += jitter(paper_step * 31u) * .16f;
    float wake = age_s(wake_at, now);
    if (wake < .6f) m.lift += fm_sin_turns(wake / .6f * .5f) * 30.0f;
    float swap = age_s(swap_at, now);
    float in = swap < .3f ? swap / .3f : 1.0f;
    /* Silly: a wobble that grows with the knob, a cartoon spin on every other note past halfway */
    m.rot += fm_sin_turns(t * .9f) * .28f * silly;
    m.sq += fm_sin_turns(t * 1.3f) * .14f * silly;
    /* and each kind of thing gets its own silly trick past halfway */
    if (silly > .5f && a < .6f) {
        float s = fm_minf(a / .5f, 1.0f), ease = s * s * (3.0f - 2.0f * s), fade = 1.0f - a / .6f, k = (silly - .5f) * 2.0f;
        switch (bank) {
        case BANK_ANIMALS:                        /* turns round like a paper doll */
            if (hit_count & 1u) {
                m.flip = fm_cosf(6.2831853f * ease);
                m.lift += bounce_lift(a) * .6f;
            }
            break;
        case BANK_INSTRUMENTS:                    /* goes to jelly */
            m.sq += fm_sin_turns(a * 7.0f) * .3f * fade * (.4f + .6f * k);
            break;
        case BANK_VEHICLES:                       /* pops a wheelie and hops */
            m.rot -= .35f * fade * (.4f + .6f * k);
            m.lift += bounce_lift(a * .8f) * 1.6f;
            break;
        case BANK_MONSTERS:                       /* a big stompy hop with a wiggle */
            m.lift += bounce_lift(a * .9f) * 2.2f;
            m.sq += fm_sin_turns(a * 5.0f) * .18f * fade;
            break;
        case BANK_SPACE:                          /* floats up and twirls, as if there were no gravity */
            m.rot -= 12.566371f * ease * ((hit_count & 1u) ? 1.0f : -1.0f);   /* a whole turn on stage (it halves rot) */
            m.lift += bounce_lift(a * .5f) * 1.8f;
            break;
        case BANK_SEA:                            /* does a slow underwater somersault */
            if (hit_count & 1u)
                m.rot += 12.566371f * ease;
            m.lift += bounce_lift(a * .7f) * 1.2f;
            break;
        default:
            break;
        }
    }
    m.sq += sleeping ? .03f * fm_sin_turns(t * .25f) : .015f * fm_sin_turns(t * .4f);
    /* the cast feels the weather: a happy hop in the sun, a shiver in the snow, slow and sleepy at night */
    if (!sleeping && a > 1.0f) {
        float hop = t - 2.8f * fm_floorf(t / 2.8f);
        m.lift += bounce_lift(hop) * .35f * wx_w[WX_SUN];
        if (bank == BANK_SEA)                     /* nobody shivers under the sea: they drift with the sparkles */
            m.dx += fm_sin_turns(t * .15f) * 4.0f * wx_w[WX_SNOW];
        else
            m.dx += jitter(paper_step * 17u) * 3.0f * wx_w[WX_SNOW];
        m.sq += .03f * fm_sin_turns(t * .2f) * wx_w[WX_NIGHT];
    }
    m.scale = size * (.4f + .6f * in);
    if (active_pressure && !sleeping) {
        float pr = (float)active_pressure * (1.0f / 127.0f);
        m.scale *= 1.0f + .14f * pr;
        if (pr * .85f > m.mouth)
            m.mouth = pr * .85f;
    }
    return m;
}

static Pose pose_now(uint32_t now, float t, const Motion *m)
{
    Pose p = {.t = t, .mouth = m->mouth, .black = hit_black};
    p.eyes_shut = sleeping || fm_fabsf(t - 3.4f * fm_floorf(t / 3.4f)) < .13f;
    p.sleepy = wx_w[WX_NIGHT] > .5f;
    p.googly = knob_silly > 25 ? (float)(knob_silly - 25) * (1.0f / 75.0f) : 0;
    (void)now;
    return p;
}

/* Friends (K2): up to four smaller copies of the sound you're playing, who sing along a moment
   after each note, standing in front of the stage. */
static void friends_layer(uint32_t now, const Pose *base)
{
    int count = knob_friends;
    if (count <= 0) return;
    int kind, idx;
    current_source(&kind, &idx);
    static const float spot[4][3] = {{30, 208, .42f}, {210, 208, -.42f}, {80, 226, .32f}, {160, 226, -.32f}};
    float zero[NKEYS] = {0};
    for (int f = count; f >= 1; --f) {
        const float *at = spot[f - 1];
        float a = age_s(hit_at, now) - .05f * (float)f;
        float lift = hit_count ? bounce_lift(a) : 0, sq = hit_count ? bounce_squash(a) : 0;
        Pose ps = *base;
        ps.mouth = hit_count && a >= 0 && a < .45f ? .8f : 0;
        float sc = fm_fabsf(at[2]), y = at[1] - lift * sc * 2.2f;
        if (kind == SRC_ANIMAL) {
            Xf x = xf(at[0], y, at[2] * (1.0f + sq), sc * (1.0f - sq), 0);
            draw_animal(&x, idx, &ps);
        } else if (kind == SRC_INST) {
            float k = sc * .75f;
            Xf x = xf(at[0], y - 62.0f * k, k * (1.0f + sq), k * (1.0f - sq), 0);
            draw_instrument(&x, idx, zero, ps.mouth * .6f, 0, base->t);
        } else if (kind == SRC_VEHICLE) {
            float k = sc * .8f;
            Xf x = xf(at[0], y - 50.0f * k, at[2] * .8f * (1.0f + sq), k * (1.0f - sq), 0);
            draw_vehicle(&x, idx, ps.mouth * .6f, base->t, &ps);
        } else if (kind == SRC_MONSTER) {
            float k = sc * .62f;
            Xf x = xf(at[0], y - 60.0f * k, at[2] * .62f * (1.0f + sq), k * (1.0f - sq), 0);
            draw_monster(&x, idx, ps.mouth * .6f, base->t, &ps);
        } else if (kind == SRC_SPACE) {
            float k = sc * .68f;
            Xf x = xf(at[0], y - 50.0f * k, at[2] * .68f * (1.0f + sq), k * (1.0f - sq), 0);
            draw_space(&x, idx, ps.mouth * .6f, base->t, &ps);
        } else if (kind == SRC_SEA) {
            float k = sc * .72f;
            Xf x = xf(at[0], y - 50.0f * k, at[2] * .72f * (1.0f + sq), k * (1.0f - sq), 0);
            draw_sea(&x, idx, ps.mouth * .6f, base->t, &ps);
        } else {
            float k = sc * .72f;
            Xf x = xf(at[0], y - 70.0f * k, k * (1.0f + sq), k * (1.0f - sq), 0);
            draw_kit(&x, idx, zero, zero, base->t);
        }
    }
}

static void stage_animals(uint32_t now, float t)
{
    sky(now, 0);
    ground(0);
    paper_still = 0;
    Motion m = motion(now, t);
    Pose p = pose_now(now, t, &m);
    int animal = items[BANK_ANIMALS];
    float pa = age_s(party_at, now);
    if (pa < 2.6f && !knob_friends) {
        for (unsigned j = 0; j < 2; ++j) {
            int who = (animal + 3 + (int)j * 5) % ANIMAL_COUNT;
            float lift = bounce_lift(pa * 2.4f - fm_floorf(pa * 2.4f) - (float)j * .2f);
            Xf side = xf(j ? 206.0f : 36.0f, 206.0f - lift * .6f, j ? -.42f : .42f, .42f, 0);
            Pose ps = {.t = t, .mouth = .8f};
            draw_animal(&side, who, &ps);
        }
    }
    Xf body = xf(120 + m.dx + (animal == AN_ELEPHANT ? 6.0f : 0), 198.0f - m.lift, m.scale * (1.0f + m.sq) * m.flip, m.scale * (1.0f - m.sq), m.rot);
    draw_animal(&body, animal, &p);
    friends_layer(now, &p);
    if (wx_w[WX_RAIN] > .5f && !sleeping) {        /* rainy: the star of the show holds up an umbrella */
        static const uint8_t heights[ANIMAL_COUNT] = {110, 90, 95, 95, 100, 70, 80, 105, 90, 125, 70, 108, 120, 115, 105, 110};
        /* in the animal's own frame (feet at y = 0, facing left): the arm starts at the chest and ends in a paw */
        float sx, sy, hx, hy, top = -(float)heights[animal] - 22.0f;
        int arm, paw;
        if (animal == AN_FROG) {
            sx = -34; sy = -36; hx = -46; hy = -62; arm = C_GREEN; paw = C_GREEN;
        } else if (animal == AN_OWL) {
            sx = 28; sy = -52; hx = 40; hy = -90; arm = birds[animal].wing; paw = birds[animal].wing;
        } else if (animal == AN_DUCK || animal == AN_BIRD || animal == AN_CHICK || animal == AN_ROOSTER) {
            float h = (float)heights[animal];
            sx = -6; sy = -h * .42f; hx = 2; hy = -h * .72f; arm = birds[animal].wing; paw = birds[animal].wing;
        } else {
            const Quad *q = &quads[animal];
            float cy = -q->leg_h - q->body_ry * .55f;
            sx = -q->body_rx * .5f; sy = cy + q->body_ry * .2f;
            hx = -q->body_rx * .12f; hy = cy - q->body_ry * 1.25f;
            arm = q->leg; paw = q->hoof ? q->hoof : q->leg;
        }
        float sway = fm_sin_turns(t * .4f) * 3.0f;
        float cx = hx + 10.0f + sway, r = 52.0f;
        Xf u = xf_child(&body, cx, top, -.08f + sway * .01f);
        float canopy[2 * 13];
        for (unsigned i = 0; i <= 12u; ++i) {
            canopy[2 * i] = -fast_sin_turns((float)i / 24.0f + .25f) * r;
            canopy[2 * i + 1] = -fast_sin_turns((float)i / 24.0f) * r * .7f + r * .35f;
        }
        stroke(&body, cx, top - r * .35f, hx, hy + 10.0f, 3.5f, C_DARK);      /* the shaft, down into the paw */
        stroke(&body, hx, hy + 10.0f, hx + 7.0f, hy + 16.0f, 3.5f, C_DARK);   /* and its little hook */
        poly(&u, canopy, 13, C_RED, 1);
        for (int i = -1; i <= 1; i += 2) {
            const float stripe[6] = {0, -r * .35f, (float)i * r * .35f, r * .35f, (float)i * r * .12f, r * .35f};
            poly(&u, stripe, 3, C_YELLOW, 0);
        }
        circle(&u, 0, -r * .35f - 3, 3, C_DARK, 0);
        {                                                                        /* the arm, a paper strip with its shadow */
            float dx = hx - sx, dy = hy - sy, len = fm_sqrtf(dx * dx + dy * dy) + .01f;
            float nx = -dy / len * 5.5f, ny = dx / len * 5.5f;
            const float strip[8] = {sx + nx, sy + ny, hx + nx, hy + ny, hx - nx, hy - ny, sx - nx, sy - ny};
            poly(&body, strip, 4, arm, 1);
            circle(&body, sx, sy, 5.5f, arm, 0);
        }
        circle(&body, hx, hy, 7.5f, paw, 1);                                     /* the paw, gripping the handle */
    }
    float a = age_s(hit_at, now);
    if (a < .9f && !sleeping && !item_card_up(now))
        offer_top(animal_words[animal], hit_at, .9f, C_LIGHT, C_DARK, now);
}

static void music_bubbles(uint32_t now)
{
    paper_still = 0;
    Xf screen = xf(0, 0, 1, 1, 0);
    for (unsigned i = 0; i < 10; ++i) {
        float a = age_s(bubbles[i].at, now);
        if (a > 1.6f) continue;
        unsigned k = bubbles[i].key;
        float x = 40.0f + (float)(k % 8u) * 22.0f + fast_sin_turns(a * .8f + (float)k * .1f) * 7.0f, y = 80.0f - a * 50.0f;
        int c = bar_colors[k % 8u];
        Xf n = xf(x, y, 1, 1, -.4f);
        ellipse(&n, 0, 0, 6, 4.5f, c, 0);
        stroke(&screen, x + 5, y, x + 5, y - 16, 2.4f, c);
    }
}

static void stage_instruments(uint32_t now, float t)
{
    sky(now, 0);
    ground(1);
    paper_still = 0;
    Motion m = motion(now, t);
    float bars[8], any = 0, held = 0;
    for (unsigned i = 0; i < 8; ++i)
        bars[i] = 0;
    for (unsigned k = 0; k < NKEYS; ++k) {
        float e = key_at[k] ? fm_expf(-age_s(key_at[k], now) * 6.0f) : 0;
        if (e > bars[k % 8u]) bars[k % 8u] = e;
        if (e > any) any = e;
    }
    held = panel_keys ? 1.0f : 0;
    float s = m.scale * .95f;
    Pose fp = pose_now(now, t, &m);
    fp.googly = 0;
    Xf obj = xf(120, 138.0f - m.lift * .7f, s * (1.0f + m.sq) * m.flip, s * (1.0f - m.sq), m.rot);
    draw_instrument(&obj, items[BANK_INSTRUMENTS], bars, any, held, t);
    friends_layer(now, &fp);
    Pose p = pose_now(now, t, &m);
    if (p.googly > 0) {                           /* silly: the instrument comes alive with stick-on googly eyes */
        Xf e = xf_child(&obj, 0, -6, 0);
        eyes(&e, -16, 16, 0, 6, &p);
    }
    music_bubbles(now);
}

static void stage_vehicles(uint32_t now, float t)
{
    sky(now, 0);
    Xf screen = xf(0, 0, 1, 1, 0);
    int idx = items[BANK_VEHICLES];
    float a = age_s(hit_at, now), any = a < 1.2f ? 1.0f - a / 1.2f : 0;
    if (panel_keys) any = 1.0f;
    float scroll = wrapf((float)now * (.02f + .2f * any), 48.0f);   /* the ground slides by faster while it plays */
    /* each vehicle gets its own ground */
    switch (idx) {
    case VEH_BOAT: {                       /* water all the way down, with waves rolling by */
        paper_still = 1;
        rounded(&screen, -4, 188, 248, 60, 0, C_BLUE, 0);
        paper_still = 0;
        for (int i = -1; i < 7; ++i)
            circle(&screen, (float)i * 40.0f + scroll * (40.0f / 48.0f), 189, 11, C_BLUE, 0);   /* scalloped crest */
        for (int row = 0; row < 3; ++row)
            for (int i = -1; i < 6; ++i)
                rounded(&screen, (float)i * 48.0f + wrapf(scroll * (1.0f + .4f * (float)row) + (float)row * 17.0f, 48.0f),
                        204.0f + (float)row * 13.0f, 20, 3, 2, C_LIGHT, 0);
        break;
    }
    case VEH_TRAIN: {                      /* tracks: a gravel bed, sleepers and a shiny rail */
        ground(0);
        paper_still = 1;
        rounded(&screen, -4, 196, 248, 18, 0, C_GREY, 0);
        paper_still = 0;
        for (int i = -1; i < 11; ++i)
            rounded(&screen, (float)i * 24.0f + wrapf(scroll, 24.0f), 199, 14, 9, 1, C_BROWN, 0);
        stroke(&screen, -4, 197, 244, 197, 4, C_DGREY);
        stroke(&screen, -4, 196, 244, 196, 1.5f, C_LIGHT);
        break;
    }
    case VEH_PLANE: {                      /* high in the sky: clouds drift past below, the hills far away */
        paper_still = 1;
        float hills[] = {-4, 226, 50, 218, 110, 222, 170, 214, 244, 222, 244, 244, -4, 244};
        poly(&screen, hills, 7, C_GR, 0);
        paper_still = 0;
        for (int i = -1; i < 4; ++i) {
            float x = (float)i * 96.0f + wrapf(scroll * 2.0f, 96.0f), y = 206.0f + (float)(i & 1) * 8.0f;
            ellipse(&screen, x, y, 26, 10, C_LIGHT, 0);
            ellipse(&screen, x + 16, y - 7, 15, 10, C_LIGHT, 0);
        }
        break;
    }
    case VEH_ROCKET: {                     /* a launch pad on the grass, with a little tower */
        ground(0);
        paper_still = 1;
        rounded(&screen, 70, 192, 100, 10, 3, C_DGREY, 1);
        rounded(&screen, 84, 200, 8, 14, 1, C_DGREY, 0);
        rounded(&screen, 148, 200, 8, 14, 1, C_DGREY, 0);
        rounded(&screen, 188, 96, 10, 98, 2, C_RED, 1);
        for (int i = 0; i < 4; ++i)
            stroke(&screen, 188, 106.0f + (float)i * 24.0f, 198, 118.0f + (float)i * 24.0f, 2, C_LIGHT);
        stroke(&screen, 188, 130, 160, 130, 3, C_RED);
        paper_still = 0;
        break;
    }
    case VEH_TRACTOR: {                    /* a farm field: brown furrows */
        ground(0);
        paper_still = 1;
        rounded(&screen, -4, 196, 248, 52, 0, C_BROWN, 0);
        paper_still = 0;
        for (int row = 0; row < 3; ++row)
            for (int i = -1; i < 6; ++i)
                rounded(&screen, (float)i * 48.0f + wrapf(scroll + (float)row * 16.0f, 48.0f), 203.0f + (float)row * 12.0f, 34, 4, 2, C_SH, 0);
        break;
    }
    default: {                             /* car, fire truck and bike: a road with dashes */
        ground(0);
        paper_still = 1;
        rounded(&screen, -4, 194, 248, 26, 0, C_DGREY, 0);
        paper_still = 0;
        for (int i = -1; i < 6; ++i)
            rounded(&screen, (float)i * 48.0f + scroll, 205, 24, 4, 2, C_YELLOW, 0);
        break;
    }
    }
    Motion m = motion(now, t);
    Pose p = pose_now(now, t, &m);
    float s = m.scale * .82f, lift = m.lift;
    if (idx == VEH_ROCKET) lift += any * 40.0f;                 /* the rocket rises on its flame */
    if (idx == VEH_PLANE) lift += 60.0f;                        /* the plane flies */
    float base = idx == VEH_BOAT ? 205.0f : idx == VEH_ROCKET ? 192.0f : idx == VEH_TRAIN ? 195.0f : 194.0f;
    if (knob_silly > 25 && any > .05f) {         /* silly: a rainbow trail behind it */
        static const uint8_t bow[5] = {C_RED, C_ORANGE, C_YELLOW, C_GREEN, C_BLUE};
        float y0 = base - 50.0f * s - lift - 20.0f * s;
        for (int i = 0; i < 5; ++i)
            stroke(&screen, 120.0f + 70.0f * s, y0 + (float)i * 7.0f * s, 250, y0 + (float)i * 7.0f * s + 10.0f, 7.0f * s, bow[i]);
    }
    Xf body = xf(120 + m.dx - any * 10.0f, base - 50.0f * s - lift, s * (1.0f + m.sq) * m.flip, s * (1.0f - m.sq), m.rot * .5f);
    draw_vehicle(&body, idx, any, t, &p);
    friends_layer(now, &p);
    if (a < .9f && !sleeping && !item_card_up(now))
        offer_top(vehicle_words[idx], hit_at, .9f, C_LIGHT, C_DARK, now);
}

/* Under the sea: the sky stays up top, the sea fills the rest, with sand, swaying weed and rising bubbles. */
static void stage_sea(uint32_t now, float t)
{
    /* Under the sea the weather knob changes the water, not the sky: sunbeams reach down from the surface,
       a stream of bubbles, drifting sparkles, a warm sunset glow, or the deep sea with little glowing lights. */
    Xf screen = xf(0, 0, 1, 1, 0);
    int idx = items[BANK_SEA];
    float a = age_s(hit_at, now), any = a < 1.2f ? 1.0f - a / 1.2f : 0;
    if (panel_keys) any = 1.0f;
    float scroll = wrapf((float)now * .02f, 40.0f);
    paper_still = 1;
    rounded(&screen, -4, -4, 248, 252, 0, C_SEA, 0);
    if (wx_w[WX_SUN] > .5f || wx_w[WX_SUNSET] > .5f) {                             /* shafts of light from the surface */
        float lean = wx_w[WX_SUNSET] > .5f ? 46.0f : 22.0f;
        static const float at[4] = {30, 96, 150, 204}, wide[4] = {9, 13, 8, 11};
        for (int i = 0; i < 4; ++i) {
            float sway = fm_sin_turns(t * .07f + (float)i * .3f) * 5.0f;
            float x = at[i] + sway, w = wide[i];
            float shaft[8] = {x - w, 8, x + w, 8, x + w * 1.6f + lean, 206, x - w * .4f + lean, 206};
            poly(&screen, shaft, 4, C_SEAL, 0);
        }
    }
    rounded(&screen, -4, -4, 248, 18, 0, C_SEAL, 0);                               /* the shiny underside of the surface */
    if (wx_w[WX_SUN] > .5f)                                                         /* the sun, wobbly through the water */
        ellipse(&screen, 186, 10, 22, 8, C_YELLOW, 0);
    else if (wx_w[WX_SUNSET] > .5f)
        ellipse(&screen, 186, 10, 26, 8, C_ORANGE, 0);
    else if (night_mode)                                                            /* the moon, wobbly through the water */
        ellipse(&screen, 186, 10, 14, 6, C_CREAM, 0);
    rounded(&screen, -4, 206, 248, 40, 0, C_TAN, 0);
    paper_still = 0;
    for (int i = -1; i < 7; ++i)
        circle(&screen, (float)i * 40.0f + scroll, 14, 9, C_SEAL, 0);             /* ripples on the surface */
    for (int w = 0; w < 4; ++w) {                                                  /* seaweed sways */
        static const float at[4] = {18, 64, 186, 226};
        float x = at[w], y = 212.0f;
        for (int k = 0; k < 4; ++k) {
            float y1 = y - 16.0f, sway = fm_sin_turns(t * .3f + (float)k * .15f + (float)w * .25f) * (3.0f + 2.0f * (float)k);
            stroke(&screen, x, y, at[w] + sway, y1, 6, (w & 1) ? C_DGREEN : C_GREEN);
            x = at[w] + sway;
            y = y1;
        }
    }
    if (night_mode)                                                                 /* deep sea: little lights that glow and fade */
        for (unsigned i = 0; i < 14u; ++i) {
            uint32_t h = (i + 3u) * 2654435761u;
            float glow = .5f + .5f * fm_sin_turns(t * (.25f + (float)(h & 3u) * .08f) + (float)i * .37f);
            float x = 10.0f + (float)(h % 220u) + fm_sin_turns(t * .05f + (float)i * .2f) * 8.0f;
            float y = 24.0f + (float)((h >> 8) % 170u) + fm_sin_turns(t * .07f + (float)i * .3f) * 6.0f;
            static const uint8_t lights[4] = {C_YELLOW, C_LIGHT, C_PINK, C_GREEN};
            if (glow > .3f) {
                circle(&screen, x, y, 3.0f + 4.0f * glow, C_SEAL, 0);
                circle(&screen, x, y, 1.5f + 2.0f * glow, lights[i & 3u], 0);
            }
        }
    unsigned rising = 3u + (unsigned)(any * 6.0f) + (unsigned)(knob_silly > 25 ? 4u : 0u);   /* bubbles, more while it plays */
    for (unsigned i = 0; i < rising; ++i) {
        uint32_t h = (i + 1u) * 2654435761u;
        float speed = .018f + (float)(h & 7u) * .003f;
        float y = 214.0f - wrapf((float)(h >> 8 & 255u) + (float)now * speed, 140.0f);
        float x = 20.0f + (float)(h % 200u) + fm_sin_turns(t * .5f + (float)i * .21f) * 5.0f;
        float r = 3.0f + (float)(h >> 4 & 3u);
        circle(&screen, x, y, r, C_LIGHT, 0);
        circle(&screen, x, y, r * .6f, C_SEA, 0);
    }
    Motion m = motion(now, t);
    Pose p = pose_now(now, t, &m);
    float s = m.scale * .82f, swim = fm_sin_turns(t * .25f) * 6.0f;
    float base = idx == SEA_CRAB ? 186.0f : 140.0f;
    if (idx == SEA_CRAB) swim = 0;
    Xf body = xf(120 + m.dx - any * 6.0f, base - m.lift + swim, s * (1.0f + m.sq) * m.flip, s * (1.0f - m.sq), m.rot * .5f);
    draw_sea(&body, idx, any, t, &p);
    friends_layer(now, &p);
    if (a < .9f && !sleeping && !item_card_up(now))
        offer_top(sea_words[idx], hit_at, .9f, C_LIGHT, C_DARK, now);
}

/* Monsters: the usual sky and grass, with spotty purple rocks and toadstools */
static void stage_monsters(uint32_t now, float t)
{
    sky(now, 0);
    ground(0);
    Xf screen = xf(0, 0, 1, 1, 0);
    int idx = items[BANK_MONSTERS];
    float a = age_s(hit_at, now), any = a < 1.2f ? 1.0f - a / 1.2f : 0;
    if (panel_keys) any = 1.0f;
    paper_still = 1;
    ellipse(&screen, 26, 196, 26, 16, C_PURPLE, 1);                                  /* a spotty rock */
    circle(&screen, 18, 190, 4, C_PINK, 0);
    circle(&screen, 32, 198, 3, C_PINK, 0);
    rounded(&screen, 204, 180, 8, 20, 3, C_CREAM, 0);                                /* a toadstool */
    ellipse(&screen, 208, 180, 20, 11, C_RED, 1);
    circle(&screen, 202, 176, 3, C_LIGHT, 0);
    circle(&screen, 214, 178, 3, C_LIGHT, 0);
    paper_still = 0;
    Motion m = motion(now, t);
    Pose p = pose_now(now, t, &m);
    float s = m.scale * .8f;
    Xf body = xf(120 + m.dx - any * 6.0f, 150.0f - m.lift, s * (1.0f + m.sq) * m.flip, s * (1.0f - m.sq), m.rot * .5f);
    draw_monster(&body, idx, any, t, &p);
    friends_layer(now, &p);
    if (a < .9f && !sleeping && !item_card_up(now))
        offer_top(monster_words[idx], hit_at, .9f, C_LIGHT, C_DARK, now);
}

/* Outer space: deep blue all over, twinkling stars, a far-off Earth and a grey moon to stand on. */
static void stage_space(uint32_t now, float t)
{
    Xf screen = xf(0, 0, 1, 1, 0);
    int idx = items[BANK_SPACE];
    float a = age_s(hit_at, now), any = a < 1.2f ? 1.0f - a / 1.2f : 0;
    if (panel_keys) any = 1.0f;
    paper_still = 1;
    rounded(&screen, -4, -4, 248, 248, 0, C_BGN, 0);
    for (unsigned i = 0; i < 18u; ++i) {                                          /* stars twinkle */
        uint32_t h = (i + 7u) * 2654435761u;
        float x = 8.0f + (float)(h % 224u), y = 8.0f + (float)((h >> 8) % 170u);
        float r = 2.0f + (float)(h >> 20 & 3u) + (any > .05f && ((now / 150u) + i) % 4u == 0u ? 2.0f : 0.0f);
        if (((now / 500u) + i) % 6u)
            star_shape(&screen, x, y, r, r * .4f, 4, 0, (i % 5u) ? C_LIGHT : C_YELLOW, 0);
    }
    circle(&screen, 204, 36, 16, C_BLUE, 0);                                        /* Earth, far away */
    ellipse(&screen, 198, 30, 7, 5, C_GREEN, 0);
    ellipse(&screen, 210, 42, 5, 4, C_GREEN, 0);
    if (wx_w[WX_SUN] > .5f)                                                         /* the sun, far off but bright */
        star_shape(&screen, 36, 34, 22, 15, 10, t * .02f, C_YELLOW, 0);
    else if (wx_w[WX_SUNSET] > .5f)                                                 /* sunset: it sinks behind the moon */
        circle(&screen, 40, 200, 26, C_ORANGE, 0);
    paper_still = 0;
    rounded(&screen, -4, 204, 248, 44, 0, C_GREY, 0);                               /* the moon's ground */
    for (int i = 0; i < 4; ++i) {
        static const float cx[4] = {28, 92, 160, 214};
        ellipse(&screen, cx[i], 218.0f + (float)(i & 1) * 10.0f, 14.0f - (float)(i & 1) * 4.0f, 4, C_DGREY, 0);
    }
    Motion m = motion(now, t);
    Pose p = pose_now(now, t, &m);
    float s = m.scale * .8f, drift = fm_sin_turns(t * .2f) * 5.0f;
    float base = idx == SPACE_ROBOT || idx == SPACE_ALIEN ? 148.0f : idx == SPACE_ASTRONAUT ? 142.0f : 124.0f;
    if (idx == SPACE_ROBOT || idx == SPACE_ALIEN) drift = 0;
    Xf body = xf(120 + m.dx - any * 6.0f, base - m.lift + drift, s * (1.0f + m.sq) * m.flip, s * (1.0f - m.sq), m.rot * .5f);
    draw_space(&body, idx, any, t, &p);
    friends_layer(now, &p);
    if (a < .9f && !sleeping && !item_card_up(now))
        offer_top(space_words[idx], hit_at, .9f, C_LIGHT, C_DARK, now);
}

static void stage_drums(uint32_t now, float t)
{
    sky(now, 0);
    ground(2);
    paper_still = 0;
    Motion m = motion(now, t);
    float slots[5], keys27[NKEYS];
    for (unsigned i = 0; i < 5; ++i)
        slots[i] = slot_at[i] ? fm_minf(1.2f, fm_expf(-age_s(slot_at[i], now) * 8.0f) * 1.2f) : 0;
    for (unsigned k = 0; k < NKEYS; ++k)
        keys27[k] = key_at[k] ? fm_expf(-age_s(key_at[k], now) * 5.0f) : 0;
    float boing = age_s(fx_at[TOY_BOING], now);
    if (boing < 1.0f)
        for (unsigned i = 0; i < 5; ++i)
            slots[i] = fm_maxf(slots[i], (1.0f - boing) * .8f);
    float s = m.scale * .92f + .08f;
    Pose fp = pose_now(now, t, &m);
    fp.googly = 0;
    Xf kit = xf(120, 132.0f - m.lift * .25f, s, s, m.rot * .5f);
    draw_kit(&kit, items[BANK_DRUMS], slots, keys27, t);
    friends_layer(now, &fp);
    float a = age_s(hit_at, now);
    if (a < .6f && !sleeping && !item_card_up(now)) {
        int kit_i = items[BANK_DRUMS];
        const char *w = kit_words[kit_i][kit_i == KIT_STEEL ? 0 : hit_slot];
        offer_top(w, hit_at, .6f, C_LIGHT, C_DARK, now);
    }
}

static void take_events(uint32_t now)
{
    uint32_t lock = plat_lock();
    uint32_t serial = note_serial;
    NoteEvent events[16];
    unsigned count = serial - shown_serial;
    if (count > 16u) count = 16u;
    for (unsigned i = 0; i < count; ++i)
        events[i] = note_events[(serial - count + i) & 15u];
    plat_unlock(lock);
    shown_serial = serial;
    for (unsigned i = 0; i < count; ++i) {
        unsigned key = events[i].key < NKEYS ? events[i].key : 12u;
        hit_at = now;
        ++hit_count;
        uint32_t h = hit_count * 2654435761u;
        unsigned move = (h >> 16) % 4u;
        hit_move = (uint8_t)(move >= hit_move ? move + 1u : move);   /* any move but the last one */
        key_at[key] = now;
        hit_key_index = (uint8_t)key;
        hit_black = (uint8_t)((0x252A52Au >> key) & 1u);
        hit_slot = (uint8_t)(drum_key_slot[key] < 0 ? 0 : drum_key_slot[key]);
        slot_at[hit_slot] = now;
        visit_note(now);
        step_from = now;              /* the stop-motion starts over on the hit, so its poses always land the same way */
        last_step = UINT32_MAX;
        bubbles[bubble_cursor++ % 10u] = (Bubble){now, (uint8_t)key};
        frame_pending = 1;
    }
}

/* The draw buffer keeps an RGB565 copy so stable parts of the LCD stay quiet. */
static void present_display(void)
{
    for (int top = 0; top < SCREEN_H; top += STRIP_H) {
        int left = SCREEN_W, right = 0;
        if (!have_previous) {
            left = 0;
            right = SCREEN_W;
        } else {
            for (int row = top; row < top + STRIP_H; ++row) {
                const uint32_t *line32 = (const uint32_t *)&cv_px[row * SCREEN_W];
                const uint32_t *prev32 = (const uint32_t *)&previous_image[row * SCREEN_W];
                int lim_l = left >> 1;
                for (int w = 0; w < lim_l; ++w)
                    if (line32[w] != prev32[w]) {
                        left = w << 1;
                        break;
                    }
                int lim_r = right >> 1;
                for (int w = (SCREEN_W >> 1) - 1; w >= lim_r; --w)
                    if (line32[w] != prev32[w]) {
                        right = (w + 1) << 1;
                        break;
                    }
            }
        }
        if (left >= right)
            continue;
        int width = right - left;
        lcd_sync();
        for (int row = 0; row < STRIP_H; ++row) {
            int offset = (top + row) * SCREEN_W + left;
            memcpy(&transfer_strip[row * width], &cv_px[offset], (unsigned)width * sizeof(uint16_t));
            memcpy(&previous_image[offset], &cv_px[offset], (unsigned)width * sizeof(uint16_t));
        }
        lcd_blit((unsigned)left, (unsigned)top, (unsigned)width, STRIP_H, transfer_strip);
    }
    have_previous = 1;
}

void app_splash(void)
{
    lcd_fill(0, 0, SCREEN_W, SCREEN_H, RGB(246, 215, 167));
}

static void display_reset(void)
{
    paper_palette();
    have_previous = 0;
    frame_pending = 1;
    last_step = UINT32_MAX;
    shown_serial = note_serial;
    hit_at = teach_ok_at = swap_at = card_at = meter_at = 0;
    card_text = meter_label = NULL;
    visit_at = visit_notes = 0;
    visit_due = 24;
    memset(key_at, 0, sizeof key_at);
    memset(slot_at, 0, sizeof slot_at);
    memset(bubbles, 0, sizeof bubbles);
}

static unsigned put_text(char *b, unsigned n, const char *s)
{
    while (*s && n < 38u)
        b[n++] = *s++;
    return n;
}

static unsigned put_num(char *b, unsigned n, uint32_t v)
{
    char d[10];
    unsigned k = 0;
    do d[k++] = (char)('0' + v % 10u); while ((v /= 10u) && k < 10u);
    while (k && n < 38u)
        b[n++] = d[--k];
    return n;
}

static uint32_t redraws;                /* pictures drawn, for the tests */

static void display_frame(void)
{
    uint32_t now = plat_ms();
    take_events(now);
    uint32_t step = (now - step_from) / STEP_MS;
    if (!frame_pending && (step == last_step || deep_sleep))
        return;                       /* in a deep nap the screen holds its last picture */
    frame_pending = 0;
    if (step != last_step)
        ++paper_step;
    last_step = step;
    ++redraws;
    shape_serial = 0;
    top.word = NULL;
    float t = (float)(now % 3600000u) * .001f;
    set_daylight(knob_night);
    cv_begin(SCREEN_W, SCREEN_H, swap16(day_bg));
    switch (bank) {
    case BANK_ANIMALS: stage_animals(now, t); break;
    case BANK_INSTRUMENTS: stage_instruments(now, t); break;
    case BANK_DRUMS: stage_drums(now, t); break;
    case BANK_SEA: stage_sea(now, t); break;
    case BANK_SPACE: stage_space(now, t); break;
    case BANK_MONSTERS: stage_monsters(now, t); break;
    default: stage_vehicles(now, t); break;
    }
    effects(now, t);
    visitor_layer(now, t);
    cards(now);
    if (show_load) {                  /* the engine's load now and its peak in the last two seconds, and dropouts */
        static uint32_t peak_at;
        static unsigned shown_peak;
        if (now - peak_at > 2000u) {
            shown_peak = cpu_peak;
            cpu_peak = cpu_load;
            peak_at = now;
        }
        char line[40];
        unsigned n = 0;
        n = put_text(line, n, "LOAD ");
        n = put_num(line, n, cpu_load);
        n = put_text(line, n, "% PEAK ");
        n = put_num(line, n, shown_peak);
        n = put_text(line, n, "% DROPS ");
        n = put_num(line, n, plat_xruns());
        line[n] = 0;
        Xf screen = xf(0, 0, 1, 1, 0);
        rounded(&screen, 6, 206, 228, 26, 8, C_DARK, 0);
        text_center(120, 212, &FONT_S, line, C_LIGHT);
    }
    present_display();
}
