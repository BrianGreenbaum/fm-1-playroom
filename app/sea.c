/* Under the sea: paper cut-outs about 200 wide, facing left like the animals, centred on (0, 0). */

static const char *const sea_names[SEA_COUNT] = {
    "WHALE", "DOLPHIN", "FISH", "CRAB", "JELLYFISH", "SUBMARINE",
};
static const char *const sea_words[SEA_COUNT] = {
    "WHOOO!", "EEK EEK!", "BLUB BLUB!", "SNIP SNAP!", "WIBBLE!", "PING!",
};

static void sea_face(const Xf *t, float x, float y, float r, const Pose *p)
{
    eyes(t, x - r * 2.2f, x + r * 2.2f, y, r, p);
    mouth(t, x, y + r * 3.0f, r * 3.0f, p);
}

/* a few bubbles rising from (x, y), more while it plays */
static void sea_bubbles(const Xf *t, float x, float y, float time, float amount)
{
    if (amount <= .02f) return;
    for (int i = 0; i < 3; ++i) {
        float u = time * .7f + (float)i / 3.0f;
        u -= fm_floorf(u);
        float r = (3.0f + u * 6.0f) * amount;
        float bx = x + fm_sin_turns(u * 1.5f + (float)i * .3f) * 6.0f, by = y - u * 60.0f;
        circle(t, bx, by, r, C_LIGHT, 0);
        circle(t, bx, by, r * .65f, C_BLUE, 0);
    }
}

