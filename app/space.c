/* Outer space: paper cut-outs about 200 wide, facing left like the animals, centred on (0, 0). */

static const char *const space_names[SPACE_COUNT] = {
    "ALIEN", "ROBOT", "UFO", "ASTRONAUT", "PLANET", "SHOOTING STAR",
};
static const char *const space_words[SPACE_COUNT] = {
    "BLEEP BLOOP!", "BEEP BOOP!", "WEE-OO!", "HELLO EARTH!", "HMMMM!", "ZOOOM!",
};

static void space_face(const Xf *t, float x, float y, float r, const Pose *p)
{
    eyes(t, x - r * 2.2f, x + r * 2.2f, y, r, p);
    mouth(t, x, y + r * 3.0f, r * 3.0f, p);
}

/* a thick ellipse arc from turn a0 to a1, for rings and visors */
static void arc(const Xf *t, float cx, float cy, float rx, float ry, float a0, float a1, float w, int color)
{
    const int steps = 10;
    float px = cx + fm_sin_turns(a0 + .25f) * rx, py = cy + fm_sin_turns(a0) * ry;
    for (int i = 1; i <= steps; ++i) {
        float a = a0 + (a1 - a0) * (float)i / (float)steps;
        float x = cx + fm_sin_turns(a + .25f) * rx, y = cy + fm_sin_turns(a) * ry;
        stroke(t, px, py, x, y, w, color);
        px = x;
        py = y;
    }
}

