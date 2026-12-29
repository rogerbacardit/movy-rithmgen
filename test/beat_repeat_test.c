/* Beat Repeat on its own (src/beat_repeat.h): no module, no host. */
#include <stdio.h>
#include "beat_repeat.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 30) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
enum { KICK = 36, SNARE = 38, HAT = 42 };
static br_t B; static br_params_t P;
static int on[64 * BR_PPQ][3], from_loop[64 * BR_PPQ][3], lens[4096], nlens;   /* velocity of kick, snare, hat on each tick */
static int idx(int n) { return n == KICK ? 0 : n == SNARE ? 1 : 2; }

/* the groove: kick on every beat, snare on 2 and 4, hat on every 1/8 (velocity tells the beat it came from) */
static void groove(int t) {
    int beat = t / BR_PPQ;
    if (t % 96 == 0 && br_note(&B, t, KICK, 100 + beat % 4)) on[t][0] = 100 + beat % 4;
    if (t % 192 == 96 && br_note(&B, t, SNARE, 90)) on[t][1] = 90;
    if (t % 48 == 0 && br_note(&B, t, HAT, 60)) on[t][2] = 60;
}
static void run(int t0, int t1) {
    int t, i, n; br_ev_t o[BR_MAX];
    for (t = t0; t < t1; t++) {
        int was = B.on ? B.pass0 : -1;
        br_step(&B, &P, 7, t);
        if (B.on && B.pass0 != was && nlens < 4096) lens[nlens++] = B.len;
        groove(t);
        n = br_play(&B, t, o, BR_MAX);
        for (i = 0; i < n; i++) { on[t][idx(o[i].note)] = o[i].vel; from_loop[t][idx(o[i].note)] = 1; }
    }
}
static void fresh(int interval, int offset, int grid, int var) {
    memset(&B, 0, sizeof B); br_reset(&B); memset(on, 0, sizeof on); memset(from_loop, 0, sizeof from_loop); nlens = 0;
    P.interval = interval; P.offset = offset; P.grid = grid; P.var = var;
}
static int loops(int a, int b, int s) { int t, n = 0; for (t = a; t < b; t++) n += from_loop[t][s]; return n; }