static void draw_sea(const Xf *t, int idx, float any, float time, const Pose *p)
{
    switch (idx) {
    case SEA_WHALE: {
        if (any > .05f) {                                  /* the spout puffs up while it sings */
            float h = 30.0f + 30.0f * any;
            stroke(t, -24, -40, -24, -40 - h, 6, C_LIGHT);
            for (int i = 0; i < 4; ++i) {
                float a = (float)i / 4.0f + .125f;
                circle(t, -24 + fm_sin_turns(a + .25f) * 16.0f, -40 - h + fm_sin_turns(a) * 6.0f, 7, C_LIGHT, 0);
            }
        }
        float flap = fm_sin_turns(time * .5f) * 8.0f;
        const float tail[8] = {70, -6, 104, -34 + flap, 96, -6, 104, 22 + flap};
        poly(t, tail, 4, C_PURPLE, 1);
        ellipse(t, -6, 0, 86, 40, C_PURPLE, 1);
        ellipse(t, -14, 20, 62, 18, C_CREAM, 0);
        for (int i = 0; i < 4; ++i)
            stroke(t, -50.0f + (float)i * 20.0f, 16, -48.0f + (float)i * 20.0f, 34, 2, C_SH);
        const float fin[6] = {-6, 20, 22, 40, 14, 20};
        poly(t, fin, 3, C_PURPLE, 0);
        sea_face(t, -56, -10, 4.0f, p);
        break;
    }
    case SEA_DOLPHIN: {
        Xf b = xf_child(t, 0, -any * 16.0f, -any * .18f);   /* it leaps while it plays */
        float flap = fm_sin_turns(time * .8f) * 6.0f;
        const float tail[8] = {66, -4, 96, -24 + flap, 88, 0, 96, 22 + flap};
        poly(&b, tail, 4, C_GREY, 1);
        const float top_fin[6] = {-6, -26, 18, -58, 28, -24};
        poly(&b, top_fin, 3, C_GREY, 1);
        ellipse(&b, -2, 0, 76, 28, C_GREY, 1);
        ellipse(&b, -12, 12, 54, 12, C_LIGHT, 0);
        ellipse(&b, -86, 4, 18, 8, C_GREY, 0);               /* the beak */
        const float flipper[6] = {-14, 14, 10, 36, 6, 12};
        poly(&b, flipper, 3, C_DGREY, 0);
        sea_face(&b, -50, -8, 3.5f, p);
        break;
    }
    case SEA_FISH: {                                         /* an orange fish with white stripes */
        Xf b = xf_child(t, fm_sin_turns(time * .3f) * 4.0f, 0, fm_sin_turns(time * .6f) * .05f);
        float wag = fm_sin_turns(time * (1.0f + 3.0f * any)) * 10.0f;
        const float tail[6] = {48, 0, 86, -32 + wag, 86, 32 + wag};
        poly(&b, tail, 3, C_ORANGE, 1);
        const float top_fin[6] = {-20, -36, 20, -60, 30, -34};
        poly(&b, top_fin, 3, C_ORANGE, 1);
        ellipse(&b, 0, 0, 62, 42, C_ORANGE, 1);
        for (int i = 0; i < 2; ++i) {
            float x = -18.0f + (float)i * 36.0f;
            rounded(&b, x - 6, -38, 12, 76, 6, C_LIGHT, 0);
            stroke(&b, x - 7, -34, x - 7, 34, 2, C_DARK);
            stroke(&b, x + 7, -34, x + 7, 34, 2, C_DARK);
        }
        const float side_fin[6] = {-4, 14, 18, 30, 16, 8};
        poly(&b, side_fin, 3, C_YELLOW, 0);
        sea_face(&b, -38, -8, 3.5f, p);
        sea_bubbles(t, -70, -14, time, .4f + any);
        break;
    }
    case SEA_CRAB: {
        float snap = any > .05f ? fm_fabsf(fm_sin_turns(time * 3.0f)) : .4f;  /* the claws snip while it plays */
        for (int side = 0; side < 2; ++side) {
            float sx = side ? 1.0f : -1.0f;
            for (int i = 0; i < 3; ++i) {
                float x0 = sx * (26.0f + (float)i * 12.0f), wig = fm_sin_turns(time * 2.0f + (float)i * .3f) * 3.0f;
                stroke(t, x0, 10, x0 + sx * 20.0f, 36 + wig, 5, C_RED);
            }
            stroke(t, sx * 40.0f, -8, sx * 66.0f, -34, 7, C_RED);
            Xf c = xf_child(t, sx * 74.0f, -46, sx * .2f);
            circle(&c, 0, 0, 20, C_RED, 1);
            const float gap[6] = {0, 2, -sx * 16.0f, -18.0f - 6.0f * snap, sx * 16.0f, -18.0f - 6.0f * snap};
            poly(&c, gap, 3, C_BLUE, 0);
        }
        ellipse(t, 0, 0, 56, 34, C_RED, 1);
        stroke(t, -14, -26, -18, -52, 4, C_RED);
        stroke(t, 14, -26, 18, -52, 4, C_RED);
        circle(t, -18, -54, 8, C_LIGHT, 0);
        circle(t, 18, -54, 8, C_LIGHT, 0);
        eyes(t, -18, 18, -54, 4, p);
        mouth(t, 0, 4, 14, p);
        break;
    }
    case SEA_JELLYFISH: {
        float bob = fm_sin_turns(time * .4f) * 6.0f, pulse = 1.0f + .08f * fm_sin_turns(time * (1.0f + 2.0f * any));
        Xf b = xf_child(t, 0, bob, 0);
        for (int i = 0; i < 5; ++i) {                        /* wavy tentacles hang below */
            float x = -36.0f + (float)i * 18.0f;
            float y = 6.0f;
            for (int k = 0; k < 5; ++k) {
                float y1 = y + 12.0f;
                float wx = fm_sin_turns(time * .9f + (float)k * .22f + (float)i * .17f) * (4.0f + 4.0f * any);
                stroke(&b, x + wx * .6f, y, x + wx, y1, 4, (i & 1) ? C_PURPLE : C_PINK);
                y = y1;
            }
        }
        float dome[2 * 15];
        for (unsigned i = 0; i <= 14u; ++i) {
            float a = (float)i / 28.0f;
            dome[2 * i] = -fm_sin_turns(a + .25f) * 56.0f * pulse;
            dome[2 * i + 1] = -fm_sin_turns(a) * 52.0f / pulse + 8.0f;
        }
        poly(&b, dome, 15, C_PINK, 1);
        for (int i = 0; i < 5; ++i)
            circle(&b, -40.0f + (float)i * 20.0f, 8, 8, C_PINK, 0);   /* a frilly rim */
        circle(&b, -26, -30, 6, C_LIGHT, 0);
        sea_face(&b, 0, -22, 3.5f, p);
        break;
    }
    default: {   /* SEA_SUBMARINE */
        Xf b = xf_child(t, 0, fm_sin_turns(time * .35f) * 4.0f, fm_sin_turns(time * .35f) * .03f);
        float blade = 22.0f * fm_fabsf(fm_sin_turns(time * (2.0f + 8.0f * any)));
        stroke(&b, 88, 0, 100, 0, 5, C_DGREY);
        ellipse(&b, 102, 0, 4, blade + 3.0f, C_DARK, 0);
        const float fin[6] = {64, -4, 84, -26, 84, 18};
        poly(&b, fin, 3, C_ORANGE, 1);
        stroke(&b, -6, -48, -6, -72, 4, C_DGREY);           /* the periscope */
        stroke(&b, -6, -72, -20, -72, 4, C_DGREY);
        rounded(&b, -24, -52, 44, 26, 8, C_YELLOW, 1);
        rounded(&b, -92, -32, 180, 64, 30, C_YELLOW, 1);
        for (int i = 0; i < 3; ++i) {
            circle(&b, -10.0f + (float)i * 28.0f, -2, 10, C_DGREY, 0);
            circle(&b, -10.0f + (float)i * 28.0f, -2, 7, C_SKY2, 0);
        }
        circle(&b, -56, -2, 18, C_DGREY, 0);
        circle(&b, -56, -2, 15, C_SKY2, 0);
        sea_face(&b, -56, -6, 2.6f, p);
        rounded(&b, -84, 18, 160, 7, 3, C_ORANGE, 0);
        if (any > .05f) {                                    /* sonar rings ping out in front */
            for (int i = 0; i < 2; ++i) {
                float u = time * 1.2f + (float)i * .5f;
                u -= fm_floorf(u);
                float r = 14.0f + u * 40.0f, x = -100.0f - u * 30.0f;
                for (int k = -2; k <= 2; ++k) {
                    float a0 = .5f + (float)k * .05f, a1 = a0 + .05f;
                    stroke(&b, x + fm_sin_turns(a0 + .25f) * r * .5f, fm_sin_turns(a0) * r,
                           x + fm_sin_turns(a1 + .25f) * r * .5f, fm_sin_turns(a1) * r, 3, C_LIGHT);
                }
            }
        }
        break;
    }
    }
}
