/* Vehicles: paper cut-outs about 200 wide, facing left like the animals. Wheels touch y = 50. */

static const char *const vehicle_names[VEH_COUNT] = {
    "CAR", "TRAIN", "FIRE TRUCK", "PLANE", "BOAT", "BIKE", "TRACTOR", "ROCKET", "POLICE CAR",
};
static const char *const vehicle_words[VEH_COUNT] = {
    "BEEP BEEP!", "CHOO CHOO!", "WEE-OO!", "ZOOM!", "TOOT TOOT!", "RING RING!", "PUTT PUTT!", "BLAST OFF!", "WOO WOO!",
};

static void wheel(const Xf *t, float x, float y, float r, float spin)
{
    circle(t, x, y, r, C_DARK, 1);
    circle(t, x, y, r * .55f, C_GREY, 0);
    for (int i = 0; i < 3; ++i) {
        float a = spin + (float)i / 3.0f;
        stroke(t, x, y, x + fm_sin_turns(a + .25f) * r * .5f, y + fm_sin_turns(a) * r * .5f, 2.5f, C_DGREY);
    }
    circle(t, x, y, r * .18f, C_LIGHT, 0);
}

static void puffs(const Xf *t, float x, float y, float time, float amount)
{
    if (amount <= .02f) return;
    for (int i = 0; i < 3; ++i) {
        float u = time * .8f + (float)i / 3.0f;
        u -= fm_floorf(u);
        circle(t, x + u * 26.0f, y - u * 40.0f, (5.0f + u * 10.0f) * amount, C_LIGHT, 0);
    }
}

static void face(const Xf *t, float x, float y, float r, const Pose *p)
{
    eyes(t, x - r * 2.2f, x + r * 2.2f, y, r, p);
    mouth(t, x, y + r * 3.0f, r * 3.0f, p);
}

