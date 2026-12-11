/* Instruments, drum kits and the song star. Local units centred on the object, about 200 wide. */

static const char *const instrument_names[INST_COUNT] = {
    "PIANO", "GUITAR", "BANJO", "VIOLIN", "XYLOPHONE", "FLUTE", "TRUMPET", "MUSIC BOX",
    "SAXOPHONE", "BASS", "ELECTRIC GUITAR", "CLARINET",
};
static const char *const kit_names[KIT_COUNT] = {
    "TOY DRUMS", "BONGOS", "POTS AND PANS", "BODY BAND", "ROCK DRUMS", "MARCHING BAND", "STEEL DRUM", "LATIN DRUMS",
};
static const char *const kit_words[KIT_COUNT][5] = {
    {"BOOM!", "TAP!", "DOOM!", "POP!", "CRASH!"},
    {"DUM!", "DOO!", "BONG!", "CLONK!", "SHAKA!"},
    {"BONG!", "CLANG!", "CRASH!", "TING!", "TINK!"},
    {"STOMP!", "CLAP!", "SNAP!", "POP!", "TOK!"},
    {"BOOM!", "CRACK!", "TSS!", "DOOM!", "CRASH!"},
    {"BOOM!", "RAT-A-TAT!", "CLICK!", "CRASH!", "TING!"},
    {"PLINK!", "PLINK!", "PLINK!", "PLINK!", "PLINK!"},
    {"TUM!", "SLAP!", "CLONK!", "SHAKA!", "JINGLE!"},
};
static const uint8_t bar_colors[8] = {C_RED, C_ORANGE, C_YELLOW, C_GREEN, C_BLUE, C_PURPLE, C_PINK, C_RED};

static void draw_xylophone(const Xf *t, const float *bars, float lift)
{
    stroke(t, -98, -30, 98, -22, 7, C_DARK);
    stroke(t, -98, 30, 98, 22, 7, C_DARK);
    stroke(t, -92, 30, -100, 62, 5, C_DARK);
    stroke(t, 92, 22, 100, 62, 5, C_DARK);
    for (unsigned i = 0; i < 8; ++i) {
        float e = bars[i], h = 96.0f - (float)i * 7.0f, bx = -94.0f + (float)i * 24.0f, by = -h * .5f - e * 8.0f;
        rounded(t, bx, by, 19, h, 5, bar_colors[i], 1);
        if (e > .25f)
            rounded(t, bx + 4, by + 5, 4, h - 10, 2, C_LIGHT, 0);
        circle(t, bx + 9.5f, -28.0f + (float)i, 2.4f, C_DARK, 0);
        circle(t, bx + 9.5f, 28.0f - (float)i, 2.4f, C_DARK, 0);
    }
    (void)lift;
}

static void draw_piano(const Xf *t, const float *bars)
{
    rounded(t, -96, -40, 192, 80, 10, C_RED, 1);
    rounded(t, -88, -58, 176, 24, 8, C_RED, 1);
    rounded(t, -84, -10, 168, 44, 4, C_DARK, 0);
    for (unsigned i = 0; i < 8; ++i) {
        float e = bars[i];
        rounded(t, -82.0f + (float)i * 20.75f, -8.0f + e * 5.0f, 19, 40, 3, e > .25f ? C_CREAM : C_LIGHT, 0);
    }
    static const uint8_t has_black[8] = {1, 1, 0, 1, 1, 1, 0, 0};
    for (unsigned i = 0; i < 7; ++i)
        if (has_black[i])
            rounded(t, -68.0f + (float)i * 20.75f, -8, 12, 24, 2, C_DARK, 0);
    rounded(t, -86, 40, 12, 26, 3, C_DARK, 1);
    rounded(t, 74, 40, 12, 26, 3, C_DARK, 1);
    circle(t, 0, -46, 6, C_YELLOW, 0);
}

static void draw_guitar(const Xf *t, const float *bars, int banjo, float any)
{
    float tilt_neck[8] = {-20, -14, 96, -24, 96, -6, -20, 6};
    poly(t, tilt_neck, 4, C_BROWN, 1);
    rounded(t, 92, -30, 26, 30, 6, C_DARK, 1);
    if (banjo) {
        circle(t, -40, 0, 56, C_GREY, 1);
        circle(t, -40, 0, 48, C_LIGHT, 0);
        rounded(t, -48, 24, 16, 8, 3, C_BROWN, 0);
    } else {
        ellipse(t, -62, 0, 46, 48, C_ORANGE, 1);
        ellipse(t, -14, 0, 34, 36, C_ORANGE, 1);
        circle(t, -30, 0, 14, C_DARK, 0);
        rounded(t, -78, -20, 8, 40, 3, C_BROWN, 0);
    }
    for (unsigned i = 0; i < 4; ++i) {
        float y = -9.0f + (float)i * 6.0f, wig = bars[i * 2] + bars[i * 2 + 1];
        float off = wig > .05f ? fm_sin_turns((float)paper_step * .37f + (float)i * .2f) * 3.0f * fm_minf(1.0f, wig) : 0;
        stroke(t, -74, y, -30, y + off, 1.5f, C_LIGHT);
        stroke(t, -30, y + off, 100, y * .6f - 12.0f + (float)i, 1.5f, C_LIGHT);
    }
    (void)any;
}

