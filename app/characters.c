/* The cast, drawn with paper pieces. Local units: feet on y = 0, up is negative, about 120 wide. */

typedef struct {
    float t;           /* seconds, for idle motion */
    float mouth;       /* 0..1 open */
    uint8_t eyes_shut; /* blink or sleep */
    uint8_t black;     /* the last key was a black key (an alternate call) */
    float googly;      /* 0..1 silly: big googly eyes with rolling pupils */
    uint8_t sleepy;    /* night: heavy, half-shut eyes */
} Pose;

enum { EARS_FLOP, EARS_POINT, EARS_ROUND, EARS_HANG, EARS_BIG, EARS_TALL };
enum { SNOUT_MUZZLE, SNOUT_PIG, SNOUT_CAT, SNOUT_DOG, SNOUT_TRUNK, SNOUT_GOAT, SNOUT_LONG };
enum { TAIL_TUFT, TAIL_CURL, TAIL_STUB, TAIL_LONG, TAIL_WAG, TAIL_HAIR };

typedef struct {
    uint8_t body, spot, head, muzzle, ear, ear_in, leg, hoof, tail, mane;
    uint8_t ears, snout, horns, tail_style, wool;
    float body_rx, body_ry, leg_h, head_r;
} Quad;

typedef struct {
    uint8_t body, belly, wing, beak, legs, extra;
    uint8_t kind;      /* 0 songbird, 1 duck, 2 chick, 3 owl, 4 rooster */
} Bird;

enum { BIRD_SONG, BIRD_DUCK, BIRD_CHICK, BIRD_OWL, BIRD_ROOSTER };

static const char *const animal_names[ANIMAL_COUNT] = {
    "COW", "DUCK", "CAT", "DOG", "SHEEP", "FROG", "BIRD", "LION",
    "PIG", "HORSE", "CHICK", "OWL", "ELEPHANT", "DONKEY", "GOAT", "ROOSTER",
};
static const char *const animal_words[ANIMAL_COUNT] = {
    "MOO!", "QUACK!", "MEOW!", "WOOF!", "BAA!", "RIBBIT!", "TWEET!", "ROAR!",
    "OINK!", "NEIGH!", "PEEP!", "HOOT!", "TOOT!", "HEE-HAW!", "MAA!", "DOODLE-DOO!",
};

static const Quad quads[ANIMAL_COUNT] = {
    [AN_COW] = {C_LIGHT, C_DARK, C_LIGHT, C_PINK, C_LIGHT, C_PINK, C_LIGHT, C_DARK, C_DARK, 0,
                EARS_FLOP, SNOUT_MUZZLE, 1, TAIL_TUFT, 0, 54, 31, 32, 26},
    [AN_CAT] = {C_ORANGE, C_GOLD, C_ORANGE, C_CREAM, C_ORANGE, C_PINK, C_ORANGE, 0, C_ORANGE, 0,
                EARS_POINT, SNOUT_CAT, 0, TAIL_LONG, 0, 44, 24, 26, 25},
    [AN_DOG] = {C_TAN, C_LIGHT, C_TAN, C_CREAM, C_BROWN, C_BROWN, C_TAN, 0, C_TAN, 0,
                EARS_HANG, SNOUT_DOG, 0, TAIL_WAG, 0, 46, 26, 28, 26},
    [AN_SHEEP] = {C_LIGHT, 0, C_DGREY, C_DGREY, C_DGREY, C_PINK, C_DARK, C_DARK, C_LIGHT, 0,
                  EARS_FLOP, SNOUT_GOAT, 0, TAIL_STUB, 1, 50, 32, 28, 21},
    [AN_LION] = {C_GOLD, 0, C_GOLD, C_CREAM, C_GOLD, C_BROWN, C_GOLD, 0, C_GOLD, C_ORANGE,
                 EARS_ROUND, SNOUT_DOG, 0, TAIL_TUFT, 0, 52, 28, 30, 25},
    [AN_PIG] = {C_PIGPINK, 0, C_PIGPINK, C_PINK, C_PIGPINK, C_PINK, C_PIGPINK, 0, C_PINK, 0,
                EARS_POINT, SNOUT_PIG, 0, TAIL_CURL, 0, 52, 30, 22, 26},
    [AN_HORSE] = {C_BROWN, 0, C_BROWN, C_TAN, C_BROWN, C_DARK, C_BROWN, C_DARK, C_DARK, C_DARK,
                  EARS_TALL, SNOUT_LONG, 0, TAIL_HAIR, 0, 52, 28, 40, 23},
    [AN_ELEPHANT] = {C_GREY, 0, C_GREY, C_GREY, C_GREY, C_PINK, C_GREY, C_DGREY, C_DGREY, 0,
                     EARS_BIG, SNOUT_TRUNK, 0, TAIL_STUB, 0, 58, 36, 30, 28},
    [AN_DONKEY] = {C_DGREY, C_GREY, C_DGREY, C_LIGHT, C_DGREY, C_PINK, C_DGREY, C_DARK, C_DARK, C_DARK,
                   EARS_TALL, SNOUT_LONG, 0, TAIL_TUFT, 0, 50, 28, 36, 23},
    [AN_GOAT] = {C_CREAM, 0, C_CREAM, C_LIGHT, C_CREAM, C_PINK, C_CREAM, C_DGREY, C_CREAM, 0,
                 EARS_FLOP, SNOUT_GOAT, 2, TAIL_STUB, 0, 46, 26, 32, 22},
};