static void draw_space(const Xf *t, int idx, float any, float time, const Pose *p)
{
    switch (idx) {
    case SPACE_ALIEN: {                                      /* a green blob with three eyes and bobbly antennae */
        float wave = fm_sin_turns(time * (.6f + 2.0f * any)) * (8.0f + 10.0f * any);
        for (int side = 0; side < 2; ++side) {               /* antennae wiggle */
            float sx = side ? 1.0f : -1.0f, tip = fm_sin_turns(time * .7f + (float)side * .4f) * 6.0f;
            stroke(t, sx * 16.0f, -62, sx * 30.0f + tip, -94, 4, C_DGREEN);
            circle(t, sx * 30.0f + tip, -96, 8, side ? C_PINK : C_YELLOW, 0);
        }
        stroke(t, -40, 6, -74, -14 + wave, 10, C_GREEN);    /* arms wave */
        stroke(t, 40, 6, 72, -10 - wave, 10, C_GREEN);
        circle(t, -76, -16 + wave, 8, C_GREEN, 0);
        circle(t, 74, -12 - wave, 8, C_GREEN, 0);
        ellipse(t, -18, 58, 16, 10, C_DGREEN, 1);            /* stubby feet */
        ellipse(t, 18, 58, 16, 10, C_DGREEN, 1);
        ellipse(t, 0, 4, 52, 60, C_GREEN, 1);
        ellipse(t, 0, 22, 32, 30, C_CREAM, 0);                /* tummy */
        for (int i = 0; i < 3; ++i)                           /* spots */
            circle(t, -36.0f + (float)i * 4.0f, -10.0f + (float)i * 18.0f, 5, C_DGREEN, 0);
        circle(t, 0, -40, 13, C_LIGHT, 0);                    /* the third eye, in the middle */
        if (p->eyes_shut || p->sleepy) stroke(t, -9, -40, 9, -40, 2.6f, C_DARK);
        else circle(t, 0, -40, 6, C_DARK, 0);
        space_face(t, 0, -20, 4.0f, p);
        break;
    }
    case SPACE_ROBOT: {                                      /* a boxy friend with a blinking antenna */
        float blink = any > .05f && fm_sin_turns(time * 4.0f) > 0.0f ? 1.0f : 0.0f;
        float arm = fm_sin_turns(time * (.5f + 2.5f * any)) * (6.0f + 10.0f * any);
        stroke(t, 0, -64, 0, -86, 4, C_DGREY);
        circle(t, 0, -90, 9, blink ? C_RED : C_ORANGE, 0);
        stroke(t, -44, 6, -76, 20 + arm, 9, C_DGREY);        /* arms with claw hands */
        stroke(t, 44, 6, 76, 20 - arm, 9, C_DGREY);
        circle(t, -78, 24 + arm, 9, C_GREY, 0);
        circle(t, 78, 24 - arm, 9, C_GREY, 0);
        rounded(t, -30, 44, 20, 24, 4, C_DGREY, 1);           /* legs */
        rounded(t, 10, 44, 20, 24, 4, C_DGREY, 1);
        rounded(t, -44, -8, 88, 56, 8, C_GREY, 1);            /* body */
        rounded(t, -28, 2, 56, 34, 6, C_DGREY, 0);            /* the chest panel and its lights */
        for (int i = 0; i < 3; ++i) {
            static const uint8_t lights[3] = {C_RED, C_YELLOW, C_GREEN};
            int on = any > .05f ? ((int)(time * 6.0f) + i) % 3 == 0 : i == 1;
            circle(t, -16.0f + (float)i * 16.0f, 12, 5, on ? lights[i] : C_GREY, 0);
        }
        stroke(t, -18, 28, 18, 28, 3, C_LIGHT);
        rounded(t, -40, -66, 80, 56, 10, C_GREY, 1);           /* head */
        circle(t, -40, -38, 7, C_DGREY, 0);                    /* bolts */
        circle(t, 40, -38, 7, C_DGREY, 0);
        rounded(t, -30, -58, 60, 26, 8, C_SKY2, 0);            /* the visor */
        space_face(t, 0, -46, 4.0f, p);
        break;
    }
    case SPACE_UFO: {                                        /* a flying saucer with a little pilot and a beam */
        Xf b = xf_child(t, 0, fm_sin_turns(time * .4f) * 5.0f, fm_sin_turns(time * .3f) * .06f);
        if (any > .05f) {                                    /* the beam shines down while it plays */
            const float beam[8] = {-26, 18, 26, 18, 52 + 8.0f * any, 90, -52 - 8.0f * any, 90};
            poly(&b, beam, 4, C_YELLOW, 0);
        }
        ellipse(&b, 0, -18, 38, 34, C_SKY2, 1);              /* the glass dome */
        Xf pilot = xf_child(&b, 0, -22, 0);
        ellipse(&pilot, 0, 0, 18, 16, C_GREEN, 0);
        stroke(&pilot, -8, -14, -12, -26, 3, C_DGREEN);
        stroke(&pilot, 8, -14, 12, -26, 3, C_DGREEN);
        space_face(&pilot, 0, -2, 2.8f, p);
        ellipse(&b, 0, 4, 96, 22, C_GREY, 1);                /* the saucer */
        ellipse(&b, 0, -2, 70, 10, C_LIGHT, 0);
        ellipse(&b, 0, 16, 54, 10, C_DGREY, 0);
        for (int i = 0; i < 6; ++i) {                        /* rim lights chase round while it plays */
            int on = ((int)(time * (2.0f + 8.0f * any)) + i) % 3 == 0;
            circle(&b, -70.0f + (float)i * 28.0f, 8, 6, on ? C_YELLOW : C_ORANGE, 0);
        }
        break;
    }
    case SPACE_ASTRONAUT: {                                  /* floats in a puffy suit, waving */
        Xf b = xf_child(t, 0, fm_sin_turns(time * .3f) * 6.0f, fm_sin_turns(time * .25f) * .08f);
        float wave = fm_sin_turns(time * (.7f + 2.5f * any)) * (10.0f + 14.0f * any);
        rounded(&b, 20, -40, 34, 70, 10, C_GREY, 1);          /* the backpack */
        stroke(&b, 28, -34, 46, -60, 3, C_DGREY);             /* its little antenna */
        circle(&b, 46, -62, 4, any > .05f ? C_RED : C_DGREY, 0);
        rounded(&b, -26, 36, 22, 30, 9, C_LIGHT, 1);           /* legs and boots */
        rounded(&b, 6, 36, 22, 30, 9, C_LIGHT, 1);
        rounded(&b, -28, 58, 26, 12, 5, C_DGREY, 0);
        rounded(&b, 4, 58, 26, 12, 5, C_DGREY, 0);
        stroke(&b, -30, -6, -62, -34 + wave, 14, C_LIGHT);   /* a waving arm */
        circle(&b, -64, -38 + wave, 9, C_ORANGE, 0);
        stroke(&b, 30, -6, 46, 24, 14, C_LIGHT);
        circle(&b, 48, 28, 9, C_ORANGE, 0);
        rounded(&b, -34, -20, 68, 64, 20, C_LIGHT, 1);         /* the suit */
        rounded(&b, -18, -4, 36, 22, 5, C_GREY, 0);            /* the chest controls */
        circle(&b, -8, 7, 4, C_RED, 0);
        circle(&b, 8, 7, 4, C_BLUE, 0);
        circle(&b, 0, -52, 36, C_LIGHT, 1);                    /* the helmet */
        ellipse(&b, -4, -52, 27, 23, C_BGN, 0);                /* the visor, with a face behind it */
        ellipse(&b, -6, -50, 18, 16, C_PIGPINK, 0);
        arc(&b, -4, -52, 22, 18, .6f, .85f, 3, C_LIGHT);       /* a shine on the glass */
        space_face(&b, -6, -54, 3.0f, p);
        break;
    }
    case SPACE_PLANET: {                                     /* a ringed planet that turns slowly */
        Xf b = xf_child(t, 0, 0, -.18f + fm_sin_turns(time * .15f) * .04f);
        float spin = time * (.05f + .3f * any);
        arc(&b, 0, 4, 104, 22, .5f, 1.0f, 9, C_ORANGE);       /* the back of the ring */
        circle(&b, 0, 0, 62, C_PURPLE, 1);
        for (int i = 0; i < 3; ++i) {                        /* stripes and craters drift round */
            float u = spin + (float)i / 3.0f;
            u -= fm_floorf(u);
            float x = -62.0f + u * 124.0f, k = fm_sin_turns(u * .5f);
            ellipse(&b, x, -30.0f + (float)i * 26.0f, 9.0f * k + 1.0f, 7, C_PINK, 0);
        }
        stroke(&b, -58, 22, 58, 22, 6, C_PINK);
        space_face(&b, -10, -8, 5.0f, p);
        arc(&b, 0, 4, 104, 22, 0.0f, .5f, 9, C_YELLOW);       /* the front of the ring */
        break;
    }
    default: {                                               /* SPACE_STAR: a happy shooting star with a trail */
        float zoom = any * 10.0f;
        for (int i = 0; i < 3; ++i) {                        /* the trail streams out behind */
            static const uint8_t trail[3] = {C_PINK, C_ORANGE, C_YELLOW};
            float y = -16.0f + (float)i * 16.0f, wob = fm_sin_turns(time * 1.2f + (float)i * .3f) * 4.0f;
            stroke(t, 30, y, 110 + zoom * 2.0f, y * 1.6f + wob, 12.0f - (float)i * 2.0f, trail[i]);
        }
        for (int i = 0; i < 4; ++i) {                        /* sparkles twinkle along it */
            float u = time * (.6f + any) + (float)i * .25f;
            u -= fm_floorf(u);
            star_shape(t, 50.0f + u * 70.0f, fm_sin_turns(u + (float)i * .3f) * 26.0f, 7.0f * (1.0f - u) + 2.0f,
                       2.5f * (1.0f - u) + 1.0f, 4, u, C_LIGHT, 0);
        }
        Xf s = xf_child(t, -10, 0, fm_sin_turns(time * .2f) * .12f + any * .3f);
        star_shape(&s, 0, 0, 58, 28, 5, 0, C_YELLOW, 1);
        circle(&s, -14, 8, 6, C_PINK, 0);                     /* rosy cheeks */
        circle(&s, 14, 8, 6, C_PINK, 0);
        space_face(&s, 0, -2, 4.0f, p);
        break;
    }
    }
}