static void draw_violin(const Xf *t, float any, float held, float time)
{
    Xf v = xf_child(t, -10, 0, -.35f);
    rounded(&v, -8, -100, 16, 70, 5, C_DARK, 1);
    ellipse(&v, 0, 10, 40, 34, C_BROWN, 1);
    ellipse(&v, 0, -30, 32, 28, C_BROWN, 1);
    ellipse(&v, 0, -8, 24, 12, C_BROWN, 0);
    stroke(&v, -12, -14, -14, 4, 3, C_DARK);
    stroke(&v, 12, -14, 14, 4, 3, C_DARK);
    rounded(&v, -12, 22, 24, 8, 3, C_DARK, 0);
    float saw_x = fm_sin_turns(time * (held > .1f ? 1.4f : .3f)) * (20.0f + 30.0f * any);
    Xf bow = xf_child(t, 20 + saw_x, -10, .45f);
    stroke(&bow, -90, 0, 90, 0, 4, C_WOOD);
    stroke(&bow, -84, 6, 84, 6, 2, C_LIGHT);
}

static void draw_flute(const Xf *t, const float *bars)
{
    Xf f = xf_child(t, 0, 0, -.12f);
    rounded(&f, -100, -11, 200, 22, 10, C_GREY, 1);
    rounded(&f, -100, -11, 26, 22, 8, C_DGREY, 0);
    for (unsigned i = 0; i < 6; ++i)
        circle(&f, -40.0f + (float)i * 22.0f, 0, bars[i] > .3f ? 7 : 5, bars[i] > .3f ? C_LIGHT : C_DARK, 0);
}

static void draw_trumpet(const Xf *t, float any)
{
    float bell[8] = {40, -10, 96, -42 - any * 6, 96, 42 + any * 6, 40, 10};
    rounded(t, -96, -9, 140, 18, 8, C_YELLOW, 1);
    rounded(t, -60, 10, 90, 34, 16, C_YELLOW, 1);
    rounded(t, -50, 18, 70, 18, 9, C_BG, 0);
    poly(t, bell, 4, C_GOLD, 1);
    ellipse(t, 96, 0, 10, 42 + any * 6, C_ORANGE, 0);
    for (unsigned i = 0; i < 3; ++i) {
        rounded(t, -40.0f + (float)i * 22.0f, -34, 12, 26, 3, C_GOLD, 1);
        circle(t, -34.0f + (float)i * 22.0f, -36, 8, C_LIGHT, 0);
    }
    rounded(t, -106, -6, 14, 12, 4, C_DGREY, 0);
}

/* electric guitar (style 0) and bass (style 1): solid bodies with pickups */
static void draw_electric(const Xf *t, const float *bars, int bass, float any)
{
    float neck_end = bass ? 110.0f : 96.0f;
    float neck[8] = {-20, -10, neck_end, -16, neck_end, -2, -20, 6};
    poly(t, neck, 4, C_WOOD, 1);
    rounded(t, neck_end - 4, -24, 22, 26, 5, C_DARK, 1);
    int body = bass ? C_BLUE : C_RED;
    ellipse(t, -58, 8, 44, 40, body, 1);
    ellipse(t, -22, -4, 30, 28, body, 1);
    ellipse(t, -36, -30, 14, 18, body, 1);
    rounded(t, -66, -14, 10, 28, 2, C_DARK, 0);
    if (!bass)
        rounded(t, -46, -14, 10, 28, 2, C_DARK, 0);
    rounded(t, -86, -10, 8, 20, 2, C_LIGHT, 0);
    for (unsigned i = 0; i < 4; ++i) {
        float y = -7.0f + (float)i * (bass ? 4.5f : 4.0f), wig = bars[i * 2] + bars[i * 2 + 1];
        float off = wig > .05f ? fm_sin_turns((float)paper_step * .37f + (float)i * .2f) * 3.0f * fm_minf(1.0f, wig) : 0;
        stroke(t, -84, y, -40, y + off, bass ? 2.0f : 1.4f, C_LIGHT);
        stroke(t, -40, y + off, neck_end, y * .5f - 9.0f + (float)i, bass ? 2.0f : 1.4f, C_LIGHT);
    }
    if (!bass && any > .3f)
        for (unsigned i = 0; i < 3; ++i)            /* amp zaps */
            stroke(t, 40.0f + (float)i * 14.0f, 40, 48.0f + (float)i * 14.0f, 54.0f + any * 6.0f, 3, C_YELLOW);
}