int main(void) {
    int t, i, bad, g;
    /* OFF is a plain wire, whatever the other three say */
    fresh(BR_OFF, 3, 3, 10); run(0, 32 * 96);
    for (bad = 0, t = 0; t < 32 * 96; t++) bad += (!!on[t][0] != (t % 96 == 0)) + (!!on[t][1] != (t % 192 == 96)) + (!!on[t][2] != (t % 48 == 0)) + from_loop[t][0] + from_loop[t][1] + from_loop[t][2];
    CHECK(!bad, "OFF changes %d ticks", bad);

    /* Interval and Offset: one repeat per cycle, on that beat of its last bar; it never runs into the next cycle */
    for (i = 1; i < 5; i++) for (g = 0; g < 4 * 5; g++) {
        static const int LAST_BAR[5] = { 0, 0, 0, 384, 1152 };
        int c = BR_CYCLE[i], beat = g % 4, grid = g / 4, len = grid ? 96 : 192, want, first = -1, starts = 0, wrong = 0, over = 0;
        want = LAST_BAR[i] + 96 * (i == BR_HALF ? beat % 2 : beat);
        if (!grid && want + 192 > c) want = c - 192;
        fresh(i, beat, grid, 0);
        for (t = 0; t < 2 * 1536; t++) {
            br_step(&B, &P, 1, t);
            if (B.on && B.t0 == t) { if (first < 0) first = t; starts++; if (t % c != want) wrong++; if (t % c + len > c) over++; }
        }
        CHECK(first == want && !wrong && !over && starts == 2 * 1536 / c, "interval %d beat %d grid %d: first %d (wanted %d), %d starts", i, beat + 1, grid, first, want, starts);
    }

    /* Grid: 1 bar, beat 4: the slice is heard once, then looped to the bar line; the next downbeat is untouched */
    for (g = 1; g < 5; g++) {
        int L = BR_LEN[g * 2], want = 96 / L - 1;
        fresh(BR_1BAR, 3, g, 0); run(0, 8 * 96);
        CHECK(loops(0, 288 + L, 0) == 0, "grid %d: nothing before the end of the capture", g);
        CHECK(loops(288, 384, 0) == want && loops(288, 384, 1) == want, "grid %d: %d kick repeats, wanted %d", g, loops(288, 384, 0), want);
        for (bad = 0, t = 288; t < 384; t++) if (!!on[t][0] != ((t - 288) % L == 0)) bad++;
        CHECK(!bad && on[288 + L][0] == 103, "grid %d: every pass starts on its line, same velocity", g);
        CHECK(on[384][0] == 100 && !from_loop[384][0], "grid %d: the downbeat is the groove's", g);
        CHECK(loops(384, 672, 0) + loops(384, 672, 2) == 0, "grid %d: then quiet until the next cycle", g);
    }
    fresh(BR_1BAR, 0, 0, 0); run(0, 4 * 96);
    CHECK(loops(0, 384, 0) == 1 && from_loop[96][0] && on[96][0] == 100 && !on[96][1], "1/4: beat 1 replaces beat 2, snare included");

    /* Held pads: only those loop, the others play on; letting go does not open it to the whole kit */
    fresh(BR_1BAR, 0, 3, 0); br_hold(&B, HAT, 1); run(0, 40); br_hold(&B, HAT, 0); run(40, 384);
    CHECK(loops(0, 96, 2) == 7 && loops(0, 384, 0) == 0 && loops(0, 384, 1) == 0, "only the hat: %d hat %d kick", loops(0, 96, 2), loops(0, 384, 0));
    CHECK(on[96][0] == 101 && on[96][1] == 90, "the rest of the groove goes on");
    br_hold(&B, HAT, 1); br_hold(&B, SNARE, 1); run(384, 480);
    CHECK(loops(384, 480, 2) == 7 && loops(384, 480, 1) == 7 && loops(384, 480, 0) == 0, "two pads: the snare is not in the slice and still rolls (%d)", loops(384, 480, 1));
    fresh(BR_1BAR, 0, 3, 0); run(0, 30); br_hold(&B, KICK, 1); run(30, 96);
    CHECK(from_loop[24][2] && !from_loop[36][2] && from_loop[36][0], "a pad pressed late takes over on the next pass");

    /* An empty slice repeats the last thing heard, not silence */
    {
        br_ev_t o[BR_MAX]; int n = 0, k, wrong = 0;
        fresh(BR_1BAR, 1, 3, 0);
        for (t = 0; t < 192; t++) {                     /* snare on 1, hat on every offbeat: nothing on beat 2, where it starts */
            br_step(&B, &P, 1, t);
            if (t == 0) br_note(&B, t, SNARE, 90);
            if (t % 96 == 48) br_note(&B, t, HAT, 60);
            for (i = 0, k = br_play(&B, t, o, BR_MAX); i < k; i++, n++) if (o[i].note != HAT || o[i].vel != 60 || (t - 96) % 12) wrong++;
        }
        CHECK(n == 7 && !wrong, "empty slice: %d hats, %d wrong", n, wrong);
    }
    fresh(BR_1BAR, 0, 3, 0);
    { br_ev_t o[BR_MAX]; int n = 0; for (t = 0; t < 384; t++) { br_step(&B, &P, 1, t); n += br_play(&B, t, o, BR_MAX); } CHECK(n == 0, "no groove, no notes (%d)", n); }

    /* Interval OFF in the middle of a loop: the groove is back on that tick */
    fresh(BR_1BAR, 0, 4, 0); run(0, 48); CHECK(loops(0, 48, 0) == 7, "rolling (%d)", loops(0, 48, 0));
    P.interval = BR_OFF; run(48, 192);
    CHECK(loops(48, 192, 0) + loops(48, 192, 2) == 0 && on[48][2] == 60 && on[96][0] == 101 && !B.on, "OFF is immediate");

    /* Variation: 0 never leaves the grid; more leaves it more; lengths stay musical; same seed, same result */
    for (i = 0, bad = 0; i <= 10; i++) {
        int k, j, off = 0, trip = 0, ok = 1, prev[4096], np;
        fresh(BR_HALF, 0, 2, i); run(0, 64 * 96);
        for (k = 0; k < nlens; k++) { int m = 0; for (j = 0; j < 9; j++) m |= BR_LEN[j] == lens[k]; ok &= m && lens[k] <= 48; off += lens[k] != 24; trip += lens[k] == 32 || lens[k] == 16 || lens[k] == 8; }
        CHECK(ok, "variation %d: only musical lengths that fit twice", i);
        CHECK(i ? off > 0 : off == 0, "variation %d: %d of %d off the grid", i, off, nlens);
        CHECK(i > 5 ? trip > 0 : trip == 0, "variation %d: %d triplets", i, trip);
        CHECK(off * 100 / nlens >= bad, "variation %d is not less than the one before", i); bad = off * 100 / nlens - 12;
        memcpy(prev, lens, sizeof prev); np = nlens; fresh(BR_HALF, 0, 2, i); run(0, 64 * 96);
        CHECK(np == nlens && !memcmp(prev, lens, (size_t)np * sizeof *lens), "variation %d is repeatable", i);
    }
    for (g = 0; g < 5; g++) { fresh(BR_1BAR, 0, g, 10); run(0, 64 * 96); for (bad = 0, t = 0; t < 64; t += 4) bad += !loops(t * 96, t * 96 + 192, 0); CHECK(!bad, "grid %d at full variation: %d cycles without a repeat", g, bad); }

    /* The transport jumps back in the middle of a loop */
    fresh(BR_1BAR, 0, 3, 0); run(0, 60); br_step(&B, &P, 7, 5); CHECK(!B.on, "a jump back drops the loop");
    printf("beat_repeat: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
