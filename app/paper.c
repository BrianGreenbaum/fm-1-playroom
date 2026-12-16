/* Paper cut-out drawing: flat shapes with hard drop shadows, cut slightly differently on every
   stop-motion frame. Shapes are built in a local frame (position, scale, rotation) and filled as
   polygons straight into the 240 x 240 canvas. */

#define SCREEN_W 240
#define SCREEN_H 240
#define MAX_POINTS 48

enum {
    C_BG, C_BGN, C_GR, C_GRN, C_LIGHT, C_DARK, C_PINK, C_ORANGE, C_YELLOW, C_BLUE, C_RED, C_SH, C_SHN,
    C_BROWN, C_TAN, C_GREY, C_DGREY, C_PIGPINK, C_GOLD, C_GREEN, C_DGREEN, C_CREAM, C_PURPLE, C_SKY2, C_WOOD,
    C_SEA, C_SEAL,   /* Under the sea: the water and its lighter shafts, both follow the weather */
    C_COUNT
};

static const uint16_t paper_rgb[C_COUNT] = {
    [C_BG] = RGB(246, 215, 167), [C_BGN] = RGB(70, 64, 120), [C_GR] = RGB(140, 192, 132), [C_GRN] = RGB(78, 107, 90),
    [C_LIGHT] = RGB(255, 247, 234), [C_DARK] = RGB(58, 42, 34), [C_PINK] = RGB(242, 141, 166),
    [C_ORANGE] = RGB(232, 106, 51), [C_YELLOW] = RGB(247, 197, 72), [C_BLUE] = RGB(62, 142, 208),
    [C_RED] = RGB(217, 65, 65), [C_SH] = RGB(185, 143, 98), [C_SHN] = RGB(38, 32, 70),
    [C_BROWN] = RGB(154, 91, 52), [C_TAN] = RGB(217, 160, 102), [C_GREY] = RGB(160, 160, 172),
    [C_DGREY] = RGB(100, 98, 112), [C_PIGPINK] = RGB(244, 170, 178), [C_GOLD] = RGB(228, 166, 52),
    [C_GREEN] = RGB(98, 176, 90), [C_DGREEN] = RGB(58, 120, 62), [C_CREAM] = RGB(242, 227, 198),
    [C_PURPLE] = RGB(138, 108, 200), [C_SKY2] = RGB(250, 228, 190), [C_WOOD] = RGB(196, 132, 80),
};

typedef struct { float x, y, sx, sy, c, s, rot; } Xf;

static uint16_t ink_swapped[C_COUNT];
static uint32_t paper_step, shape_serial;
static int paper_still, night_mode;

static Xf xf(float x, float y, float sx, float sy, float rot)
{
    return (Xf){x, y, sx, sy, fm_cosf(rot), fm_sinf(rot), rot};
}

static void xf_apply(const Xf *t, float lx, float ly, float *px, float *py)
{
    float X = lx * t->sx, Y = ly * t->sy;
    *px = t->x + X * t->c - Y * t->s;
    *py = t->y + X * t->s + Y * t->c;
}

/* A child frame: placed at (lx, ly) in the parent, turned a little more. */
static Xf xf_child(const Xf *t, float lx, float ly, float rot)
{
    float px, py;
    xf_apply(t, lx, ly, &px, &py);
    return xf(px, py, t->sx, t->sy, t->rot + rot);
}

static float jitter(uint32_t seed)
{
    seed ^= seed >> 15;
    seed *= 0x2c1b3c6du;
    seed ^= seed >> 12;
    seed *= 0x297a2d39u;
    seed ^= seed >> 15;
    return (float)(seed & 0xFFFFu) * (1.0f / 65536.0f) - .5f;
}

static uint8_t sky_time = 255;

static void paper_palette(void)
{
    for (unsigned i = 0; i < C_COUNT; ++i)
        ink_swapped[i] = swap16(paper_rgb[i]);
    sky_time = 255;
}

/* Knob 1 is the weather. Each zone gives the sky, the grass (snow, in winter) and the shadow colour;
   between zone centres the colours blend, as the weights do. */
static const uint8_t weather_rgb[WX_COUNT][9] = {
    /* sky rgb, grass rgb, shadow rgb */
    {246, 215, 167,  140, 192, 132,  185, 143,  98},   /* sunny */
    {164, 178, 196,  100, 148, 112,  112, 118, 138},   /* rainy */
    {212, 220, 236,  248, 249, 252,  158, 166, 192},   /* snowy */
    {240, 146, 102,  112, 146,  98,  164,  90,  70},   /* sunset */
    { 84,  78, 138,   96, 134, 110,   48,  42,  92},   /* night: a bright twilight blue, so everyone stays easy to see */
};
/* Under the sea the same knob tints the water: water rgb, light-shaft rgb (sunbeams, bubbles, sparkles, sunset, deep sea) */
static const uint8_t sea_rgb[WX_COUNT][6] = {
    { 66, 170, 214,  150, 218, 236},   /* sunbeams: bright turquoise, pale shafts of sun */
    { 56, 136, 200,   92, 168, 222},   /* bubbles */
    { 84, 146, 206,  136, 184, 232},   /* sparkles: a cool, clear blue */
    { 96, 126, 192,  226, 168, 168},   /* sunset: warm pink-orange light reaching down */
    { 44,  70, 142,   64,  96, 168},   /* deep sea: deep blue but not black, so everyone stays easy to see */
};
static float wx_w[WX_COUNT] = {1};
static uint16_t day_bg, day_gr, day_sh, day_sea, day_seal;