static void draw_sax(const Xf *t, const float *bars, float any)
{
    Xf x = xf_child(t, 0, 0, .25f);
    rounded(&x, -14, -96, 28, 120, 12, C_GOLD, 1);             /* body */
    ellipse(&x, 18, 34, 34, 24, C_GOLD, 1);                    /* the U-bend */
    float bell[8] = {30, 10, 70, -40 - any * 6, 96, -26 - any * 6, 50, 30};
    poly(&x, bell, 4, C_YELLOW, 1);
    ellipse(&x, 84, -34 - any * 6, 16, 8, C_ORANGE, 0);
    stroke(&x, -4, -96, -26, -118, 6, C_DGREY);                /* neck and mouthpiece */
    for (unsigned i = 0; i < 5; ++i)
        circle(&x, 0, -70.0f + (float)i * 18.0f, bars[i] > .3f ? 7 : 5.5f, bars[i] > .3f ? C_LIGHT : C_CREAM, 0);
}

/* clarinet: a long black wooden tube held at a slant, silver keys, a flared bell */
static void draw_clarinet(const Xf *t, const float *bars, float any)
{
    Xf c = xf_child(t, 0, 0, -.5f);
    rounded(&c, -100, -9, 24, 18, 6, C_DGREY, 1);
    rounded(&c, -80, -10, 160, 20, 8, C_DARK, 1);
    const float bell[8] = {76, -10, 104, -26 - any * 4, 104, 26 + any * 4, 76, 10};
    poly(&c, bell, 4, C_DARK, 1);
    ellipse(&c, 104, 0, 6, 26 + any * 4, C_DGREY, 0);
    for (int i = 0; i < 4; ++i)
        rounded(&c, -66.0f + (float)i * 40.0f, -11, 6, 22, 2, C_GREY, 0);
    for (int i = 0; i < 6; ++i)
        circle(&c, -50.0f + (float)i * 22.0f, 0, 4.5f + bars[i] * 2.0f, bars[i] > .2f ? C_YELLOW : C_LIGHT, 0);
    rounded(&c, -112, -4, 14, 8, 3, C_TAN, 0);
}

static void draw_musicbox(const Xf *t, float any, float time)
{
    rounded(t, -80, 0, 160, 60, 8, C_PINK, 1);
    rounded(t, -86, -10, 172, 16, 6, C_RED, 1);
    rounded(t, -30, 20, 60, 22, 6, C_LIGHT, 0);
    circle(t, 0, 31, 5, C_PINK, 0);
    stroke(t, 86, 30, 104, 30 + fm_sin_turns(time * .5f) * 10, 4, C_GOLD);
    float spin = fm_sin_turns(time * (.15f + .6f * any));
    Xf d = xf(t->x, t->y, t->sx * (.6f + .4f * fm_fabsf(spin)), t->sy, t->rot);
    stroke(&d, 0, -10, 0, -50, 5, C_PINK);
    float tutu[8] = {-26, -42, 26, -42, 14, -56, -14, -56};
    poly(&d, tutu, 4, C_PINK, 1);
    rounded(&d, -7, -80, 14, 26, 5, C_PURPLE, 0);
    stroke(&d, -6, -74, -24, -94, 3, C_CREAM);
    stroke(&d, 6, -74, 24, -94, 3, C_CREAM);
    circle(&d, 0, -88, 9, C_CREAM, 1);
    circle(&d, 0, -97, 5, C_BROWN, 0);
}

static void draw_instrument(const Xf *t, int idx, const float *bars, float any, float held, float time)
{
    switch (idx) {
    case INST_PIANO: draw_piano(t, bars); break;
    case INST_GUITAR: draw_guitar(t, bars, 0, any); break;
    case INST_BANJO: draw_guitar(t, bars, 1, any); break;
    case INST_VIOLIN: draw_violin(t, any, held, time); break;
    case INST_XYLO: draw_xylophone(t, bars, any); break;
    case INST_FLUTE: draw_flute(t, bars); break;
    case INST_TRUMPET: draw_trumpet(t, any); break;
    case INST_SAX: draw_sax(t, bars, any); break;
    case INST_BASS: draw_electric(t, bars, 1, any); break;
    case INST_EGUITAR: draw_electric(t, bars, 0, any); break;
    case INST_CLARINET: draw_clarinet(t, bars, any); break;
    default: draw_musicbox(t, any, time); break;
    }
}

/* ---- drum kits: five pieces, low keys on the left of the keyboard play piece 0 ---- */

static const float kit_pos[5][2] = {{0, 26}, {-61, 16}, {-38, -36}, {38, -36}, {85, -52}};

static void drum_body(const Xf *t, float cx, float cy, float w, float h, float e, int shell, int head)
{
    rounded(t, cx - w * .5f, cy + e * 3, w, h - e * 3, 4, shell, 1);
    ellipse(t, cx, cy + e * 3, w * .5f, 8 - e * 2, head, 1);
}