static void draw_vehicle(const Xf *t, int idx, float any, float time, const Pose *p)
{
    float spin = -time * (.4f + 2.5f * any);
    switch (idx) {
    case VEH_CAR: {
        const float cabin[8] = {-50, -8, -30, -44, 36, -44, 58, -8};
        poly(t, cabin, 4, C_RED, 1);
        rounded(t, -86, -12, 172, 44, 16, C_RED, 1);
        const float win[8] = {-38, -10, -24, -38, 4, -38, 4, -10};
        poly(t, win, 4, C_SKY2, 0);
        rounded(t, 10, -38, 26, 28, 4, C_SKY2, 0);
        face(t, -16, -26, 3.5f, p);
        circle(t, -80, 4, 7, C_YELLOW, 0);
        rounded(t, -90, 20, 22, 7, 3, C_GREY, 0);
        wheel(t, -50, 32, 18, spin);
        wheel(t, 50, 32, 18, spin);
        break;
    }
    case VEH_POLICE: {
        int on = ((unsigned)(time * 5.0f)) & 1u;
        rounded(t, -22, -56, 22, 12, 4, on && any > .05f ? C_BLUE : C_RED, 0);     /* the light bar flashes */
        rounded(t, 0, -56, 22, 12, 4, on && any > .05f ? C_RED : C_BLUE, 0);
        const float cabin[8] = {-50, -8, -30, -46, 36, -46, 58, -8};
        poly(t, cabin, 4, C_LIGHT, 1);
        rounded(t, -86, -12, 172, 44, 16, C_LIGHT, 1);
        rounded(t, -86, 6, 172, 14, 4, C_BLUE, 0);
        const float win[8] = {-38, -10, -24, -40, 4, -40, 4, -10};
        poly(t, win, 4, C_SKY2, 0);
        rounded(t, 10, -40, 26, 30, 4, C_SKY2, 0);
        star_shape(t, 22, 0, 9, 4, 5, 0, C_GOLD, 0);
        face(t, -16, -26, 3.5f, p);
        circle(t, -80, 4, 7, C_YELLOW, 0);
        rounded(t, -90, 20, 22, 7, 3, C_GREY, 0);
        wheel(t, -50, 32, 18, spin);
        wheel(t, 50, 32, 18, spin);
        break;
    }
    case VEH_TRAIN: {
        puffs(t, -54, -64, time, .5f + any);
        rounded(t, -62, -58, 16, 26, 3, C_DARK, 1);
        rounded(t, -84, -26, 116, 50, 14, C_BLUE, 1);
        rounded(t, 24, -62, 64, 86, 8, C_RED, 1);
        rounded(t, 14, -70, 84, 10, 3, C_DARK, 0);
        rounded(t, 36, -50, 40, 28, 4, C_SKY2, 0);
        const float catcher[6] = {-84, 14, -100, 40, -70, 40};
        poly(t, catcher, 3, C_YELLOW, 0);
        circle(t, -84, -2, 13, C_LIGHT, 0);
        face(t, -40, -6, 4, p);
        wheel(t, -56, 34, 16, spin);
        wheel(t, -14, 34, 16, spin);
        wheel(t, 46, 30, 20, spin);
        break;
    }
    case VEH_FIRE: {
        int on = ((unsigned)(time * 4.0f)) & 1u;
        rounded(t, -40, -46, 26, 12, 4, on || any < .05f ? C_RED : C_BLUE, 0);
        rounded(t, -14, -46, 26, 12, 4, on && any > .05f ? C_BLUE : C_YELLOW, 0);
        rounded(t, -94, -34, 70, 66, 12, C_RED, 1);
        rounded(t, -30, -20, 124, 52, 6, C_RED, 1);
        stroke(t, -20, -30, 92, -30, 4, C_LIGHT);
        stroke(t, -20, -42, 92, -42, 4, C_LIGHT);
        for (int i = 0; i < 6; ++i)
            stroke(t, -12.0f + (float)i * 20.0f, -42, -12.0f + (float)i * 20.0f, -30, 3, C_LIGHT);
        rounded(t, -84, -26, 40, 26, 4, C_SKY2, 0);
        face(t, -64, -14, 3.5f, p);
        rounded(t, -24, 0, 112, 8, 3, C_YELLOW, 0);
        wheel(t, -58, 34, 17, spin);
        wheel(t, 56, 34, 17, spin);
        break;
    }
    case VEH_PLANE: {
        Xf b = xf_child(t, 0, fm_sin_turns(time * .5f) * 6.0f, fm_sin_turns(time * .5f) * .04f);
        const float tail[8] = {60, -6, 76, -46, 92, -46, 88, -4};
        poly(&b, tail, 4, C_RED, 1);
        const float back_wing[8] = {-4, 0, 30, -34, 46, -34, 26, 0};
        poly(&b, back_wing, 4, C_DGREY, 0);
        ellipse(&b, 0, 0, 96, 22, C_LIGHT, 1);
        for (int i = 0; i < 4; ++i)
            circle(&b, -20.0f + (float)i * 20.0f, -6, 5, C_SKY2, 0);
        const float wing[8] = {-10, 4, 34, 46, 52, 46, 30, 4};
        poly(&b, wing, 4, C_BLUE, 1);
        face(&b, -66, -6, 3.5f, p);
        circle(&b, -96, 0, 6, C_DGREY, 0);
        float blade = 26.0f * fm_fabsf(fm_sin_turns(time * (3.0f + 10.0f * any)));
        ellipse(&b, -100, 0, 3, blade + 2.0f, C_DARK, 0);
        break;
    }
    case VEH_BOAT: {
        Xf b = xf_child(t, 0, fm_sin_turns(time * .4f) * 4.0f, fm_sin_turns(time * .4f) * .05f);
        puffs(&b, 22, -66, time, .5f + any);
        rounded(&b, 12, -64, 22, 30, 3, C_ORANGE, 1);
        rounded(&b, 12, -64, 22, 8, 3, C_DARK, 0);
        rounded(&b, -44, -38, 72, 34, 6, C_LIGHT, 1);
        for (int i = 0; i < 3; ++i)
            circle(&b, -28.0f + (float)i * 20.0f, -22, 6, C_SKY2, 0);
        const float hull[8] = {-96, -6, 96, -6, 72, 34, -78, 34};
        poly(&b, hull, 4, C_RED, 1);
        rounded(&b, -94, -8, 188, 9, 3, C_LIGHT, 0);
        face(&b, -54, 12, 3.5f, p);
        for (int i = 0; i < 5; ++i)
            ellipse(t, -100.0f + (float)i * 50.0f + fm_sin_turns(time * .3f) * 12.0f, 40, 30, 8, C_BLUE, 0);
        break;
    }
    case VEH_BIKE: {
        for (int w = 0; w < 2; ++w) {
            float x = w ? 52.0f : -52.0f;
            for (int i = 0; i < 14; ++i) {
                float a0 = (float)i / 14.0f, a1 = (float)(i + 1) / 14.0f;
                stroke(t, x + fm_sin_turns(a0 + .25f) * 30, 20 + fm_sin_turns(a0) * 30, x + fm_sin_turns(a1 + .25f) * 30, 20 + fm_sin_turns(a1) * 30, 5, C_DARK);
            }
            for (int i = 0; i < 4; ++i) {
                float a = spin + (float)i / 8.0f;
                stroke(t, x - fm_sin_turns(a + .25f) * 28, 20 - fm_sin_turns(a) * 28, x + fm_sin_turns(a + .25f) * 28, 20 + fm_sin_turns(a) * 28, 1.5f, C_GREY);
            }
        }
        stroke(t, -52, 20, -30, -30, 5, C_RED);
        stroke(t, -30, -30, 34, -24, 5, C_RED);
        stroke(t, 34, -24, 52, 20, 5, C_RED);
        stroke(t, 0, 20, 34, -24, 5, C_RED);
        stroke(t, -52, 20, 0, 20, 5, C_RED);
        stroke(t, -30, -30, 0, 20, 5, C_RED);
        stroke(t, -30, -30, -36, -46, 4, C_DGREY);
        stroke(t, -46, -48, -28, -48, 5, C_DARK);
        rounded(t, 24, -36, 26, 9, 4, C_DARK, 0);
        circle(t, -40, -56, 7 + any * 2, C_YELLOW, 1);
        face(t, 8, -6, 3.0f, p);
        break;
    }
    case VEH_TRACTOR: {
        puffs(t, -30, -66, time, .5f + any);
        stroke(t, -30, -20, -30, -60, 6, C_DGREY);
        stroke(t, 6, -14, 6, -66, 4, C_DARK);
        stroke(t, 58, -14, 58, -66, 4, C_DARK);
        rounded(t, -4, -72, 70, 8, 3, C_DARK, 0);
        rounded(t, -86, -24, 94, 40, 10, C_GREEN, 1);
        rounded(t, 2, -20, 64, 36, 6, C_GREEN, 1);
        rounded(t, 10, -60, 44, 40, 4, C_SKY2, 0);
        rounded(t, -90, -16, 10, 18, 3, C_DGREY, 0);
        face(t, -48, -8, 3.5f, p);
        wheel(t, -56, 32, 18, spin);
        wheel(t, 40, 18, 32, spin);
        break;
    }
    default: {   /* rocket, standing on its fins */
        float flame = any > .05f ? any : 0;
        if (flame > 0) {
            float f = 1.0f + .3f * fm_sin_turns(time * 9.0f);
            const float outer[6] = {-16, 40, 16, 40, 0, 40 + 50 * flame * f};
            const float inner[6] = {-8, 40, 8, 40, 0, 40 + 30 * flame * f};
            poly(t, outer, 3, C_ORANGE, 0);
            poly(t, inner, 3, C_YELLOW, 0);
        }
        const float lfin[6] = {-24, 6, -44, 46, -24, 34};
        const float rfin[6] = {24, 6, 44, 46, 24, 34};
        poly(t, lfin, 3, C_RED, 1);
        poly(t, rfin, 3, C_RED, 1);
        rounded(t, -26, -60, 52, 102, 14, C_LIGHT, 1);
        const float nose[6] = {-26, -52, 26, -52, 0, -96};
        poly(t, nose, 3, C_RED, 1);
        circle(t, 0, -20, 17, C_BLUE, 0);
        circle(t, 0, -20, 13, C_SKY2, 0);
        face(t, 0, -23, 2.6f, p);
        rounded(t, -26, 26, 52, 10, 3, C_DGREY, 0);
        break;
    }
    }
}