static const Bird birds[ANIMAL_COUNT] = {
    [AN_DUCK] = {C_LIGHT, C_LIGHT, C_CREAM, C_ORANGE, C_ORANGE, C_GREEN, BIRD_DUCK},
    [AN_BIRD] = {C_BLUE, C_LIGHT, C_PURPLE, C_YELLOW, C_ORANGE, 0, BIRD_SONG},
    [AN_CHICK] = {C_YELLOW, C_YELLOW, C_GOLD, C_ORANGE, C_ORANGE, 0, BIRD_CHICK},
    [AN_OWL] = {C_BROWN, C_CREAM, C_WOOD, C_YELLOW, C_YELLOW, C_LIGHT, BIRD_OWL},
    [AN_ROOSTER] = {C_LIGHT, C_CREAM, C_ORANGE, C_YELLOW, C_YELLOW, C_RED, BIRD_ROOSTER},
};

static void eyes(const Xf *h, float x0, float x1, float y, float r, const Pose *p)
{
    if (p->googly > 0 && !p->eyes_shut) {
        float R = r * (1.2f + .9f * p->googly), pr = r * .8f, roll = p->t * (1.3f + p->googly);
        for (int i = 0; i < 2; ++i) {
            float x = i ? x1 : x0, a = roll + (float)i * .37f;
            circle(h, x, y, R, C_LIGHT, 0);
            circle(h, x + fm_sin_turns(a + .25f) * (R - pr) * .8f, y + fm_sin_turns(a) * (R - pr) * .8f, pr, C_DARK, 0);
        }
    } else if (p->sleepy && !p->eyes_shut) {
        ellipse(h, x0, y + r * .3f, r, r * .5f, C_DARK, 0);
        ellipse(h, x1, y + r * .3f, r, r * .5f, C_DARK, 0);
    } else if (p->eyes_shut) {
        stroke(h, x0 - r, y, x0 + r, y, 2.6f, C_DARK);
        stroke(h, x1 - r, y, x1 + r, y, 2.6f, C_DARK);
    } else {
        ellipse(h, x0, y, r, r * 1.15f, C_DARK, 0);
        ellipse(h, x1, y, r, r * 1.15f, C_DARK, 0);
        circle(h, x0 + r * .35f, y - r * .4f, r * .35f, C_LIGHT, 0);
        circle(h, x1 + r * .35f, y - r * .4f, r * .35f, C_LIGHT, 0);
    }
}

static void mouth(const Xf *h, float x, float y, float w, const Pose *p)
{
    if (p->mouth > .15f)
        ellipse(h, x, y, w * .5f, w * .35f * p->mouth + 1.5f, C_DARK, 0);
    else {
        stroke(h, x - w * .4f, y - 1.0f, x, y + w * .12f, 2.2f, C_DARK);
        stroke(h, x, y + w * .12f, x + w * .4f, y - 1.0f, 2.2f, C_DARK);
    }
}