static void kit_piece(const Xf *t, int kit, int slot, float e, float time)
{
    float x = kit_pos[slot][0], y = kit_pos[slot][1];
    /* silly: each drum jumps right off the floor and tips when it is hit */
    float silly = knob_silly > 25 ? (float)(knob_silly - 25) * (1.0f / 75.0f) : 0;
    float wob = silly * e * .35f * (slot & 1 ? 1.0f : -1.0f);
    Xf p = xf_child(t, x, y - e * 6 * (1.0f + 5.0f * silly), wob);
    switch (kit) {
    case KIT_TOY:
        if (slot == 0) {
            float r = 46 * (1 - .08f * e);
            ellipse(&p, 0, 0, r * (1 + .06f * e), r, C_RED, 1);
            circle(&p, 0, 0, r * .72f, C_LIGHT, 0);
            circle(&p, 0, 0, 10, C_YELLOW, 0);
        } else if (slot == 4) {
            stroke(t, x, y, x, y + 118, 4, C_DARK);
            Xf c = xf_child(t, x, y + e * 3, -.18f + fm_sin_turns(time * 3.0f) * .25f * e);
            ellipse(&c, 0, 0, 32, 6 - e * 2, C_YELLOW, 1);
        } else {
            drum_body(&p, 0, 0, slot == 1 ? 62 : 42, 22, e, C_BLUE, C_LIGHT);
        }
        break;
    case KIT_BONGO:
        if (slot < 3) {
            float w = slot == 2 ? 30 : 40, h = slot == 2 ? 26 : 50;
            drum_body(&p, slot == 2 ? -16 : 0, -h * .4f, w, h, e, slot == 2 ? C_WOOD : C_ORANGE, C_CREAM);
            if (slot == 2)
                drum_body(&p, 18, -h * .4f, w * .8f, h, e, C_WOOD, C_CREAM);
        } else if (slot == 3) {
            float bell[8] = {-14, -18, 14, -18, 20, 14, -20, 14};
            poly(&p, bell, 4, C_GREY, 1);
            rounded(&p, -6, -26, 12, 10, 3, C_DGREY, 0);
        } else {
            Xf s = xf_child(t, x, y, fm_sin_turns(time * 4.0f) * .5f * e);
            ellipse(&s, 0, 0, 14, 22, C_YELLOW, 1);
            rounded(&s, -3, -40, 6, 22, 3, C_BROWN, 0);
        }
        break;
    case KIT_POTS:
        if (slot == 0) {
            rounded(&p, -40, -26, 80, 56, 8, C_GREY, 1);
            rounded(&p, -52, -20, 14, 8, 3, C_DGREY, 0);
            rounded(&p, 38, -20, 14, 8, 3, C_DGREY, 0);
            ellipse(&p, 0, -26, 40, 7, C_DGREY, 0);
        } else if (slot == 1) {
            circle(&p, 0, 0, 24, C_DGREY, 1);
            circle(&p, 0, 0, 18, C_DARK, 0);
            stroke(&p, 20, 6, 50, 18, 7, C_BROWN);
        } else if (slot == 2) {
            ellipse(&p, 0, 0, 28, 10, C_GREY, 1);
            circle(&p, 0, -10, 5, C_DARK, 0);
        } else if (slot == 3) {
            stroke(&p, -24, 14, 10, -10, 4, C_GREY);
            ellipse(&p, 14, -14, 9, 6, C_GREY, 1);
        } else {
            rounded(&p, -14, -10, 28, 28, 5, C_BLUE, 1);
            stroke(&p, 14, -2, 22, 8, 4, C_BLUE);
        }
        break;
    case KIT_BODY:
        if (slot == 0) {
            rounded(&p, -34, -6, 64, 30, 14, C_RED, 1);
            rounded(&p, -34, 18, 64, 8, 4, C_LIGHT, 0);
        } else if (slot == 1) {
            Xf l = xf_child(&p, -12 + e * 8, 0, .3f), r = xf_child(&p, 12 - e * 8, 0, -.3f);
            ellipse(&l, 0, 0, 13, 22, C_TAN, 1);
            ellipse(&r, 0, 0, 13, 22, C_TAN, 1);
        } else if (slot == 2) {
            ellipse(&p, 0, 0, 18, 20, C_TAN, 1);
            ellipse(&p, -4, -22, 6, 10, C_TAN, 1);
            if (e > .2f) star_shape(&p, 18, -26, 10, 4, 4, 0, C_YELLOW, 0);
        } else if (slot == 3) {
            circle(&p, 0, 0, 24, C_CREAM, 1);
            ellipse(&p, 0, 6, 10 + e * 4, 6 + e * 8, C_RED, 0);
            eyes(&p, -9, 9, -8, 3, &(Pose){0});
        } else {
            circle(&p, 0, 0, 22, C_CREAM, 1);
            circle(&p, -10, 6, 6, C_PINK, 0);
            circle(&p, 10, 6, 6, C_PINK, 0);
        }
        break;
    case KIT_ROCK:
        if (slot == 0) {                       /* kick drum, front head facing us */
            float r = 48 * (1 - .08f * e);
            ellipse(&p, 0, 0, r * (1 + .06f * e), r, C_DARK, 1);
            circle(&p, 0, 0, r * .78f, C_LIGHT, 0);
            star_shape(&p, 0, 0, 16, 7, 5, 0, C_RED, 0);
        } else if (slot == 1) {                /* snare */
            drum_body(&p, 0, 0, 56, 20, e, C_GREY, C_LIGHT);
        } else if (slot == 2) {                /* hi-hat: the top cymbal drops onto the bottom */
            stroke(t, x, y, x, y + 70, 3, C_DARK);
            ellipse(&p, 0, 4, 26, 5, C_GOLD, 1);
            ellipse(&p, 0, -4 + e * 6, 26, 5, C_YELLOW, 1);
        } else if (slot == 3) {                /* tom */
            drum_body(&p, 0, 0, 44, 24, e, C_RED, C_LIGHT);
        } else {                               /* crash */
            stroke(t, x, y, x, y + 118, 4, C_DARK);
            Xf c = xf_child(t, x, y + e * 3, -.18f + fm_sin_turns(time * 3.0f) * .25f * e);
            ellipse(&c, 0, 0, 34, 6 - e * 2, C_YELLOW, 1);
        }
        break;
    case KIT_MARCH:
        if (slot == 0) {
            circle(&p, 0, 0, 48, C_RED, 1);
            circle(&p, 0, 0, 40, C_LIGHT, 0);
            star_shape(&p, 0, 0, 18, 8, 5, 0, C_BLUE, 0);
        } else if (slot < 3) {
            drum_body(&p, 0, 0, 46, 26, e, C_BLUE, C_LIGHT);
            stroke(&p, -23, 6, 0, 26, 2, C_YELLOW);
            stroke(&p, 0, 26, 23, 6, 2, C_YELLOW);
        } else if (slot == 3) {
            Xf l = xf_child(&p, -10 - e * 10, 0, .2f), r = xf_child(&p, 10 + e * 10, 0, -.2f);
            ellipse(&l, 0, 0, 8, 26, C_YELLOW, 1);
            ellipse(&r, 0, 0, 8, 26, C_YELLOW, 1);
        } else {
            float tri[6] = {0, -26, 24, 18, -24, 18};
            poly(&p, tri, 3, C_GREY, 1);
            float hole[6] = {0, -14, 14, 12, -14, 12};
            poly(&p, hole, 3, C_BG, 0);
        }
        break;
    case KIT_LATIN:
        if (slot < 2) {                        /* two tall congas */
            float h = slot == 0 ? 74 : 62, w = slot == 0 ? 42 : 36;
            drum_body(&p, 0, -h * .45f, w, h, e, slot == 0 ? C_WOOD : C_ORANGE, C_CREAM);
            stroke(&p, -w * .5f, -h * .1f, w * .5f, -h * .1f, 3, C_DARK);
        } else if (slot == 2) {                /* cowbell */
            float bell[8] = {-14, -18, 14, -18, 20, 14, -20, 14};
            Xf b = xf_child(t, x, y, fm_sin_turns(time * 6.0f) * .2f * e);
            poly(&b, bell, 4, C_GREY, 1);
            rounded(&b, -6, -26, 12, 10, 3, C_DGREY, 0);
        } else if (slot == 3) {                /* shaker */
            Xf s = xf_child(t, x, y, fm_sin_turns(time * 4.0f) * .5f * e);
            ellipse(&s, 0, 0, 14, 22, C_RED, 1);
            rounded(&s, -3, -40, 6, 22, 3, C_BROWN, 0);
        } else {                               /* tambourine, jingles spin when hit */
            Xf r = xf_child(t, x, y - e * 6, e * .5f);
            circle(&r, 0, 0, 26, C_WOOD, 1);
            circle(&r, 0, 0, 19, C_CREAM, 0);
            for (unsigned i = 0; i < 6; ++i) {
                float a = (float)i / 6.0f;
                circle(&r, fm_sin_turns(a + .25f) * 23, fm_sin_turns(a) * 23, 4, C_GREY, 0);
            }
        }
        break;
    default:
        break;
    }
}

