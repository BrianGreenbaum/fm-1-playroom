/* Surprise visitors: every few dozen notes somebody crosses the stage and hops along with your playing.
   A butterfly or a balloon on land, a turtle under the sea, a little rocket in space. */
#define VISIT_MS 6000u

enum { VISIT_BUTTERFLY, VISIT_BALLOON, VISIT_TURTLE, VISIT_ROCKET };
static uint32_t visit_at;
static unsigned visit_notes, visit_due = 24;
static uint8_t visit_flip, visit_turn;

static int visiting(uint32_t now) { return visit_at && now - visit_at < VISIT_MS; }

static void visit_note(uint32_t now)
{
    if (visiting(now) || ++visit_notes < visit_due)
        return;
    uint32_t h = (now + hit_count) * 2654435761u;
    visit_notes = 0;
    visit_due = 24u + (h >> 20) % 17u;
    visit_flip = (h >> 12) & 1u;
    ++visit_turn;
    visit_at = now ? now : 1u;
}

static void draw_visitor(const Xf *v, int who, float t)
{
    switch (who) {
    case VISIT_BUTTERFLY: {
        float flap = .45f + .55f * fm_fabsf(fm_sin_turns(t * 1.7f));
        for (int s = -1; s <= 1; s += 2) {
            float f = (float)s * flap;
            ellipse(v, 13 * f, -7, 12 * flap, 12, C_ORANGE, 1);
            ellipse(v, 10 * f, 9, 8 * flap, 8, C_PINK, 0);
            circle(v, 14 * f, -8, 4 * flap, C_YELLOW, 0);
            stroke(v, 0, -12, (float)s * 7, -22, 1.8f, C_DARK);
        }
        ellipse(v, 0, 0, 3.4f, 14, C_DARK, 0);
        break;
    }
    case VISIT_BALLOON: {
        stroke(v, -10, 14, -6, 30, 1.6f, C_DARK);
        stroke(v, 10, 14, 6, 30, 1.6f, C_DARK);
        ellipse(v, 0, -6, 22, 25, C_RED, 1);
        ellipse(v, 0, -6, 13, 25, C_YELLOW, 0);
        ellipse(v, 0, -6, 5, 25, C_RED, 0);
        rounded(v, -8, 28, 16, 12, 3, C_WOOD, 1);
        circle(v, 0, 25, 4.5f, C_TAN, 0);                   /* somebody waves from the basket */
        stroke(v, 3, 27, 12, 20 + 3 * fm_sin_turns(t * 2.0f), 2.4f, C_TAN);
        break;
    }
    case VISIT_TURTLE: {
        float paddle = fm_sin_turns(t * .9f) * 6.0f;
        ellipse(v, -16, 9 + paddle * .5f, 10, 5, C_GREEN, 0);
        ellipse(v, 13, 10 - paddle * .5f, 11, 5, C_GREEN, 0);
        circle(v, 27, -3, 8, C_GREEN, 1);
        circle(v, 30, -5, 1.8f, C_DARK, 0);
        ellipse(v, 0, 0, 22, 15, C_DGREEN, 1);
        ellipse(v, -8, -2, 5, 4, C_GREEN, 0);
        ellipse(v, 4, -5, 5, 4, C_GREEN, 0);
        ellipse(v, 7, 5, 4, 3, C_GREEN, 0);
        break;
    }
    default: {
        float lick = 10.0f + 5.0f * fm_sin_turns(t * 3.1f);
        const float flame[6] = {-20, -6, -20 - lick, 0, -20, 6};
        const float nose[6] = {16, -9, 32, 0, 16, 9};
        const float fins[8] = {-20, -18, -4, -6, -4, 6, -20, 18};
        poly(v, flame, 3, C_YELLOW, 0);
        poly(v, fins, 4, C_RED, 0);
        rounded(v, -20, -9, 38, 18, 5, C_LIGHT, 0);
        poly(v, nose, 3, C_RED, 0);
        circle(v, 6, 0, 5, C_BLUE, 0);
        break;
    }
    }
}

static void visitor_layer(uint32_t now, float t)
{
    if (sleeping || cc_state != CC_OFF || !visiting(now))
        return;
    int who = bank == BANK_SEA ? VISIT_TURTLE : bank == BANK_SPACE ? VISIT_ROCKET : visit_turn & 1u ? VISIT_BUTTERFLY : VISIT_BALLOON;
    float way = (float)(now - visit_at) / (float)VISIT_MS, across = -40.0f + 320.0f * way;
    float dir = visit_flip ? -1.0f : 1.0f;
    float bob = fm_sin_turns(t * .45f) * 7.0f, hop = bounce_lift(age_s(hit_at, now));
    paper_still = 0;
    Xf v = xf(visit_flip ? 240.0f - across : across, 94.0f + bob - hop, dir, 1, fm_sin_turns(t * .3f) * .1f);
    draw_visitor(&v, who, t);
    if (age_s(visit_at, now) < 1.4f) {                      /* this once, ahead of the note's own word */
        top.word = NULL;
        offer_top("HELLO!", visit_at, 1.4f, C_SKY2, C_DARK, now);
    }
}
