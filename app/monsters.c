/* Monsters: friendly paper cut-outs about 200 wide, facing left like the animals, centred on (0, 0), feet near y = 60. */

static const char *const monster_names[MON_COUNT] = {
    "FUZZY MONSTER", "SLIME", "GHOST", "DRAGON", "YETI", "GIGGLE MONSTER",
};
static const char *const monster_words[MON_COUNT] = {
    "RAWR!", "BLOOP!", "BOO-OO!", "TOOT!", "HOO HOO!", "HEE HEE!",
};

static void mon_face(const Xf *t, float x, float y, float r, const Pose *p)
{
    eyes(t, x - r * 2.2f, x + r * 2.2f, y, r, p);
    mouth(t, x, y + r * 3.0f, r * 3.0f, p);
}

/* a little pointed tooth hanging from a mouth line */
static void tooth(const Xf *t, float x, float y, float s)
{
    const float pts[6] = {x - s, y, x + s, y, x, y + s * 1.6f};
    poly(t, pts, 3, C_LIGHT, 0);
}

static void draw_monster(const Xf *t, int idx, float any, float time, const Pose *p)
{
    switch (idx) {
    case MON_FUZZY: {                                        /* a big round furry purple monster with little horns */
        float puff = 1.0f + .05f * any * fm_sin_turns(time * 3.0f);
        float fur[2 * 24];
        for (unsigned i = 0; i < 24u; ++i) {                 /* a spiky fur outline */
            float a = (float)i / 24.0f, r = ((i & 1u) ? 58.0f : 66.0f) * puff;
            fur[2 * i] = fm_sin_turns(a + .25f) * r;
            fur[2 * i + 1] = fm_sin_turns(a) * r * .95f;
        }
        const float horn_l[6] = {-34, -50, -24, -86, -14, -56};
        const float horn_r[6] = {14, -56, 24, -86, 34, -50};
        poly(t, horn_l, 3, C_CREAM, 1);
        poly(t, horn_r, 3, C_CREAM, 1);
        ellipse(t, -24, 60, 18, 9, C_PURPLE, 1);             /* feet */
        ellipse(t, 24, 60, 18, 9, C_PURPLE, 1);
        poly(t, fur, 24, C_PURPLE, 1);
        ellipse(t, 0, 18, 34, 28, C_PINK, 0);                 /* tummy */
        float arm = fm_sin_turns(time * (.5f + 2.0f * any)) * (6.0f + 10.0f * any);
        stroke(t, -50, 8, -76, -12 + arm, 12, C_PURPLE);
        stroke(t, 50, 8, 76, -12 - arm, 12, C_PURPLE);
        mon_face(t, -6, -22, 5.0f, p);
        tooth(t, -12, -5 + (p->mouth > .15f ? 1.0f : 0.0f), 4);
        tooth(t, 0, -5 + (p->mouth > .15f ? 1.0f : 0.0f), 4);
        break;
    }
    case MON_SLIME: {                                        /* a wobbly green blob that drips */
        float wob = fm_sin_turns(time * (.6f + 2.5f * any)) * (3.0f + 8.0f * any);
        float blob[2 * 20];
        for (unsigned i = 0; i < 20u; ++i) {
            float a = (float)i / 20.0f, top = fm_sin_turns(a) < 0.0f;
            float rx = 66.0f + wob * fm_sin_turns(a * 2.0f), ry = top ? 70.0f - wob : 30.0f;
            blob[2 * i] = fm_sin_turns(a + .25f) * rx;
            blob[2 * i + 1] = fm_sin_turns(a) * ry + 30.0f;
        }
        poly(t, blob, 20, C_GREEN, 1);
        for (int i = 0; i < 3; ++i) {                        /* drips */
            float x = -40.0f + (float)i * 36.0f, len = 10.0f + 8.0f * (.5f + .5f * fm_sin_turns(time * .5f + (float)i * .3f));
            rounded(t, x - 5, 50, 10, len + 6, 5, C_GREEN, 0);
        }
        circle(t, -30, -14, 9, C_LIGHT, 0);                   /* a shine and bubbles inside */
        circle(t, 30, 26, 6, C_DGREEN, 0);
        circle(t, 40, 6, 4, C_DGREEN, 0);
        mon_face(t, -6, 2, 5.0f, p);
        break;
    }
    case MON_GHOST: {                                        /* a friendly floaty sheet ghost */
        Xf b = xf_child(t, 0, fm_sin_turns(time * .35f) * 8.0f - 10.0f, fm_sin_turns(time * .3f) * .06f);
        float wave = fm_sin_turns(time * (.8f + 2.0f * any));
        float body[2 * 22];
        unsigned n = 0;
        for (unsigned i = 0; i <= 10u; ++i) {                /* the round top */
            float a = .5f + (float)i / 20.0f;
            body[2 * n] = fm_sin_turns(a + .25f) * 56.0f;
            body[2 * n + 1] = fm_sin_turns(a) * 62.0f - 10.0f;
            ++n;
        }
        for (unsigned i = 0; i <= 10u; ++i) {                /* a wavy hem */
            float x = 56.0f - (float)i * 11.2f;
            body[2 * n] = x;
            body[2 * n + 1] = 56.0f + ((i & 1u) ? -8.0f : 6.0f) + wave * 4.0f * ((i & 1u) ? 1.0f : -1.0f);
            ++n;
        }
        poly(&b, body, n, C_LIGHT, 1);
        float arm = wave * (6.0f + 10.0f * any);
        stroke(&b, -50, 8, -74, -6 + arm, 12, C_LIGHT);
        circle(&b, -16, 10, 6, C_PINK, 0);                    /* rosy cheeks */
        circle(&b, 16, 10, 6, C_PINK, 0);
        mon_face(&b, 0, -14, 6.0f, p);
        break;
    }
    case MON_DRAGON: {                                       /* a little green-orange dragon that toots puffs of smoke */
        if (any > .05f)                                      /* puffs float from its snout */
            for (int i = 0; i < 3; ++i) {
                float u = time * 1.5f + (float)i / 3.0f;
                u -= fm_floorf(u);
                circle(t, -96.0f - u * 30.0f, -40.0f - u * 24.0f, 5.0f + u * 9.0f, C_LIGHT, 0);
            }
        float flap = fm_sin_turns(time * (.6f + 2.5f * any)) * (8.0f + 10.0f * any);
        const float wing[12] = {12, -18, 26, -72 + flap, 46, -54 + flap, 64, -82 + flap, 86, -50 + flap, 52, -2};
        poly(t, wing, 6, C_ORANGE, 1);                       /* a scalloped bat wing */
        stroke(t, 26, -18, 26, -66 + flap, 3, C_GOLD);
        stroke(t, 40, -14, 64, -74 + flap, 3, C_GOLD);
        const float tail[8] = {44, 30, 96, 36, 104, 22, 50, 14};
        poly(t, tail, 4, C_GREEN, 1);
        const float tip[6] = {100, 16, 118, 28, 100, 40};
        poly(t, tip, 3, C_ORANGE, 0);
        ellipse(t, -14, 56, 14, 8, C_DGREEN, 1);
        ellipse(t, 22, 56, 14, 8, C_DGREEN, 1);
        ellipse(t, 4, 18, 50, 42, C_GREEN, 1);               /* body */
        ellipse(t, -4, 28, 30, 26, C_YELLOW, 0);             /* belly */
        for (int i = 0; i < 4; ++i)                          /* spikes down its back */
            star_shape(t, 20.0f + (float)i * 10.0f, -22.0f + (float)i * 9.0f, 9, 3, 3, .1f, C_ORANGE, 0);
        ellipse(t, -50, -36, 34, 28, C_GREEN, 1);            /* head */
        ellipse(t, -82, -30, 18, 14, C_GREEN, 0);            /* snout */
        circle(t, -92, -36, 3, C_DGREEN, 0);                 /* nostril */
        stroke(t, -40, -62, -32, -78, 5, C_ORANGE);          /* little horns */
        stroke(t, -58, -62, -60, -80, 5, C_ORANGE);
        mon_face(t, -54, -40, 4.0f, p);
        break;
    }
    case MON_YETI: {                                         /* a tall, shaggy white yeti with a blue face */
        float sway = fm_sin_turns(time * .3f) * .04f;
        Xf b = xf_child(t, 0, 0, sway);
        float shag[2 * 22];
        for (unsigned i = 0; i < 22u; ++i) {
            float a = (float)i / 22.0f, r = (i & 1u) ? 1.0f : 1.1f;
            shag[2 * i] = fm_sin_turns(a + .25f) * 52.0f * r;
            shag[2 * i + 1] = fm_sin_turns(a) * 74.0f * r - 6.0f;
        }
        rounded(&b, -38, 44, 28, 20, 8, C_GREY, 1);           /* big feet */
        rounded(&b, 10, 44, 28, 20, 8, C_GREY, 1);
        float arm = fm_sin_turns(time * (.4f + 2.0f * any)) * (6.0f + 12.0f * any);
        stroke(&b, -44, 0, -70, 34 + arm, 16, C_LIGHT);
        stroke(&b, 44, 0, 70, 34 - arm, 16, C_LIGHT);
        poly(&b, shag, 22, C_LIGHT, 1);
        ellipse(&b, -4, -30, 30, 26, C_BLUE, 0);             /* face */
        mon_face(&b, -4, -36, 4.5f, p);
        tooth(&b, -10, -22 + (p->mouth > .15f ? 2.0f : 0.0f), 3);
        tooth(&b, 2, -22 + (p->mouth > .15f ? 2.0f : 0.0f), 3);
        break;
    }
    default: {                                               /* MON_GIGGLE: a tiny pink one-eyed giggler that bounces */
        float hop = fm_fabsf(fm_sin_turns(time * (.7f + 3.0f * any))) * (4.0f + 14.0f * any);
        Xf b = xf_child(t, 0, 20.0f - hop, fm_sin_turns(time * 1.4f) * .05f * any);
        ellipse(&b, -14, 38, 10, 6, C_RED, 1);
        ellipse(&b, 14, 38, 10, 6, C_RED, 1);
        stroke(&b, -6, -32, -16, -54, 4, C_RED);             /* a curly antenna pair */
        stroke(&b, 6, -32, 16, -54, 4, C_RED);
        circle(&b, -16, -56, 6, C_YELLOW, 0);
        circle(&b, 16, -56, 6, C_YELLOW, 0);
        circle(&b, 0, 0, 40, C_PIGPINK, 1);
        float arm = fm_sin_turns(time * (1.0f + 3.0f * any)) * 10.0f;
        stroke(&b, -36, 8, -56, -6 + arm, 8, C_PIGPINK);
        stroke(&b, 36, 8, 56, -6 - arm, 8, C_PIGPINK);
        circle(&b, 0, -10, 16, C_LIGHT, 0);                   /* one big eye */
        if (p->eyes_shut || p->sleepy) stroke(&b, -10, -10, 10, -10, 3, C_DARK);
        else {
            circle(&b, -2, -9, 8, C_DARK, 0);
            circle(&b, 1, -12, 3, C_LIGHT, 0);
        }
        if (p->mouth > .15f) ellipse(&b, 0, 16, 12, 4 + 8 * p->mouth, C_DARK, 0);   /* a big giggly grin */
        else arc(&b, 0, 10, 12, 8, .05f, .45f, 3, C_DARK);
        break;
    }
    }
}