static void set_daylight(int knob)
{
    if (knob < 0) knob = 0;
    if (knob > 100) knob = 100;
    if (sky_time == (uint8_t)knob)
        return;
    sky_time = (uint8_t)knob;
    weather_weights(knob, wx_w);
    float c[9] = {0};
    for (unsigned i = 0; i < WX_COUNT; ++i)
        for (unsigned k = 0; k < 9; ++k)
            c[k] += (float)weather_rgb[i][k] * wx_w[i];
    day_bg = swap16(RGB((uint8_t)(c[0] + .5f), (uint8_t)(c[1] + .5f), (uint8_t)(c[2] + .5f)));
    day_gr = swap16(RGB((uint8_t)(c[3] + .5f), (uint8_t)(c[4] + .5f), (uint8_t)(c[5] + .5f)));
    day_sh = swap16(RGB((uint8_t)(c[6] + .5f), (uint8_t)(c[7] + .5f), (uint8_t)(c[8] + .5f)));
    float w[6] = {0};
    for (unsigned i = 0; i < WX_COUNT; ++i)
        for (unsigned k = 0; k < 6; ++k)
            w[k] += (float)sea_rgb[i][k] * wx_w[i];
    day_sea = swap16(RGB((uint8_t)(w[0] + .5f), (uint8_t)(w[1] + .5f), (uint8_t)(w[2] + .5f)));
    day_seal = swap16(RGB((uint8_t)(w[3] + .5f), (uint8_t)(w[4] + .5f), (uint8_t)(w[5] + .5f)));
    night_mode = wx_w[WX_NIGHT] > .5f;
}

static uint16_t ink(int color)
{
    if (color == C_BG) return day_bg;
    if (color == C_GR) return day_gr;
    if (color == C_SH) return day_sh;
    if (color == C_SEA) return day_sea;
    if (color == C_SEAL) return day_seal;
    return ink_swapped[color];
}

static void fill_polygon(const float *xs, const float *ys, unsigned n, uint16_t swapped)
{
    /* Precompute non-horizontal edge spans and inverse slopes once (eliminates per-scanline float division). */
    float e_ylo[MAX_POINTS], e_yhi[MAX_POINTS], e_x[MAX_POINTS], e_dx[MAX_POINTS];
    unsigned ne = 0;
    float top = ys[0], bottom = ys[0];
    for (unsigned i = 0, j = n - 1u; i < n; j = i++) {
        float ya = ys[j], yb = ys[i];
        if (yb < top) top = yb;
        if (yb > bottom) bottom = yb;
        if (ya == yb)
            continue;
        if (ya < yb) {
            e_ylo[ne] = ya; e_yhi[ne] = yb;
            e_x[ne] = xs[j]; e_dx[ne] = (xs[i] - xs[j]) / (yb - ya);
        } else {
            e_ylo[ne] = yb; e_yhi[ne] = ya;
            e_x[ne] = xs[i]; e_dx[ne] = (xs[j] - xs[i]) / (ya - yb);
        }
        ++ne;
    }
    int y0 = (int)(top + .5f), y1 = (int)(bottom + .5f);
    if (y0 < 0) y0 = 0;
    if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
    for (int y = y0; y <= y1; ++y) {
        float sy = (float)y + .5f, cross[MAX_POINTS];
        unsigned count = 0;
        for (unsigned e = 0; e < ne; ++e) {
            if (e_ylo[e] <= sy && e_yhi[e] > sy) {
                float x = e_x[e] + (sy - e_ylo[e]) * e_dx[e];
                unsigned k = count++;
                while (k > 0 && cross[k - 1u] > x) {
                    cross[k] = cross[k - 1u];
                    --k;
                }
                cross[k] = x;
            }
        }
        uint16_t *row = &cv_px[y * SCREEN_W];
        for (unsigned i = 0; i + 1u < count; i += 2u) {
            int a = (int)(cross[i] + .5f), b = (int)(cross[i + 1u] + .5f);
            if (a < 0) a = 0;
            if (b > SCREEN_W) b = SCREEN_W;
            for (int x = a; x < b; ++x)
                row[x] = swapped;
        }
    }
}