static void quad_head(const Xf *body, const Quad *q, float hx, float hy, const Pose *p, int animal)
{
    float r = q->head_r, nod = -.10f * p->mouth + .04f * fm_sin_turns(p->t * .2f);
    Xf h = xf_child(body, hx, hy, nod);
    if (q->mane) {
        float pts[2 * 18];
        for (unsigned i = 0; i < 18; ++i) {
            float a = (float)i / 18.0f, rr = (i & 1u) ? r * 1.55f : r * 1.85f;
            pts[2 * i] = fm_sin_turns(a + .25f) * rr;
            pts[2 * i + 1] = fm_sin_turns(a) * rr;
        }
        if (animal == AN_LION)
            poly(&h, pts, 18, q->mane, 1);
    }
    switch (q->ears) {
    case EARS_FLOP:
        ellipse(&h, -r * 1.05f, -r * .5f, r * .45f, r * .24f, q->ear, 1);
        ellipse(&h, r * 1.05f, -r * .5f, r * .45f, r * .24f, q->ear, 1);
        break;
    case EARS_POINT: {
        float l[6] = {-r * .95f, -r * .2f, -r * .75f, -r * 1.35f, -r * .15f, -r * .75f};
        float rr[6] = {r * .95f, -r * .2f, r * .75f, -r * 1.35f, r * .15f, -r * .75f};
        poly(&h, l, 3, q->ear, 1);
        poly(&h, rr, 3, q->ear, 1);
        float li[6] = {-r * .78f, -r * .4f, -r * .7f, -r * 1.05f, -r * .35f, -r * .75f};
        float ri[6] = {r * .78f, -r * .4f, r * .7f, -r * 1.05f, r * .35f, -r * .75f};
        poly(&h, li, 3, q->ear_in, 0);
        poly(&h, ri, 3, q->ear_in, 0);
        break;
    }
    case EARS_ROUND:
        circle(&h, -r * .75f, -r * .75f, r * .35f, q->ear, 1);
        circle(&h, r * .75f, -r * .75f, r * .35f, q->ear, 1);
        circle(&h, -r * .75f, -r * .75f, r * .18f, q->ear_in, 0);
        circle(&h, r * .75f, -r * .75f, r * .18f, q->ear_in, 0);
        break;
    case EARS_HANG:
        ellipse(&h, -r * .95f, r * .05f, r * .3f, r * .65f, q->ear, 1);
        ellipse(&h, r * .95f, r * .05f, r * .3f, r * .65f, q->ear, 1);
        break;
    case EARS_BIG:
        ellipse(&h, -r * 1.15f, r * .1f, r * .75f, r * .95f, q->ear, 1);
        ellipse(&h, r * 1.15f, r * .1f, r * .75f, r * .95f, q->ear, 1);
        ellipse(&h, -r * 1.15f, r * .1f, r * .48f, r * .66f, q->ear_in, 0);
        ellipse(&h, r * 1.15f, r * .1f, r * .48f, r * .66f, q->ear_in, 0);
        break;
    default:   /* tall */
        ellipse(&h, -r * .5f, -r * 1.25f, r * .22f, r * (animal == AN_DONKEY ? .75f : .5f), q->ear, 1);
        ellipse(&h, r * .5f, -r * 1.25f, r * .22f, r * (animal == AN_DONKEY ? .75f : .5f), q->ear, 1);
        ellipse(&h, -r * .5f, -r * 1.2f, r * .1f, r * (animal == AN_DONKEY ? .5f : .3f), q->ear_in, 0);
        ellipse(&h, r * .5f, -r * 1.2f, r * .1f, r * (animal == AN_DONKEY ? .5f : .3f), q->ear_in, 0);
        break;
    }
    if (q->horns == 1) {
        float l[6] = {-r * .55f, -r * .75f, -r * .85f, -r * 1.25f, -r * .3f, -r * .85f};
        float rr[6] = {r * .55f, -r * .75f, r * .85f, -r * 1.25f, r * .3f, -r * .85f};
        poly(&h, l, 3, C_CREAM, 1);
        poly(&h, rr, 3, C_CREAM, 1);
    } else if (q->horns == 2) {
        stroke(&h, -r * .35f, -r * .8f, -r * .9f, -r * 1.4f, 5, C_DGREY);
        stroke(&h, -r * .9f, -r * 1.4f, -r * 1.2f, -r * 1.0f, 4, C_DGREY);
        stroke(&h, r * .35f, -r * .8f, r * .9f, -r * 1.4f, 5, C_DGREY);
        stroke(&h, r * .9f, -r * 1.4f, r * 1.2f, -r * 1.0f, 4, C_DGREY);
    }
    if (q->wool) {
        for (unsigned i = 0; i < 5; ++i)
            circle(&h, (-1.0f + .5f * (float)i) * r * .7f, -r * .95f + (i & 1u ? -3.0f : 0), r * .32f, C_LIGHT, 1);
    }
    if (q->snout == SNOUT_LONG)
        ellipse(&h, 0, -r * .1f, r * .8f, r * 1.05f, q->head, 1);
    else
        ellipse(&h, 0, 0, r, r * .92f, q->head, 1);
    if (q->mane && animal != AN_LION)
        ellipse(&h, r * .1f, -r * .95f, r * .3f, r * .22f, q->mane, 0);
    if (q->spot && animal == AN_COW)
        ellipse(&h, r * .45f, -r * .45f, r * .32f, r * .25f, q->spot, 0);
    float eye_y = -r * .25f;
    switch (q->snout) {
    case SNOUT_MUZZLE:
        ellipse(&h, 0, r * .48f, r * .75f, r * .42f, q->muzzle, 0);
        circle(&h, -r * .28f, r * .45f, r * .1f, C_DARK, 0);
        circle(&h, r * .28f, r * .45f, r * .1f, C_DARK, 0);
        mouth(&h, 0, r * .72f, r * .5f, p);
        break;
    case SNOUT_PIG:
        ellipse(&h, 0, r * .38f, r * .48f, r * .34f, q->muzzle, 1);
        ellipse(&h, -r * .17f, r * .38f, r * .08f, r * .13f, C_DARK, 0);
        ellipse(&h, r * .17f, r * .38f, r * .08f, r * .13f, C_DARK, 0);
        mouth(&h, 0, r * .82f, r * .45f, p);
        break;
    case SNOUT_CAT: {
        float n[6] = {-r * .14f, r * .2f, r * .14f, r * .2f, 0, r * .34f};
        poly(&h, n, 3, C_PINK, 0);
        mouth(&h, 0, r * .55f, r * .35f, p);
        stroke(&h, -r * .3f, r * .35f, -r * 1.05f, r * .2f, 1.6f, C_DARK);
        stroke(&h, -r * .3f, r * .45f, -r * 1.05f, r * .55f, 1.6f, C_DARK);
        stroke(&h, r * .3f, r * .35f, r * 1.05f, r * .2f, 1.6f, C_DARK);
        stroke(&h, r * .3f, r * .45f, r * 1.05f, r * .55f, 1.6f, C_DARK);
        break;
    }
    case SNOUT_DOG:
        ellipse(&h, 0, r * .42f, r * .55f, r * .38f, q->muzzle, 0);
        ellipse(&h, 0, r * .25f, r * .2f, r * .14f, C_DARK, 0);
        mouth(&h, 0, r * .62f, r * .4f, p);
        if (p->mouth > .3f && animal == AN_DOG)
            ellipse(&h, 0, r * .85f, r * .14f, r * .2f, C_PINK, 0);
        break;
    case SNOUT_TRUNK: {
        float sway = fm_sin_turns(p->t * .5f) * 5.0f - p->mouth * 16.0f;
        stroke(&h, 0, r * .2f, sway * .3f, r * .9f, r * .42f, q->head);
        stroke(&h, sway * .3f, r * .9f, sway, r * 1.45f - p->mouth * r * .5f, r * .34f, q->head);
        stroke(&h, -r * .45f, r * .5f, -r * .6f, r * .85f, 4, C_LIGHT);
        stroke(&h, r * .45f, r * .5f, r * .6f, r * .85f, 4, C_LIGHT);
        break;
    }
    case SNOUT_GOAT:
        ellipse(&h, 0, r * .45f, r * .5f, r * .38f, q->muzzle, 0);
        circle(&h, -r * .18f, r * .38f, r * .08f, C_DARK, 0);
        circle(&h, r * .18f, r * .38f, r * .08f, C_DARK, 0);
        mouth(&h, 0, r * .66f, r * .35f, p);
        if (animal == AN_GOAT) {
            float b[6] = {-r * .2f, r * .8f, r * .2f, r * .8f, 0, r * 1.3f};
            poly(&h, b, 3, C_LIGHT, 1);
        }
        break;
    default:   /* long */
        ellipse(&h, 0, r * .6f, r * .62f, r * .45f, q->muzzle, 0);
        circle(&h, -r * .25f, r * .55f, r * .09f, C_DARK, 0);
        circle(&h, r * .25f, r * .55f, r * .09f, C_DARK, 0);
        mouth(&h, 0, r * .85f, r * .4f, p);
        eye_y = -r * .45f;
        break;
    }
    eyes(&h, -r * .38f, r * .38f, eye_y, r * .14f, p);
}