static void draw_kit(const Xf *t, int kit, const float *slots, const float *keys27, float time)
{
    if (kit == KIT_STEEL) {
        ellipse(t, 0, 30, 100, 26, C_DGREY, 1);
        ellipse(t, 0, 0, 100, 40, C_GREY, 1);
        ellipse(t, 0, 0, 88, 32, C_LIGHT, 0);
        for (unsigned i = 0; i < 9; ++i) {
            float a = (float)i / 9.0f;
            float e = fm_maxf(keys27[i * 3], fm_maxf(keys27[i * 3 + 1], keys27[i * 3 + 2]));
            ellipse(t, fm_sin_turns(a + .25f) * 60, fm_sin_turns(a) * 20, 14 + e * 4, 6 + e * 2, e > .2f ? C_YELLOW : C_CREAM, 0);
        }
        circle(t, 0, 0, 12, C_CREAM, 0);
        stroke(t, -70, 40, -76, 90, 4, C_DARK);
        stroke(t, 70, 40, 76, 90, 4, C_DARK);
        return;
    }
    if (kit == KIT_TOY || kit == KIT_MARCH || kit == KIT_ROCK) {
        stroke(t, -60, 26, -70, 66, 4, C_DARK);
        stroke(t, -60, 26, -50, 66, 4, C_DARK);
    }
    static const uint8_t order[5] = {4, 2, 3, 1, 0};
    const uint8_t *o = order;
    for (unsigned i = 0; i < 5; ++i)
        kit_piece(t, kit, o[i], slots[o[i]], time);
}

