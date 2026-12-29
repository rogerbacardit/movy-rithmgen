/*
 * Beat Repeat: once per Interval, on the beat that Offset names, the Grid-long slice that starts there is captured while it
 * plays and then looped. Pure logic on a 96-per-beat clock: no host, no MIDI, no screen, no allocation. The caller, for each tick:
 *   br_step()  moves the loop on
 *   br_note()  offers a note of the groove: 1 = let it sound, 0 = the loop covers it
 *   br_play()  gives the notes the loop plays on that tick
 * Pads held when the loop starts (or added while it runs) are the only ones it takes; the rest of the groove goes on.
 */
#ifndef BEAT_REPEAT_H
#define BEAT_REPEAT_H
#include <stdint.h>
#include <string.h>

#define BR_PPQ 96
#define BR_MAX 128                                      /* notes in a slice */
#define BR_SLICE 96                                     /* longest slice: 1/4 */
enum { BR_OFF, BR_HALF, BR_1BAR, BR_2BAR, BR_4BAR };    /* Interval */

static const int BR_CYCLE[5] = { 0, 192, 384, 768, 1536 };
/* Grid lengths, long to short. Even places are the knob's 1/4 1/8 1/16 1/32 1/64; the triplets between them only come up through Variation. */
static const int BR_LEN[9] = { 96, 64, 48, 32, 24, 16, 12, 8, 6 };

typedef struct { int interval, offset, grid, var; } br_params_t;   /* 0-4, 0-3 = beat 1-4 of the last bar, 0-4, 0-10 */
typedef struct { int off, note, vel; } br_ev_t;
typedef struct {
    int on, t0, end;                                    /* a repeat is under way: where it started, where it ends */
    int pass, pass0, len;                               /* 0 = capturing (the groove sounds), 1.. = looping; start and length of this pass */
    uint64_t rng, held[2], sel[2];                      /* held = pads down now; sel = the ones this repeat took, none = every sound */
    br_ev_t ev[BR_MAX]; int n;                          /* the groove from t0 on, off = ticks after t0 */
    int last_t[128], last_vel[128];                     /* last time each note sounded, -1 = never */
} br_t;

static void br_reset(br_t *b) { int i; b->on = 0; for (i = 0; i < 128; i++) b->last_t[i] = -1; }
static void br_hold(br_t *b, int note, int down) {
    if (note < 0 || note > 127) return;
    if (down) b->held[note / 64] |= 1ULL << (note % 64); else b->held[note / 64] &= ~(1ULL << (note % 64));
}
static int br_any(const uint64_t m[2]) { return (m[0] | m[1]) != 0; }
static int br_takes(const br_t *b, int note) { return !br_any(b->sel) || (b->sel[note / 64] >> (note % 64) & 1); }

static int br_rand(br_t *b, int n) {                    /* splitmix64 -> 0..n-1 */
    uint64_t z = (b->rng += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL; z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL; z ^= z >> 31;
    return (int)((z >> 33) % (uint64_t)n);
}
/* Length of the next pass. Variation is the chance (x10%) that it leaves the Grid: up to 5, to the next value either side;
 * from 6, up to two values away and through the triplets. Never longer than half the repeat, so there is always one. */
static int br_pick(br_t *b, const br_params_t *p) {
    int i = p->grid * 2, longest = (b->end - b->t0) / 2, d;
    if (p->var > 0 && br_rand(b, 10) < p->var) {
        d = p->var > 5 ? 1 + br_rand(b, 4) : 2;
        if (br_rand(b, 2)) d = -d;
        if (i + d < 0 || i + d > 8 || BR_LEN[i + d] > longest) d = -d;
        if (i + d >= 0 && i + d <= 8 && BR_LEN[i + d] <= longest) i += d;
    }
    return BR_LEN[i];
}

static int br_gate(const br_params_t *p) { return (p->grid == 0 ? 2 : 1) * BR_PPQ; }   /* one beat; two with a 1/4 slice, which would not fit twice */
/* Tick of the cycle where the repeat starts. Half a bar has two beats: 1 = 3 and 2 = 4. It always ends inside the cycle, so
 * the next downbeat is never covered: a two-beat repeat on the last beat starts one earlier. */
static int br_start(const br_params_t *p) {
    int cycle = BR_CYCLE[p->interval], bar = 4 * BR_PPQ, at = p->offset * BR_PPQ;
    at = cycle < bar ? at % cycle : cycle - bar + at;
    return at + br_gate(p) > cycle ? cycle - br_gate(p) : at;
}

static void br_step(br_t *b, const br_params_t *p, int seed, int t) {
    int cycle = BR_CYCLE[p->interval], off;
    if (!cycle) { b->on = 0; return; }                  /* OFF: the groove is back on this very tick */
    off = br_start(p);
    if (b->on && (t >= b->end || t < b->pass0)) b->on = 0;
    if (t >= off && (t - off) % cycle == 0) {
        b->on = 1; b->t0 = b->pass0 = t; b->pass = 0; b->n = 0; b->sel[0] = b->sel[1] = 0;
        b->end = t + br_gate(p);
        b->rng = (uint64_t)(uint32_t)seed << 32 | (uint32_t)((t - off) / cycle);
        b->len = br_pick(b, p);
    } else if (b->on && t >= b->pass0 + b->len) {
        b->pass++; b->pass0 = t; b->len = br_pick(b, p);
        if (br_any(b->held)) { b->sel[0] = b->held[0]; b->sel[1] = b->held[1]; }   /* letting go keeps the choice to the end */
    }
}

static int br_note(br_t *b, int t, int note, int vel) {
    if (b->on && t >= b->t0 && t - b->t0 < BR_SLICE) {
        int off = t - b->t0, i;
        if (off % 4 == 1) off--;                        /* a clip note is seen up to one audio block late */
        for (i = 0; i < b->n; i++) if (b->ev[i].off == off && b->ev[i].note == note) break;
        if (i == b->n && b->n < BR_MAX) { b->ev[i].off = off; b->ev[i].note = note; b->ev[i].vel = vel; b->n++; }
    }
    if (b->on && b->pass > 0 && br_takes(b, note)) return 0;
    b->last_t[note] = t; b->last_vel[note] = vel;
    return 1;
}

/* A slice with nothing in it would loop silence. Its stand-in: for a held pad, that pad; otherwise the last thing that sounded. */
static int br_play(const br_t *b, int t, br_ev_t out[], int max) {
    int ph = t - b->pass0, n = 0, i, k, some = 0, last = -1;
    if (!b->on || b->pass == 0) return 0;
    for (i = 0; i < b->n; i++) if (b->ev[i].off < b->len) {
        some = 1;
        if (b->ev[i].off == ph && br_takes(b, b->ev[i].note) && n < max) out[n++] = b->ev[i];
    }
    if (ph) return n;
    if (!br_any(b->sel)) {
        if (some) return n;
        for (k = 0; k < 128; k++) if (b->last_t[k] > last) last = b->last_t[k];
        if (last < 0 || b->t0 - last > 2 * BR_PPQ) return n;
    }
    for (k = 0; k < 128 && n < max; k++) {
        if (!br_any(b->sel)) { if (b->last_t[k] < 0 || b->last_t[k] < last - 1) continue; }
        else {
            if (!(b->sel[k / 64] >> (k % 64) & 1)) continue;
            for (i = 0; i < b->n; i++) if (b->ev[i].note == k && b->ev[i].off < b->len) break;
            if (i < b->n) continue;
        }
        out[n].off = 0; out[n].note = k; out[n].vel = b->last_t[k] >= 0 ? b->last_vel[k] : 100; n++;
    }
    return n;
}
#endif