static void draw_quad(const Xf *t, int animal, const Pose *p)
{
    const Quad *q = &quads[animal];
    float bx = q->body_rx, by = q->body_ry, lh = q->leg_h;
    float cy = -lh - by * .55f;
    /* tail first so the body covers its root */
    float wag = fm_sin_turns(p->t * (q->tail_style == TAIL_WAG ? 1.6f : .3f)) * (q->tail_style == TAIL_WAG ? 10.0f : 4.0f);
    switch (q->tail_style) {
    case TAIL_TUFT:
        stroke(t, bx * .9f, cy - by * .3f, bx * 1.25f, cy + by * .35f + wag * .3f, 3, q->tail);
        ellipse(t, bx * 1.27f, cy + by * .5f + wag * .3f, 4, 6, animal == AN_LION ? C_ORANGE : q->tail, 0);
        break;
    case TAIL_CURL:
        stroke(t, bx * .95f, cy - by * .2f, bx * 1.15f, cy - by * .5f, 3, q->tail);
        stroke(t, bx * 1.15f, cy - by * .5f, bx * 1.25f, cy - by * .2f, 3, q->tail);
        stroke(t, bx * 1.25f, cy - by * .2f, bx * 1.12f, cy - by * .1f, 3, q->tail);
        break;
    case TAIL_STUB:
        ellipse(t, bx * .98f, cy - by * .35f, 7, 6, q->tail, 1);
        break;
    case TAIL_LONG:
        stroke(t, bx * .9f, cy, bx * 1.3f, cy - by * .6f + wag, 5, q->tail);
        stroke(t, bx * 1.3f, cy - by * .6f + wag, bx * 1.2f, cy - by * 1.5f + wag, 5, q->tail);
        break;
    case TAIL_WAG:
        stroke(t, bx * .9f, cy - by * .2f, bx * 1.25f + wag * .2f, cy - by * 1.1f + wag * .2f, 5, q->tail);
        break;
    default:
        stroke(t, bx * .9f, cy - by * .4f, bx * 1.2f, cy + by * .2f, 6, q->tail);
        stroke(t, bx * 1.2f, cy + by * .2f, bx * 1.15f, cy + by * .9f + wag * .2f, 6, q->tail);
        break;
    }
    /* back legs, then body, then front legs */
    int back = q->leg == C_LIGHT ? C_CREAM : q->leg;
    rounded(t, -bx * .55f, -lh - 4, 11, lh + 4, 4, back, 1);
    rounded(t, bx * .45f, -lh - 4, 11, lh + 4, 4, back, 1);
    if (q->wool) {
        for (unsigned i = 0; i < 7; ++i) {
            float a = (float)i / 7.0f;
            circle(t, fm_sin_turns(a + .25f) * bx * .78f, cy + fm_sin_turns(a) * by * .6f, by * .55f, C_LIGHT, 1);
        }
        ellipse(t, 0, cy, bx * .8f, by * .8f, C_LIGHT, 0);
    } else {
        ellipse(t, 0, cy, bx, by, q->body, 1);
    }
    if (q->spot && animal == AN_COW) {
        ellipse(t, -bx * .2f, cy - by * .3f, bx * .25f, by * .32f, C_DARK, 0);
        ellipse(t, bx * .45f, cy + by * .15f, bx * .2f, by * .25f, C_DARK, 0);
        ellipse(t, bx * .1f, cy + by * .75f, 9, 6, C_PINK, 0);
    } else if (q->spot) {
        ellipse(t, 0, cy + by * .3f, bx * .6f, by * .45f, q->spot, 0);
    }
    if (animal == AN_CAT)
        for (unsigned i = 0; i < 3; ++i)
            stroke(t, -bx * .2f + (float)i * 14.0f, cy - by * .9f, -bx * .1f + (float)i * 14.0f, cy - by * .35f, 4, C_GOLD);
    rounded(t, -bx * .75f, -lh - 2, 12, lh + 2, 4, q->leg, 1);
    rounded(t, bx * .25f, -lh - 2, 12, lh + 2, 4, q->leg, 1);
    if (q->hoof) {
        rounded(t, -bx * .75f, -6, 12, 6, 2, q->hoof, 0);
        rounded(t, bx * .25f, -6, 12, 6, 2, q->hoof, 0);
    }
    float hx = -bx * .95f, hy = cy - by * .75f - q->head_r * .35f;
    if (animal == AN_HORSE || animal == AN_DONKEY) {
        stroke(t, -bx * .45f, cy - by * .7f, hx + 12, hy - 14, 9, q->mane);
        stroke(t, -bx * .6f, cy - by * .2f, hx + 4, hy + 6, q->head_r * 1.1f, q->body);
        hy -= 6;
    }
    quad_head(t, q, hx, hy, p, animal);
}