static void draw_star(const Xf *t, float wiggle, const Pose *p)
{
    Xf s = xf_child(t, 0, 0, wiggle);
    star_shape(&s, 0, 0, 52, 23, 5, 0, C_YELLOW, 1);
    eyes(&s, -10, 10, -6, 4, p);
    if (p->mouth > .2f)
        ellipse(&s, 0, 8, 6, 4 + 4 * p->mouth, C_DARK, 0);
    else {
        stroke(&s, -8, 6, 0, 10, 3, C_DARK);
        stroke(&s, 0, 10, 8, 6, 3, C_DARK);
    }
    circle(&s, -19, 4, 4, C_PINK, 0);
    circle(&s, 19, 4, 4, C_PINK, 0);
}

/* A picture for each song, centred on (0, 0) and about the star's size. */
static void draw_song_picture(const Xf *t, int song_idx, float wiggle, const Pose *p)
{
    switch (song_idx) {
    case 1: {           /* Mary's Lamb: the little red schoolhouse the lamb followed her to */
        Xf s = xf_child(t, 0, 6, wiggle * .4f);
        rounded(&s, -10, -78, 20, 26, 3, C_LIGHT, 1);
        const float belfry[6] = {-15, -78, 15, -78, 0, -94};
        poly(&s, belfry, 3, C_DGREY, 0);
        circle(&s, wiggle * 20.0f, -66, 5, C_GOLD, 0);
        const float roof[6] = {-60, -18, 60, -18, 0, -58};
        poly(&s, roof, 3, C_DGREY, 1);
        rounded(&s, -50, -20, 100, 56, 3, C_RED, 1);
        rounded(&s, -12, 6, 24, 30, 3, C_BROWN, 0);
        circle(&s, 6, 22, 2, C_GOLD, 0);
        rounded(&s, -42, -10, 20, 18, 2, C_SKY2, 0);
        rounded(&s, 22, -10, 20, 18, 2, C_SKY2, 0);
        eyes(&s, -8, 8, -30, 3.5f, p);
        mouth(&s, 0, -22, 8, p);
        break;
    }
    case 2: {           /* Old MacDonald's farm: a red barn and a silo */
        Xf s = xf_child(t, 0, 6, wiggle * .4f);
        rounded(&s, 34, -52, 30, 88, 12, C_GREY, 1);
        rounded(&s, 34, -52, 30, 14, 12, C_DGREY, 0);
        const float barn[10] = {-56, 36, -56, -14, -6, -54, 44, -14, 44, 36};
        poly(&s, barn, 5, C_RED, 1);
        const float trim[8] = {-60, -12, -6, -58, -6, -50, -60, -4};
        poly(&s, trim, 4, C_LIGHT, 0);
        const float trim2[8] = {-6, -58, 48, -12, 48, -4, -6, -50};
        poly(&s, trim2, 4, C_LIGHT, 0);
        rounded(&s, -30, 4, 36, 32, 2, C_LIGHT, 0);
        rounded(&s, -27, 7, 30, 26, 1, C_RED, 0);
        stroke(&s, -27, 7, 3, 33, 3, C_LIGHT);
        stroke(&s, 3, 7, -27, 33, 3, C_LIGHT);
        rounded(&s, -16, -30, 20, 16, 2, C_GOLD, 0);
        eyes(&s, -18, 6, -8, 3.5f, p);
        break;
    }
    case 3: {           /* Row Your Boat: a little wooden rowing boat with two oars */
        Xf s = xf_child(t, 0, 6, wiggle * 1.2f);
        float row = fm_sin_turns(p->t * .6f) * .35f;
        const float hull[12] = {-62, -8, 62, -8, 56, 8, 36, 26, -36, 26, -56, 8};
        poly(&s, hull, 6, C_WOOD, 1);
        stroke(&s, -54, 4, 54, 4, 2.5f, C_BROWN);
        stroke(&s, -42, 16, 42, 16, 2.5f, C_BROWN);
        rounded(&s, -64, -12, 128, 7, 3, C_TAN, 0);
        for (int side = -1; side <= 1; side += 2) {     /* oars out over the sides, dipping as they row */
            Xf o = xf_child(&s, (float)side * 30.0f, -10, -(float)side * (1.15f + row));
            stroke(&o, 0, -10, 0, 58, 4, C_BROWN);
            ellipse(&o, 0, 60, 6, 12, C_BROWN, 1);
        }
        eyes(&s, -14, 14, 6, 4, p);
        mouth(&s, 0, 15, 9, p);
        for (int i = 0; i < 3; ++i)
            ellipse(t, -40.0f + (float)i * 40.0f + wiggle * 30.0f, 40, 22, 6, C_BLUE, 0);
        break;
    }
    case 4: {           /* a birthday cake with one candle */
        Xf s = xf_child(t, 0, 4, wiggle * .5f);
        rounded(&s, -46, -6, 92, 44, 8, C_PINK, 1);
        rounded(&s, -48, -14, 96, 16, 7, C_LIGHT, 0);
        for (int i = 0; i < 5; ++i)
            circle(&s, -36.0f + (float)i * 18.0f, 3.0f + (float)(i & 1) * 3.0f, 5, C_LIGHT, 0);
        rounded(&s, -48, 30, 96, 8, 3, C_CREAM, 0);
        rounded(&s, -4, -44, 8, 32, 3, C_BLUE, 1);
        float f = 1.0f + wiggle * 2.0f;
        ellipse(&s, wiggle * 10.0f, -52, 6, 9 * f, C_YELLOW, 0);
        ellipse(&s, wiggle * 10.0f, -50, 3, 5 * f, C_ORANGE, 0);
        eyes(&s, -12, 12, 16, 4, p);
        mouth(&s, 0, 25, 10, p);
        break;
    }
    case 5: {           /* London Bridge: two towers and a deck over water */
        Xf s = xf_child(t, 0, 0, wiggle * .3f);
        for (int side = -1; side <= 1; side += 2) {
            float x = (float)side * 36.0f;
            rounded(&s, x - 10, -40, 20, 74, 3, C_GREY, 1);
            const float roof[6] = {x - 12, -40, x + 12, -40, x, -58};
            poly(&s, roof, 3, C_DGREY, 0);
            rounded(&s, x - 4, -28, 8, 12, 3, C_DARK, 0);
            stroke(&s, x, -38, x + (float)side * 24.0f, 6, 2.5f, C_BLUE);
        }
        stroke(&s, -36, -20, 36, -20, 4, C_BLUE);
        rounded(&s, -62, 4, 124, 10, 3, C_DGREY, 1);
        for (int i = 0; i < 3; ++i)
            ellipse(t, -40.0f + (float)i * 40.0f - wiggle * 30.0f, 40, 22, 5, C_BLUE, 0);
        break;
    }
    case 6: {           /* Frère Jacques' morning bell, swinging */
        Xf s = xf_child(t, 0, -40, wiggle * 4.0f);
        const float bell[16] = {-14, 0, 14, 0, 22, 18, 26, 48, 42, 66, -42, 66, -26, 48, -22, 18};
        circle(&s, 0, -4, 7, C_DGREY, 0);
        circle(&s, -wiggle * 40.0f, 72, 9, C_BROWN, 1);
        poly(&s, bell, 8, C_GOLD, 1);
        rounded(&s, -42, 60, 84, 8, 3, C_YELLOW, 0);
        eyes(&s, -10, 10, 32, 4, p);
        mouth(&s, 0, 45, 10, p);
        break;
    }
    case 7: {           /* the itsy bitsy spider on its thread */
        Xf s = xf_child(t, 0, wiggle * 20.0f, 0);
        stroke(t, 0, -90, 0, wiggle * 20.0f - 10.0f, 2, C_LIGHT);
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < 4; ++i) {
                float sx = (float)side, y = -12.0f + (float)i * 9.0f, kick = (i & 1) ? wiggle * 30.0f : -wiggle * 30.0f;
                stroke(&s, sx * 18.0f, y, sx * 38.0f, y - 12.0f + kick, 4, C_DARK);
                stroke(&s, sx * 38.0f, y - 12.0f + kick, sx * 50.0f, y + 10.0f + kick, 4, C_DARK);
            }
        circle(&s, 0, 4, 26, C_PURPLE, 1);
        eyes(&s, -9, 9, -2, 5, p);
        mouth(&s, 0, 12, 10, p);
        circle(&s, -17, 8, 4, C_PINK, 0);
        circle(&s, 17, 8, 4, C_PINK, 0);
        break;
    }
    case 8: {           /* Jingle Bells: two golden sleigh bells on a red bow */
        Xf s = xf_child(t, 0, -6, wiggle * 1.5f);
        for (int side = -1; side <= 1; side += 2) {
            float sx = (float)side;
            Xf b = xf_child(&s, sx * 26.0f, 14, sx * (.25f + wiggle * 2.0f));
            circle(&b, 0, 0, 26, C_GOLD, 1);
            stroke(&b, -22, -12, 22, -12, 3, C_YELLOW);
            circle(&b, 0, 20, 4, C_DARK, 0);
        }
        const float bow_l[6] = {0, -30, -30, -48, -30, -14};
        const float bow_r[6] = {0, -30, 30, -48, 30, -14};
        poly(&s, bow_l, 3, C_RED, 1);
        poly(&s, bow_r, 3, C_RED, 1);
        circle(&s, 0, -30, 7, C_RED, 0);
        eyes(&s, -34, -18, 10, 3.5f, p);
        eyes(&s, 18, 34, 10, 3.5f, p);
        mouth(&s, -26, 22, 8, p);
        mouth(&s, 26, 22, 8, p);
        break;
    }
    case 9: {           /* Deck the Halls: a holly wreath with a red bow */
        Xf s = xf_child(t, 0, 0, wiggle * .6f);
        for (int i = 0; i < 12; ++i) {
            float a = (float)i / 12.0f, c = fm_sin_turns(a + .25f), d = fm_sin_turns(a);
            Xf l = xf_child(&s, c * 44.0f, d * 44.0f, a * 6.2831853f);
            ellipse(&l, 0, 0, 10, 18, (i & 1) ? C_GREEN : C_DGREEN, i == 0);
        }
        for (int i = 0; i < 6; ++i) {
            float a = (float)i / 6.0f + .08f;
            circle(&s, fm_sin_turns(a + .25f) * 44.0f, fm_sin_turns(a) * 44.0f, 5, C_RED, 0);
        }
        const float bow_l[6] = {0, 44, -24, 30, -24, 58};
        const float bow_r[6] = {0, 44, 24, 30, 24, 58};
        poly(&s, bow_l, 3, C_RED, 0);
        poly(&s, bow_r, 3, C_RED, 0);
        circle(&s, 0, 44, 6, C_RED, 0);
        eyes(&s, -10, 10, -6, 4, p);
        mouth(&s, 0, 8, 10, p);
        break;
    }
    case 10: {          /* We Wish You a Merry Christmas: a Christmas tree with a star on top */
        Xf s = xf_child(t, 0, 4, wiggle * .5f);
        rounded(&s, -9, 36, 18, 18, 2, C_BROWN, 1);
        const float tiers[3][6] = {{-58, 40, 58, 40, 0, -4}, {-46, 14, 46, 14, 0, -32}, {-34, -14, 34, -14, 0, -58}};
        for (int i = 0; i < 3; ++i)
            poly(&s, tiers[i], 3, C_DGREEN, i == 0);
        static const float balls[6][2] = {{-30, 30}, {26, 32}, {-18, 6}, {20, 4}, {-6, -24}, {8, 20}};
        static const uint8_t ball_colors[6] = {C_RED, C_BLUE, C_GOLD, C_PINK, C_RED, C_ORANGE};
        for (int i = 0; i < 6; ++i)
            circle(&s, balls[i][0], balls[i][1], 5, ball_colors[i], 0);
        star_shape(&s, 0, -62, 14, 6, 5, wiggle, C_YELLOW, 0);
        eyes(&s, -10, 10, -6, 3.5f, p);
        mouth(&s, 0, 8, 9, p);
        break;
    }
    case 11: {          /* Silent Night: a sleepy crescent moon and two little stars */
        Xf s = xf_child(t, 0, 0, wiggle * .5f - .3f);
        float pts[34];
        for (int i = 0; i <= 8; ++i) {          /* outer edge round the left, inner edge back */
            float a = .25f + (float)i / 16.0f;
            pts[2 * i] = fm_sin_turns(a + .25f) * 50.0f;
            pts[2 * i + 1] = fm_sin_turns(a) * 50.0f;
        }
        for (int i = 0; i < 8; ++i) {
            float a = .25f + (float)(8 - i) / 16.0f;
            pts[18 + 2 * i] = 18.0f + fm_sin_turns(a + .25f) * 44.0f;
            pts[18 + 2 * i + 1] = fm_sin_turns(a) * 40.0f;
        }
        poly(&s, pts, 17, C_YELLOW, 1);
        eyes(&s, -42, -32, -6, 3, p);
        mouth(&s, -37, 12, 7, p);
        star_shape(t, 48, -40, 11, 5, 5, wiggle * 2.0f, C_GOLD, 0);
        star_shape(t, 34, 34, 7, 3, 5, -wiggle * 2.0f, C_LIGHT, 0);
        break;
    }
    default:
        draw_star(t, wiggle, p);
        break;
    }
}