/* Fill local points as one cut piece. shadow 1: a 4-pixel drop shadow and a bigger wobble. */
static void cut(const Xf *t, const float *pts, unsigned n, int color, int shadow)
{
    float xs[MAX_POINTS], ys[MAX_POINTS];
    if (n > MAX_POINTS) n = MAX_POINTS;
    uint32_t seed = ++shape_serial * 2654435761u + (paper_still ? 0u : paper_step * 40503u);
    float amount = shadow ? 1.6f : .8f;
    for (unsigned i = 0; i < n; ++i) {
        xf_apply(t, pts[2 * i], pts[2 * i + 1], &xs[i], &ys[i]);
        xs[i] += jitter(seed + i * 7u) * amount;
        ys[i] += jitter(seed + i * 7u + 3u) * amount;
    }
    if (shadow) {
        float sx[MAX_POINTS], sy[MAX_POINTS];
        for (unsigned i = 0; i < n; ++i) {
            sx[i] = xs[i] + 4.0f;
            sy[i] = ys[i] + 4.0f;
        }
        fill_polygon(sx, sy, n, ink(C_SH));
    }
    fill_polygon(xs, ys, n, ink(color));
}

static void ellipse(const Xf *t, float cx, float cy, float rx, float ry, int color, int shadow)
{
    float pts[2 * 28];
    float size = (fm_fabsf(rx * t->sx) + fm_fabsf(ry * t->sy)) * .5f;
    unsigned n = (unsigned)fm_clampf(size / 2.2f + 6.0f, 8.0f, 28.0f);
    float inv_n = 1.0f / (float)n;
    for (unsigned i = 0; i < n; ++i) {
        float a = (float)i * inv_n;
        pts[2 * i] = cx + fast_sin_turns(a + .25f) * rx;
        pts[2 * i + 1] = cy + fast_sin_turns(a) * ry;
    }
    cut(t, pts, n, color, shadow);
}

static void circle(const Xf *t, float cx, float cy, float r, int color, int shadow)
{
    ellipse(t, cx, cy, r, r, color, shadow);
}

static void rounded(const Xf *t, float x, float y, float w, float h, float r, int color, int shadow)
{
    float pts[2 * 16];
    float k = fm_minf(r, fm_minf(w, h) * .5f);
    const float corners[4][3] = {{x + w - k, y + k, -.25f}, {x + w - k, y + h - k, 0}, {x + k, y + h - k, .25f}, {x + k, y + k, .5f}};
    unsigned n = 0;
    for (unsigned c = 0; c < 4; ++c)
        for (unsigned j = 0; j < 4; ++j) {
            float a = corners[c][2] + (float)j * (1.0f / 12.0f);
            pts[2 * n] = corners[c][0] + fast_sin_turns(a + .25f) * k;
            pts[2 * n + 1] = corners[c][1] + fast_sin_turns(a) * k;
            ++n;
        }
    cut(t, pts, n, color, shadow);
}

static void poly(const Xf *t, const float *pts, unsigned n, int color, int shadow) { cut(t, pts, n, color, shadow); }

/* A thick stroke: a quad with rounded ends. */
static void stroke(const Xf *t, float x0, float y0, float x1, float y1, float width, int color)
{
    float dx = x1 - x0, dy = y1 - y0, len = fm_sqrtf(dx * dx + dy * dy);
    if (len < .01f)
        len = .01f;
    float nx = -dy / len * width * .5f, ny = dx / len * width * .5f;
    float pts[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    cut(t, pts, 4, color, 0);
    if (width * t->sx > 2.5f) {
        ellipse(t, x0, y0, width * .5f, width * .5f, color, 0);
        ellipse(t, x1, y1, width * .5f, width * .5f, color, 0);
    }
}

static void star_shape(const Xf *t, float cx, float cy, float r1, float r2, unsigned points, float turn, int color, int shadow)
{
    float pts[2 * 20];
    if (points > 10u) points = 10u;
    float inv_2p = 1.0f / (float)(points * 2u);
    for (unsigned i = 0; i < points * 2u; ++i) {
        float r = (i & 1u) ? r2 : r1, a = turn - .25f + (float)i * inv_2p;
        pts[2 * i] = cx + fast_sin_turns(a + .25f) * r;
        pts[2 * i + 1] = cy + fast_sin_turns(a) * r;
    }
    cut(t, pts, points * 2u, color, shadow);
}

static void text_center(int cx, int cy, const felucca_font_t *font, const char *s, int color)
{
    cv_text(cx - text_w(font, s) / 2, cy - font->h / 2, font, s, paper_rgb[color]);
}

/* A speech bubble or banner: a cut-paper card with a word on it. */
static void word_card(float cx, float cy, float scale, const char *word, int paper, int inkc)
{
    const felucca_font_t *font = text_w(&FONT_L, word) < 170 ? &FONT_L : &FONT_M;
    float w = (float)text_w(font, word) + 26.0f, h = (float)font->h + 12.0f;
    Xf t = xf(cx, cy, scale, scale, 0);
    rounded(&t, -w * .5f, -h * .5f, w, h, h * .5f, paper, 1);
    if (scale > .55f)
        text_center((int)cx, (int)cy + 1, font, word, inkc);
}