static void draw_bird(const Xf *t, int animal, const Pose *p)
{
    const Bird *b = &birds[animal];
    float flap = p->mouth;
    if (b->kind == BIRD_OWL) {
        rounded(t, -14, -6, 10, 6, 3, b->legs, 0);
        rounded(t, 4, -6, 10, 6, 3, b->legs, 0);
        ellipse(t, 0, -52, 40, 50, b->body, 1);
        ellipse(t, 0, -40, 26, 32, b->belly, 0);
        for (unsigned i = 0; i < 3; ++i)
            stroke(t, -10.0f + (float)i * 10.0f, -40, -6.0f + (float)i * 10.0f, -34, 3, C_WOOD);
        Xf wl = xf_child(t, -36, -55, -.2f - flap * .6f), wr = xf_child(t, 36, -55, .2f + flap * .6f);
        ellipse(&wl, 0, 10, 12, 28, b->wing, 1);
        ellipse(&wr, 0, 10, 12, 28, b->wing, 1);
        float tl[6] = {-30, -86, -24, -112, -10, -92}, tr[6] = {30, -86, 24, -112, 10, -92};
        poly(t, tl, 3, b->body, 1);
        poly(t, tr, 3, b->body, 1);
        circle(t, -15, -80, 15, b->extra, 1);
        circle(t, 15, -80, 15, b->extra, 1);
        Pose big = *p;
        Xf h = xf_child(t, 0, 0, 0);
        if (p->eyes_shut) {
            stroke(&h, -21, -80, -9, -80, 3, C_DARK);
            stroke(&h, 9, -80, 21, -80, 3, C_DARK);
        } else {
            circle(&h, -15, -80, 8, C_DARK, 0);
            circle(&h, 15, -80, 8, C_DARK, 0);
            circle(&h, -12, -83, 3, C_LIGHT, 0);
            circle(&h, 18, -83, 3, C_LIGHT, 0);
        }
        (void)big;
        float beak[6] = {-6, -70, 6, -70, 0, -58 + flap * 4};
        poly(t, beak, 3, b->beak, 0);
        return;
    }
    if (b->kind == BIRD_CHICK) {
        rounded(t, -12, -8, 6, 8, 2, b->legs, 0);
        rounded(t, 6, -8, 6, 8, 2, b->legs, 0);
        circle(t, 0, -40, 36, b->body, 1);
        Xf w = xf_child(t, 18, -38, .3f + flap * .8f);
        ellipse(&w, 0, 0, 16, 10, b->wing, 1);
        for (unsigned i = 0; i < 3; ++i)
            ellipse(t, -6.0f + (float)i * 6.0f, -78, 3, 7, b->body, 0);
        float beak[6] = {-34, -46, -48, -42 + flap * 4, -34, -36};
        poly(t, beak, 3, b->beak, 0);
        Xf h = xf_child(t, -14, -52, 0);
        eyes(&h, -6, 8, 0, 3.6f, p);
        circle(t, -10, -36, 4, C_PINK, 0);
        return;
    }
    float body_y = b->kind == BIRD_DUCK ? -34 : -40;
    /* legs */
    if (b->kind == BIRD_DUCK) {
        float fl[6] = {-16, 0, -4, 0, -10, -10}, fr[6] = {4, 0, 16, 0, 10, -10};
        stroke(t, -10, body_y + 20, -10, -6, 4, b->legs);
        stroke(t, 10, body_y + 20, 10, -6, 4, b->legs);
        poly(t, fl, 3, b->legs, 0);
        poly(t, fr, 3, b->legs, 0);
    } else {
        stroke(t, -8, body_y + 22, -10, 0, 3, b->legs);
        stroke(t, 8, body_y + 22, 10, 0, 3, b->legs);
    }
    /* tail */
    if (b->kind == BIRD_ROOSTER) {
        static const uint8_t plumes[] = {C_DARK, C_BLUE, C_DGREEN, C_DARK};
        for (unsigned i = 0; i < 4; ++i) {
            Xf f = xf_child(t, 34, body_y - 6, -.9f + (float)i * .35f + fm_sin_turns(p->t * .3f) * .05f);
            ellipse(&f, 0, -26, 9, 28, plumes[i], 1);
        }
    } else {
        float tail[6] = {30, body_y - 4, 58, body_y - 20, 50, body_y + 6};
        poly(t, tail, 3, b->kind == BIRD_DUCK ? b->body : b->wing, 1);
    }
    ellipse(t, 0, body_y, 40, 28, b->body, 1);
    ellipse(t, -6, body_y + 8, 26, 16, b->belly, 0);
    Xf w = xf_child(t, 10, body_y - 4, -.15f - flap * .9f);
    ellipse(&w, 8, 0, 22, 12, b->wing, 1);
    /* head */
    Xf h = xf_child(t, -30, body_y - 32, -.1f * flap);
    if (b->kind == BIRD_ROOSTER) {
        for (unsigned i = 0; i < 3; ++i)
            circle(&h, -8.0f + (float)i * 8.0f, -20.0f + (i == 1 ? -3.0f : 0), 7, b->extra, 1);
        ellipse(&h, -10, 18, 5, 8, b->extra, 1);
    }
    if (b->kind == BIRD_DUCK)
        stroke(t, -14, body_y - 10, -26, body_y - 28, 18, b->body);
    circle(&h, 0, 0, b->kind == BIRD_DUCK ? 20 : 18, b->kind == BIRD_DUCK ? b->extra : b->body, 1);
    if (b->kind == BIRD_DUCK) {
        rounded(&h, -36, -2 - flap * 3, 22, 8, 4, b->beak, 0);
        rounded(&h, -34, 4, 20, 6 + flap * 5, 3, b->beak, 0);
    } else {
        float beak[6] = {-14, -6 - flap * 3, -32, 0, -14, 6 + flap * 3};
        poly(&h, beak, 3, b->beak, 0);
    }
    eyes(&h, -6, 7, -4, 3.4f, p);
}

static void draw_frog(const Xf *t, const Pose *p)
{
    float puff = p->mouth;
    ellipse(t, -40, -10, 22, 12, C_DGREEN, 1);
    ellipse(t, 40, -10, 22, 12, C_DGREEN, 1);
    ellipse(t, 0, -34, 52, 32 + puff * 4, C_GREEN, 1);
    ellipse(t, 0, -26, 34, 20, C_CREAM, 0);
    if (puff > .2f)
        ellipse(t, 0, -12, 16 * puff + 4, 12 * puff + 3, C_PINK, 1);
    circle(t, -24, -64, 15, C_GREEN, 1);
    circle(t, 24, -64, 15, C_GREEN, 1);
    if (p->eyes_shut) {
        stroke(t, -31, -64, -17, -64, 3, C_DARK);
        stroke(t, 17, -64, 31, -64, 3, C_DARK);
    } else {
        circle(t, -24, -64, 9, C_LIGHT, 0);
        circle(t, 24, -64, 9, C_LIGHT, 0);
        ellipse(t, -24, -63, 5, 6, C_DARK, 0);
        ellipse(t, 24, -63, 5, 6, C_DARK, 0);
    }
    if (puff > .2f)
        ellipse(t, 0, -42, 20, 3 + puff * 5, C_DARK, 0);
    else {
        stroke(t, -24, -44, 0, -40, 3, C_DARK);
        stroke(t, 0, -40, 24, -44, 3, C_DARK);
    }
    rounded(t, -30, -10, 12, 10, 4, C_GREEN, 0);
    rounded(t, 18, -10, 12, 10, 4, C_GREEN, 0);
    for (unsigned i = 0; i < 3; ++i)
        circle(t, -10.0f + (float)i * 12.0f, -52.0f - (float)(i & 1u) * 4.0f, 3, C_DGREEN, 0);
}

static void draw_animal(const Xf *t, int animal, const Pose *p)
{
    if (animal == AN_FROG)
        draw_frog(t, p);
    else if (animal == AN_DUCK || animal == AN_BIRD || animal == AN_CHICK || animal == AN_OWL || animal == AN_ROOSTER)
        draw_bird(t, animal, p);
    else
        draw_quad(t, animal, p);
}
