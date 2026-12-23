/*
 * RithmGen: musical rhythm generator MIDI FX for Ableton Move (Schwung / Movy).
 * C port of tools/engine.py: rg_generate_bar() reproduces engine.generate_bar exactly
 * (same PRNG, same call order, same invariants). Clocked by host->get_beat_position().
 * No allocation after create_instance, no file I/O (data embedded in rithmgen_data.h).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host/midi_fx_api_v1.h"
#include "host/plugin_api_v1.h"
#include "rithmgen_data.h"

#define TPB 12
#define BAR_TICKS 48
#define MAX_EV 256
#define QN 256
#define NPEND 128

typedef struct { int tick, pad, vel; } rg_ev_t;

/* ---------- PRNG: FNV-1a 64 of the key -> splitmix64 ---------- */
typedef struct { uint64_t s; } rg_rng_t;
static void rng_init(rg_rng_t *r, const char *key) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (const unsigned char *p = (const unsigned char *)key; *p; p++) { h ^= *p; h *= 0x100000001b3ULL; }
    r->s = h;
}
static double rng_random(rg_rng_t *r) {
    uint64_t z;
    r->s += 0x9e3779b97f4a7c15ULL;
    z = r->s;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    z ^= z >> 31;
    return (double)(z >> 11) / 9007199254740992.0;
}

static int base_figure(const rg_beat_t *b) {
    int best = -1; double bw = 0; int i;
    for (i = 0; i < b->n; i++) if (best < 0 || b->w[i] > bw) { best = b->fig[i]; bw = b->w[i]; }
    return best;
}
static int pick(rg_rng_t *rng, const rg_beat_t *b, double density) {
    double wv[RG_MAXFIG], total = 0.0, r, acc = 0.0; int i;
    for (i = 0; i < b->n; i++) {
        const rg_figure_t *f = &RG_FIGURES[b->fig[i]];
        int sum = 0, k;
        for (k = 0; k < f->nslots; k++) sum += f->hits[k];
        double fill = (double)sum / (double)f->nslots;
        wv[i] = sqrt(b->w[i]) * ((1 - density) * (1 - fill) + density * fill + 0.1);
    }
    for (i = 0; i < b->n; i++) total += wv[i];
    r = rng_random(rng) * total;
    for (i = 0; i < b->n; i++) { acc += wv[i]; if (r < acc) return b->fig[i]; }
    return b->fig[b->n - 1];
}
static uint64_t fig_mask(int fid, int beat) {
    const rg_figure_t *f = &RG_FIGURES[fid]; uint64_t m = 0; int k;
    for (k = 0; k < f->nslots; k++)
        if (f->hits[k]) m |= 1ULL << (beat * TPB + (f->ternary ? RG_TERNARY_SLOTS[k] : RG_BINARY_SLOTS[k]));
    return m;
}
static int strength(int t) { return t % 12 == 0 ? 3 : (t % 6 == 0 ? 2 : (t % 3 == 0 ? 1 : 0)); }
static int popc(uint64_t m) { int n = 0; while (m) { n += (int)(m & 1); m >>= 1; } return n; }

/* Beat Repeat: with probability `chance` a zone of the bar (gate length, placed at Start/Mid/End/Random) keeps only its
 * first slice (rate length) and repeats it, each repeat softer by `decay`. Mirrors engine._beat_repeat. */
static const int REP_RATE_T[5] = { 12, 6, 4, 3, 2 };     /* 1/4, 1/8, 1/8T, 1/16, 1/16T */
static const int REP_GATE_T[4] = { 6, 12, 24, 48 };      /* 1/2 beat, 1, 2, 4 beats */
static int pad_rank(int pad) {                            /* order of the strings "P1".."P16" */
    static const int order[16] = { 1, 10, 11, 12, 13, 14, 15, 16, 2, 3, 4, 5, 6, 7, 8, 9 }; int i;
    for (i = 0; i < 16; i++) if (order[i] == pad) return i;
    return 99;
}
static int beat_repeat(rg_ev_t *ev, int n, int seed, int bar, double chance, int rate, int gate, int pos, double decay) {
    rg_rng_t rng; char key[64]; double r1, r2, f = 1.0; int L, G, zs, ze, ns = 0, m = 0, i, k;
    rg_ev_t sl[MAX_EV], out[MAX_EV];
    if (chance <= 0.0 || pos >= 4) return n;           /* pos 4 = Live: handled in real time by emit_tick */
    snprintf(key, sizeof key, "%d:%d:rep", seed, bar); rng_init(&rng, key);
    r1 = rng_random(&rng); r2 = rng_random(&rng);
    if (r1 >= chance) return n;
    L = REP_RATE_T[rate]; G = REP_GATE_T[gate];
    if (pos == 0) zs = 0;
    else if (pos == 1) zs = ((BAR_TICKS - G) / 2) / 12 * 12;
    else if (pos == 2) zs = BAR_TICKS - G;
    else { zs = (int)(r2 * 4) * 12; if (zs + G > BAR_TICKS) zs = BAR_TICKS - G; }
    ze = zs + G;
    if (L >= G) return n;
    for (i = 0; i < n; i++) {
        if (ev[i].tick >= zs && ev[i].tick < zs + L) sl[ns++] = ev[i];
        if (!(ev[i].tick >= zs + L && ev[i].tick < ze)) out[m++] = ev[i];
    }
    if (!ns) return n;
    for (k = 1; zs + k * L < ze; k++) {
        f *= (1.0 - decay);
        for (i = 0; i < ns; i++) {
            int t = sl[i].tick + k * L, v;
            if (t >= ze || m >= MAX_EV) continue;
            v = (int)((double)sl[i].vel * f); if (v < 1) v = 1; if (v > 127) v = 127;
            out[m].tick = t; out[m].pad = sl[i].pad; out[m].vel = v; m++;
        }
    }
    for (i = 1; i < m; i++) {                              /* insertion sort by (tick, pad string order) */
        rg_ev_t x = out[i]; int j = i - 1;
        while (j >= 0 && (out[j].tick > x.tick || (out[j].tick == x.tick && pad_rank(out[j].pad) > pad_rank(x.pad)))) { out[j + 1] = out[j]; j--; }
        out[j + 1] = x;
    }
    memcpy(ev, out, (size_t)m * sizeof(rg_ev_t));
    return m;
}

/* Follow: a hit on a busy tick moves to the first free slot of its beat, or drops out if there is none. */
static uint64_t to_gaps(uint64_t ts, uint64_t busy, const int order[3]) {
    uint64_t out = ts & ~busy; int t, o;
    for (t = 0; t < BAR_TICKS; t++) if ((ts & busy) >> t & 1)
        for (o = 0; o < 3; o++) {
            uint64_t c = 1ULL << (t / 12 * 12 + order[o]);
            if (!((busy | out) & c)) { out |= c; break; }
        }
    return out;
}

/* fol = { kick ticks, snare ticks, pads the user plays (bit per P number) }, NULL = Follow off: kick, snare and those pads
 * are never generated, the rest adapts.
 * Reproduces engine.generate_bar. Returns number of events (sorted by tick, then pad string). */
static int rg_generate_bar(int pi, double density, double variation, int layers, double triplet,
                           int seed, int bar_index, double rep_chance, int rep_rate, int rep_gate, int rep_pos, double rep_decay,
                           const uint64_t *fol, rg_ev_t ev_out[]) {
    const uint64_t fk = fol ? fol[0] : 0, fs = fol ? fol[1] : 0, onbeat = 1ULL | 1ULL << 12 | 1ULL << 24 | 1ULL << 36;
    const uint64_t clap = (fs & onbeat) ? (fs & onbeat) : fs;     /* claps back the main snare hits, not the ghosts */
    const rg_preset_t *P = &RG_PRESETS[pi];
    uint64_t ticks[17]; int present[17], base_q[17][4]; int pad, g, k, b;
    char key[64];
    memset(ticks, 0, sizeof ticks); memset(present, 0, sizeof present);
    memset(base_q, 0, sizeof base_q);
    int counted = 0;
    for (g = 0; g < P->ngroups; g++) for (k = 0; k < P->group_n[g]; k++) {
        if (++counted > layers) continue;                /* layers = number of instruments (1..16), in the style's priority order */
        pad = P->group[g][k];
        const rg_rule_t *R = &P->rules[pad];
        if (!R->has_rules) continue;
        if (R->has_prob) {
            rg_rng_t pr; snprintf(key, sizeof key, "%d:%d:P%d:prob", seed, bar_index, pad); rng_init(&pr, key);
            if (rng_random(&pr) >= R->prob) continue;
        }
        uint64_t s = 0;
        for (b = 0; b < 4; b++) {
            const rg_beat_t *W = &R->beat[b]; rg_rng_t rng; int fid, base;
            snprintf(key, sizeof key, "%d:%d:P%d:%d", seed, bar_index, pad, b); rng_init(&rng, key);
            base = base_figure(W);
            base_q[pad][b] = (strcmp(RG_FIGURES[base].id, "quarter") == 0);
            if (rng_random(&rng) < (1 - variation)) fid = base;
            else fid = pick(&rng, W, density);
            if (RG_PAD_MOTION[pad] && rng_random(&rng) < triplet) {
                const char *want = rng_random(&rng) < 0.5 ? "triplet" : "triplet_skip"; int j;
                fid = base;
                for (j = 0; j < RG_NFIG; j++) if (!strcmp(RG_FIGURES[j].id, want)) fid = j;
            }
            s |= fig_mask(fid, b);
        }
        ticks[pad] = s; present[pad] = 1;
    }
    if (fol) {
        present[1] = present[2] = 0;
        if (present[16]) ticks[16] = fk;
        if (present[3] && fs) ticks[3] = clap;
    }
    /* Density: real thinning (<0.5) / filling (>0.5). Variation 0 keeps the groove fixed (seed-independent). */
    {
        char ks[40]; int pd2;
        if (variation > 0) snprintf(ks, sizeof ks, "%d:%d", seed, bar_index); else snprintf(ks, sizeof ks, "0:0");
        for (pd2 = 1; pd2 <= 16; pd2++) {
            if (!present[pd2]) continue;
            rg_rng_t rng; int t; uint64_t ts = ticks[pd2];
            snprintf(key, sizeof key, "%s:P%d:dens", ks, pd2); rng_init(&rng, key);
            if (density < 0.5) {
                static const double fac[4] = { 1.0, 0.9, 0.7, 0.35 };
                double pr = (0.5 - density) * 2 * 0.97; uint64_t keep = 0;
                for (t = 0; t < BAR_TICKS; t++) {
                    if (!(ts >> t & 1)) continue;
                    int prot = ((pd2 == 1 || pd2 == 16) && t % 12 == 0) || ((pd2 == 2 || pd2 == 3) && (t == 12 || t == 36));
                    double r = rng_random(&rng);
                    if (prot || r >= pr * fac[strength(t)]) keep |= 1ULL << t;
                }
                ticks[pd2] = keep;
            } else if (density > 0.5) {
                double q = (density - 0.5) * 2 * 1.0; uint64_t add = ts;
                for (t = 0; t < BAR_TICKS; t++) {
                    double pr = 0.0;
                    if (ts >> t & 1) continue;
                    if (RG_PAD_MOTION[pd2] && t % 3 == 0) pr = q * (t % 6 == 0 ? 0.8 : 1.0);
                    else if ((pd2 == 1 || pd2 == 16) && t % 12 == 6) pr = q * 0.5;
                    else if (pd2 == 2 && (t == 39 || t == 42 || t == 45)) pr = q * 0.4;
                    else if ((pd2 == 8 || pd2 == 9 || pd2 == 10) && t >= 36 && t % 3 == 0 && t != 36) pr = q * 0.4;
                    if (pr > 0.0 && rng_random(&rng) < pr) add |= 1ULL << t;
                }
                ticks[pd2] = add;
            }
        }
    }
    /* Phrase fills: bar 4 of every 4 gets a tom fill, bar 1 may open with a crash (strength = variation) */
    if (variation > 0) {
        if (bar_index % 4 == 3) {
            static const int ft[5] = { 30, 33, 39, 42, 45 }, fp[5] = { 10, 10, 9, 8, 8 }; rg_rng_t rng; int i2;
            snprintf(key, sizeof key, "%d:%d:fill", seed, bar_index); rng_init(&rng, key);
            for (i2 = 0; i2 < 5; i2++) if (rng_random(&rng) < variation && present[fp[i2]]) ticks[fp[i2]] |= 1ULL << ft[i2];
        }
        if (bar_index % 4 == 0) {
            rg_rng_t rng; snprintf(key, sizeof key, "%d:%d:crash", seed, bar_index); rng_init(&rng, key);
            if (rng_random(&rng) < variation * 0.5 && present[11]) ticks[11] |= 1ULL;
        }
    }
    /* invariants (per-preset flags) */
    if (P->inv_kick && !fol) {
        if (present[1]) ticks[1] |= 1ULL;
        else if (present[16]) ticks[16] |= 1ULL;
    }
    if (P->inv_back) {
        if (present[2]) ticks[2] = (ticks[2] & (1ULL << 45)) | (1ULL << 12) | (1ULL << 36);
        if (present[3] && !fs) {
            uint64_t keep = ticks[3] & (1ULL << 45);
            if (base_q[3][1]) keep |= 1ULL << 12;
            if (base_q[3][3]) keep |= 1ULL << 36;
            ticks[3] = keep;
        }
    }
    if (!P->inv_early) {
        static const int noearly[] = { 4, 8, 9, 10, 11, 12, 13, 14 }; int i;
        for (i = 0; i < 8; i++) {
            pad = noearly[i];
            if (!present[pad]) continue;
            uint64_t m = ticks[pad] & ~((1ULL << 24) - 1);
            if (pad == 11 && (ticks[pad] & 1ULL)) m |= 1ULL;
            ticks[pad] = m;
        }
    }
    if (present[1] && popc(ticks[1]) > P->inv_maxkick) {
        int cand[BAR_TICKS], n = 0, i, j, t, keep0 = P->inv_kick, room = P->inv_maxkick - (keep0 ? 1 : 0); uint64_t m = keep0 ? 1ULL : 0ULL;
        for (t = keep0 ? 1 : 0; t < BAR_TICKS; t++) if (ticks[1] >> t & 1) cand[n++] = t;
        for (i = 1; i < n; i++) {                       /* sort by (-strength, t) */
            int v = cand[i];
            for (j = i - 1; j >= 0 && (strength(cand[j]) < strength(v) || (strength(cand[j]) == strength(v) && cand[j] > v)); j--) cand[j + 1] = cand[j];
            cand[j + 1] = v;
        }
        for (i = 0; i < room && i < n; i++) m |= 1ULL << cand[i];
        ticks[1] = m;
    }
    if (fol) {
        static const int gp[7] = { 4, 6, 8, 9, 10, 13, 14 }, oh[3] = { 6, 9, 3 }, pc[3] = { 9, 6, 3 }; int i;
        if (!fk && !fs) {                                /* nothing heard yet: plain eighth-note closed hat */
            memset(present, 0, sizeof present); present[5] = 1; ticks[5] = 0;
            for (i = 0; i < BAR_TICKS; i += 6) ticks[5] |= 1ULL << i;
        }
        if (present[16]) ticks[16] &= fk;
        if (present[3] && fs) ticks[3] &= clap;
        for (i = 0; i < 7; i++) if (present[gp[i]])
            ticks[gp[i]] = to_gaps(ticks[gp[i]], gp[i] == 6 ? fk : (fk | fs), gp[i] == 6 ? oh : pc);
        for (i = 1; i <= 16; i++) if (fol[2] >> i & 1) present[i] = 0;
    }
    if (present[5] && present[6]) ticks[5] &= ~ticks[6];
    /* events, sorted by (tick, "P<n>" string order) */
    static const int pad_order[16] = { 1, 10, 11, 12, 13, 14, 15, 16, 2, 3, 4, 5, 6, 7, 8, 9 };
    int n = 0, t, i;
    for (t = 0; t < BAR_TICKS; t++) for (i = 0; i < 16; i++) {
        pad = pad_order[i];
        if (!present[pad] || !(ticks[pad] >> t & 1)) continue;
        int v;
        {
            int cls = t % 12 == 0 ? 0 : t % 12 == 6 ? 1 : t % 3 == 0 ? 2 : 3;
            if ((pad == 2 || pad == 3) && t == 45) v = P->vel_ghost;
            else if (P->pvel[pad][cls] >= 0) v = P->pvel[pad][cls];
            else if (t % TPB == 0) v = P->vel_down;
            else v = P->vel_normal;
        }
        if (v < 1) { v = 1; }
        if (v > 127) { v = 127; }
        if (n < MAX_EV) { ev_out[n].tick = t; ev_out[n].pad = pad; ev_out[n].vel = v; n++; }
    }
    return beat_repeat(ev_out, n, seed, bar_index, rep_chance, rep_rate, rep_gate, rep_pos, rep_decay);
}

/* ---------- parameters ---------- */
enum { P_DENS, P_VAR, P_TRIP, P_STYLE, P_LAYERS, P_REGEN, P_SWAP, P_REPEAT, P_RATE, P_GATE, P_POS, P_DECAY, P_PLAY, P_FOLLOW, P_BPM, NP };
typedef struct { const char *key, *name, *tag; int lo, hi, def; const char *const *opts, *const *sopts; } prm_t;
static const char *const O_ONOFF[] = { "Off", "On" }, *const S_ONOFF[] = { "OFF", "ON" };
static const char *const O_RATE[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T" };
static const char *const O_GATE[] = { "1/2", "1", "2", "4" };
static const char *const O_REP[] = { "Off", "50%", "100%" };   /* only 3 steps: the knob is fast, so each step must be easy to hit (chance = index * 50%) */
static const char *const O_POS[] = { "Start", "Mid", "End", "Random", "Live" }, *const S_POS[] = { "STRT", "MID", "END", "RND", "LIVE" };
static const prm_t PRM[NP] = {
    { "density",   "Density",    "DENS", 0, 100, 50 , 0, 0 },
    { "variation", "Variation",  "VAR",  0, 100, 30 , 0, 0 },
    { "triplet",   "Triplet mix", "TRIP", 0, 100, 0 , 0, 0 },
    { "style",     "Style",      "STYL", 0, RG_NPRESET - 1, 0 , 0, 0 },
    { "layers",    "Layers",     "LAYR", 1, 16, 16 , 0, 0 },
    { "regen",     "Regen",      "NEW",  0, 1, 0 , 0, 0 },
    { "swap",      "Swap",       "SWAP", 0, 1, 0, O_ONOFF, S_ONOFF },
    { "repeat",    "Repeat",     "REP",  0, 2, 0, O_REP, O_REP },
    { "rate",      "Rate",       "RATE", 0, 4, 1, O_RATE, O_RATE },
    { "gate",      "Gate",       "GATE", 0, 3, 1, O_GATE, O_GATE },
    { "pos",       "Position",   "POS",  0, 4, 2, O_POS, S_POS },
    { "decay",     "Decay",      "DCY",  0, 100, 20 , 0, 0 },
    { "play",      "Play",       "PLAY", 0, 1, 1, O_ONOFF, S_ONOFF },
    { "follow",    "Follow",     "FLLW", 0, 1, 0, O_ONOFF, S_ONOFF },
    { "bpm_hint",  "BPM hint",   "BPM",  40, 220, 120 , 0, 0 },
};

typedef struct { int note, due; } pend_t;
#define NHEARD 16
#define NO_BAR (-1000)
/* What the user played in a transport bar: ticks of the kick (36), the snare (38) and the pads where many kits keep their
 * snare instead (37, 39, 40), plus the set of notes used. */
typedef struct { int bar; uint64_t m[3], used[2]; } heard_t;
typedef struct {
    int v[NP];
    int seed;
    rg_ev_t ev[MAX_EV]; int nev; int cur_bar;
    int l_pi, l_dens, l_var, l_trip, l_layers;       /* latched at bar start */
    int last_tick;                                   /* -2 = invalid / stopped */
    double free_beat;
    pend_t pend[NPEND]; int npend;
    uint8_t q[QN][3]; int qh, qt;
    rg_ev_t hist[128]; int hist_n;                   /* recently played events (absolute ticks), for Live repeat */
    int live_on, live_t0, live_L, live_ns; double live_f; rg_ev_t live_sl[MAX_EV];   /* Live repeat: captured slice (tick = offset in slice) */
    int off_at_bar;                                  /* captured: the clip takes over on the next bar */
    int hit[128];                                    /* notes passing through (clip or pads): frames their pad stays lit */
    heard_t heard[NHEARD]; uint64_t fol[3]; int fol_any, fol_go;          /* Follow: what was heard, and what this bar adapts to */
    unsigned st_seq; char st[40];
} inst_t;

static const midi_fx_api_v1_t g_api;
static const host_api_v1_t *g_host;

static int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
static void update_status(inst_t *I) {
    if (!I->v[P_PLAY]) { snprintf(I->st, sizeof I->st, "%s GEN OFF", RG_PRESETS[I->v[P_STYLE]].shortn); I->st_seq++; return; }
    if (I->v[P_FOLLOW]) {
        snprintf(I->st, sizeof I->st, "%s %s L%d #%d", RG_PRESETS[I->v[P_STYLE]].shortn, I->fol_any ? "FOLLOW" : "LISTEN", I->v[P_LAYERS], I->seed);
        I->st_seq++; return;
    }
    snprintf(I->st, sizeof I->st, "%s %dBPM L%d #%d", RG_PRESETS[I->v[P_STYLE]].shortn, RG_PRESETS[I->v[P_STYLE]].bpm, I->v[P_LAYERS], I->seed);
    I->st_seq++;
}
static void push(inst_t *I, int st, int d1, int d2) {
    int nx = (I->qt + 1) % QN; if (nx == I->qh) return;
    I->q[I->qt][0] = (uint8_t)st; I->q[I->qt][1] = (uint8_t)d1; I->q[I->qt][2] = (uint8_t)d2; I->qt = nx;
}
static int drain(inst_t *I, uint8_t out[][3], int lens[], int max) {
    int n = 0;
    while (I->qh != I->qt && n < max) { memcpy(out[n], I->q[I->qh], 3); lens[n] = 3; n++; I->qh = (I->qh + 1) % QN; }
    return n;
}
static void flush_pending(inst_t *I) {
    int i; for (i = 0; i < I->npend; i++) push(I, 0x89, I->pend[i].note, 0);
    I->npend = 0;
}
static int pad_note_sw(const inst_t *I, int pad) {      /* Swap: sounds trade pads in pairs inside the 16-pad kit; kick 36 and sub 41 stay (engine.SWAP_PAIRS) */
    static const uint8_t SW[16] = { 36, 39, 40, 37, 38, 41, 44, 47, 42, 48, 51, 43, 45, 50, 49, 46 };   /* notes 36-51 */
    int n = RG_PAD_NOTE[pad];
    return (I->v[P_SWAP] && n >= 36 && n < 52) ? SW[n - 36] : n;
}
static void set_value(inst_t *I, int i, int val) {
    val = clampi(val, PRM[i].lo, PRM[i].hi);
    if (i == P_REGEN) { I->seed++; I->v[i] = 0; update_status(I); return; }   /* Regen: trigger, new seed (icon, always back to 0) */
    if (i == P_BPM) return;
    int changed = I->v[i] != val;
    I->v[i] = val;
    if (i == P_STYLE && changed) {                       /* a new style brings its own feel (density, variation, triplet, layers) */
        const rg_preset_t *S = &RG_PRESETS[val];
        I->v[P_DENS] = S->def_dens; I->v[P_VAR] = S->def_var; I->v[P_TRIP] = S->def_trip; I->v[P_LAYERS] = S->def_layers;
    }
    if (i == P_PLAY) { I->off_at_bar = 0; if (changed) update_status(I); }
    if (i == P_FOLLOW && changed) update_status(I);
    if (i == P_STYLE || i == P_LAYERS) { I->v[P_BPM] = RG_PRESETS[I->v[P_STYLE]].bpm; update_status(I); }
}
/* ---------- Follow: learn the user's kick and snare from the notes passing through ---------- */
static heard_t *heard_at(inst_t *I, int bar) {
    heard_t *h = &I->heard[(bar + NHEARD) % NHEARD];
    return bar >= -8 && h->bar == bar ? h : NULL;
}
static heard_t *heard_open(inst_t *I, int bar) {
    heard_t *h = heard_at(I, bar);
    if (!h) { h = &I->heard[(bar + NHEARD) % NHEARD]; memset(h, 0, sizeof *h); h->bar = bar; }
    return h;
}
static int same_groove(const heard_t *a, const heard_t *b) { return !memcmp(a->m, b->m, sizeof a->m); }
static void hear(inst_t *I, int note, double beat) {
    static const int grid[7] = { 0, 3, 4, 6, 8, 9, 12 };   /* sixteenths and triplets: a hand-played hit snaps to the nearest */
    double x = beat * TPB; int b = (int)floor(beat + 1e-9), i, best = 0, t;
    for (i = 1; i < 7; i++) if (fabs(x - b * TPB - grid[i]) < fabs(x - b * TPB - grid[best])) best = i;
    t = b * TPB + grid[best];
    heard_t *h = heard_open(I, t / BAR_TICKS);
    h->used[note / 64] |= 1ULL << (note % 64);
    if (note >= 36 && note <= 40) I->fol_go = 1;
    if (note >= 36 && note <= 40) h->m[note == 36 ? 0 : note == 38 ? 1 : 2] |= 1ULL << (t % BAR_TICKS);
}
/* Length of the user's phrase (1, 2 or 4 bars) seen from `bar`: the one that explains the last 4 bars best, shortest on a tie. */
static int follow_period(inst_t *I, int bar) {
    static const int P[3] = { 1, 2, 4 }; int i, k, best = 0, bm = 99;
    for (i = 0; i < 3; i++) {
        int miss = 0;
        if (!heard_at(I, bar - P[i])) continue;
        for (k = 1; k <= 4; k++) {
            heard_t *a = heard_at(I, bar - k), *b = heard_at(I, bar - k - P[i]);
            if (a && b && !same_groove(a, b)) miss++;
        }
        if (miss < bm) { bm = miss; best = P[i]; }
    }
    return best;
}
/* Returns 0 while the phrase has no kick or snare at all: the generator then stays silent, so a new clip starts quiet. */
static int follow_predict(inst_t *I, int bar, uint64_t m[3]) {
    int p = follow_period(I, bar), k; heard_t *h = p ? heard_at(I, bar - p) : NULL; uint64_t main_snare = 0, any = 0, used[2] = { 0, 0 };
    m[0] = m[1] = m[2] = 0;
    if (!h) return 0;
    for (k = 1; k <= p; k++) {
        heard_t *q = heard_at(I, bar - k);
        if (q) { main_snare |= q->m[1]; any |= q->m[0] | q->m[1] | q->m[2]; used[0] |= q->used[0]; used[1] |= q->used[1]; }
    }
    m[0] = h->m[0]; m[1] = main_snare ? h->m[1] : h->m[2];
    for (k = 1; k <= 16; k++) { int n = pad_note_sw(I, k); if (used[n / 64] >> (n % 64) & 1) m[2] |= 1ULL << k; }
    return any != 0;
}
/* Transport stopped during `bar`: lay the phrase out before bar 0, so the next Play starts already adapted. */
static void follow_rewind(inst_t *I, int bar) {
    heard_t nw[8]; int p = bar > 0 ? follow_period(I, bar) : 0, j, c;
    if (p) for (j = -8; j < 0; j++) {
        heard_t *h;
        c = bar - p; while ((c - j) % p) c++;
        h = heard_at(I, c); memset(&nw[j + 8], 0, sizeof nw[0]); if (h) nw[j + 8] = *h;
        nw[j + 8].bar = j;
    }
    for (j = 0; j < NHEARD; j++) if (p || I->heard[j].bar >= 0) I->heard[j].bar = NO_BAR;
    if (p) for (j = 0; j < 8; j++) I->heard[(nw[j].bar + NHEARD) % NHEARD] = nw[j];
}
static void latch_bar(inst_t *I, int bar) {
    int had = I->fol_any;
    heard_t *now = heard_at(I, bar - 1), *old = bar >= 1 && bar <= 8 ? heard_at(I, bar - 9) : NULL; int j;
    if (now && old && !same_groove(now, old))   /* not the phrase remembered from the last Play: forget it */
        for (j = 0; j < NHEARD; j++) if (I->heard[j].bar < 0) I->heard[j].bar = NO_BAR;
    I->fol_any = follow_predict(I, bar, I->fol); heard_open(I, bar);
    if (I->v[P_FOLLOW] && had != I->fol_any) update_status(I);
    I->l_pi = I->v[P_STYLE]; I->l_dens = I->v[P_DENS]; I->l_var = I->v[P_VAR]; I->l_trip = I->v[P_TRIP]; I->l_layers = I->v[P_LAYERS];
    I->nev = rg_generate_bar(I->l_pi, I->l_dens / 100.0, I->l_var / 100.0, I->l_layers, I->l_trip / 100.0, I->seed, bar,
                             I->v[P_REPEAT] * 0.5, I->v[P_RATE], I->v[P_GATE], I->v[P_POS], I->v[P_DECAY] / 100.0,
                             I->v[P_FOLLOW] ? I->fol : NULL, I->ev);
    if (I->v[P_FOLLOW] && !I->fol_any) I->nev = 0;
    I->cur_bar = bar;
}
static void fire(inst_t *I, int tick, int pad, int vel) {
    int note = pad_note_sw(I, pad), len = (pad == 6 || pad == 11 || pad == 12 || pad == 16) ? 6 : 3, j;
    for (j = 0; j < I->npend; j++) if (I->pend[j].note == note) {   /* retrigger: release first */
        push(I, 0x89, note, 0); I->pend[j] = I->pend[--I->npend]; break;
    }
    if (I->npend >= NPEND) return;
    push(I, 0x99, note, vel);
    I->pend[I->npend].note = note; I->pend[I->npend].due = tick + len; I->npend++;
}
static void hist_add(inst_t *I, int tick, int pad, int vel) {
    int i, k = 0;
    if (I->hist_n >= 128) {                                           /* drop everything older than 48 ticks */
        for (i = 0; i < I->hist_n; i++) if (I->hist[i].tick >= tick - 48) I->hist[k++] = I->hist[i];
        I->hist_n = k;
        if (I->hist_n >= 128) { memmove(I->hist, I->hist + 1, 127 * sizeof(rg_ev_t)); I->hist_n = 127; }
    }
    I->hist[I->hist_n].tick = tick; I->hist[I->hist_n].pad = pad; I->hist[I->hist_n].vel = vel; I->hist_n++;
}
/* Live repeat: the moment it is switched on, the slice that just played is captured and looped (softer each time) until it is switched off. */
static void live_start(inst_t *I, int tick) {
    int L = REP_RATE_T[I->v[P_RATE]], i, ns = 0, tm = -1;
    for (i = 0; i < I->hist_n; i++) if (I->hist[i].tick >= tick - L && I->hist[i].tick < tick) {
        I->live_sl[ns] = I->hist[i]; I->live_sl[ns].tick = I->hist[i].tick - (tick - L); ns++;
    }
    if (!ns) {                                                        /* quiet slice: grab the most recent tick that had notes (within 2 beats) */
        for (i = 0; i < I->hist_n; i++) if (I->hist[i].tick < tick && I->hist[i].tick >= tick - 24 && I->hist[i].tick > tm) tm = I->hist[i].tick;
        if (tm < 0) return;                                           /* nothing played yet: stay armed, try again next tick */
        for (i = 0; i < I->hist_n; i++) if (I->hist[i].tick == tm) { I->live_sl[ns] = I->hist[i]; I->live_sl[ns].tick = 0; ns++; }
    }
    I->live_ns = ns; I->live_L = L; I->live_t0 = tick; I->live_f = 1.0; I->live_on = 1;
}
static void live_play(inst_t *I, int tick) {
    int ph = (tick - I->live_t0) % I->live_L, i;
    if (ph == 0 && tick > I->live_t0) I->live_f *= (1.0 - I->v[P_DECAY] / 100.0);
    for (i = 0; i < I->live_ns; i++) if (I->live_sl[i].tick == ph) {
        int v = (int)((double)I->live_sl[i].vel * I->live_f); if (v < 1) v = 1; if (v > 127) v = 127;
        fire(I, tick, I->live_sl[i].pad, v);
    }
}
static void emit_tick(inst_t *I, int tick) {
    int bar = tick / BAR_TICKS, bt = tick % BAR_TICKS, i, act;
    for (i = 0; i < I->npend; ) {                       /* note-offs due now (or earlier) */
        if (I->pend[i].due <= tick) { push(I, 0x89, I->pend[i].note, 0); I->pend[i] = I->pend[--I->npend]; } else i++;
    }
    if (bar != I->cur_bar) {
        if (I->off_at_bar) set_value(I, P_PLAY, 0);
        latch_bar(I, bar);
    }
    if (!I->v[P_PLAY]) { I->live_on = 0; I->hist_n = 0; return; }
    if (I->v[P_FOLLOW] && !I->fol_go) return;           /* silent from Play to the first kick or snare: this may be a new, empty clip */
    act = (I->v[P_POS] == 4 && I->v[P_REPEAT] > 0);
    if (!act) I->live_on = 0;
    else if (!I->live_on) live_start(I, tick);
    if (I->live_on) { live_play(I, tick); return; }     /* Live repeat replaces the groove while it is on */
    for (i = 0; i < I->nev; i++) {
        if (I->ev[i].tick != bt) continue;
        fire(I, tick, I->ev[i].pad, I->ev[i].vel);
        hist_add(I, tick, I->ev[i].pad, I->ev[i].vel);
    }
}

static void *rg_create(const char *dir, const char *cfg) {
    inst_t *I = (inst_t *)calloc(1, sizeof *I); int i;
    (void)dir; (void)cfg;
    if (!I) return NULL;
    for (i = 0; i < NP; i++) I->v[i] = PRM[i].def;
    I->v[P_BPM] = RG_PRESETS[I->v[P_STYLE]].bpm;
    I->seed = 1; I->cur_bar = -1; I->last_tick = -2;
    for (i = 0; i < NHEARD; i++) I->heard[i].bar = NO_BAR;
    update_status(I);
    return I;
}
static void rg_destroy(void *p) { free(p); }

#define HIT_FRAMES 4000                                 /* ~90 ms: long enough for the LED poll to see it, short enough for 16ths to blink */
static int rg_process(void *p, const uint8_t *m, int len, uint8_t out[][3], int lens[], int max) {
    inst_t *I = (inst_t *)p;
    if (len < 1 || len > 3 || max < 1) return 0;
    if (I && len == 3 && (m[0] & 0xF0) == 0x90 && m[2] && m[1] < 128) {
        I->hit[m[1]] = HIT_FRAMES;
        {
            double b = (g_host && g_host->get_beat_position) ? g_host->get_beat_position() : (I->last_tick >= 0 ? I->free_beat : -1.0);
            if (b >= 0.0) hear(I, m[1], b);
        }
    }
    memset(out[0], 0, 3); memcpy(out[0], m, (size_t)len); lens[0] = len;
    return 1;
}

/* Movy only: report each generated note so the Capture button can keep the beat (it makes no sound). A host with
 * midi_inject_to_move is plain Schwung, where midi_send_internal would play the note a second time: say nothing there. */
static void report(const uint8_t m[3]) {
    uint8_t pk[4];
    if (!g_host || g_host->midi_inject_to_move || !g_host->midi_send_internal) return;
    pk[0] = m[0] >> 4; pk[1] = m[0]; pk[2] = m[1]; pk[3] = m[2];
    g_host->midi_send_internal(pk, 4);
}

static int rg_tick(void *p, int frames, int sr, uint8_t out[][3], int lens[], int max) {
    inst_t *I = (inst_t *)p; double beat = -1.0;
    if (!I) return 0;
    { int h; for (h = 0; h < 128; h++) if (I->hit[h] > 0) I->hit[h] -= frames; }
    if (g_host && g_host->get_beat_position) beat = g_host->get_beat_position();
    else if (g_host && g_host->get_clock_status && g_host->get_clock_status() == MOVE_CLOCK_STATUS_RUNNING) {
        double bpm = 120.0;
        if (g_host->get_bpm) { double b = (double)g_host->get_bpm(); if (b > 20.0 && b < 400.0) bpm = b; }
        I->free_beat += (double)frames / (double)(sr > 0 ? sr : 44100) * bpm / 60.0;
        beat = I->free_beat;
    } else I->free_beat = 0;
    if (beat < 0.0) {                                   /* transport stopped */
        if (I->last_tick != -2) follow_rewind(I, I->cur_bar);
        I->fol_go = 0;
        flush_pending(I); I->last_tick = -2; I->cur_bar = -1; I->live_on = 0; I->hist_n = 0;
        if (I->off_at_bar) set_value(I, P_PLAY, 0);
    } else {
        int tp = (int)floor(beat * TPB + 1e-6);
        if (I->last_tick == -2 || tp < I->last_tick) I->last_tick = tp - 1;   /* start / loop jump: resync */
        if (tp - I->last_tick > TPB) I->last_tick = tp - TPB;                 /* cap catch-up */
        while (I->last_tick < tp) { I->last_tick++; emit_tick(I, I->last_tick); }
    }
    {
        int n = drain(I, out, lens, max), i;
        for (i = 0; i < n; i++) report(out[i]);
        return n;
    }
}

#define RET(...) return snprintf(buf, (size_t)len, __VA_ARGS__)
static void rg_set(void *p, const char *k, const char *v) {
    inst_t *I = (inst_t *)p; int i;
    if (!I || !k || !v) return;
    if (!strcmp(k, "captured")) {                       /* Movy: this beat is now in the clip; stop or it sounds twice */
        if (!strcmp(v, "bar")) I->off_at_bar = 1; else set_value(I, P_PLAY, 0);
        return;
    }
    if (!strcmp(k, "state")) {                          /* exact restore: style first (it resets the feel), then every value, then the seed */
        const char *f;
        static const int ORDER[] = { P_STYLE, P_DENS, P_VAR, P_TRIP, P_LAYERS, P_SWAP, P_REPEAT, P_RATE, P_GATE, P_POS, P_DECAY, P_PLAY, P_FOLLOW };
        int o;
        for (o = 0; o < 13; o++) {
            char q[32]; snprintf(q, sizeof q, "\"%s\":", PRM[ORDER[o]].key);
            if ((f = strstr(v, q))) set_value(I, ORDER[o], atoi(f + strlen(q)));
        }
        if ((f = strstr(v, "\"seed\":"))) I->seed = atoi(f + 7);
        return;
    }
    for (i = 0; i < NP; i++) if (!strcmp(k, PRM[i].key)) {
        int val = atoi(v);
        if (i == P_STYLE) { int j; for (j = 0; j < RG_NPRESET; j++) if (!strcmp(v, RG_PRESETS[j].id)) val = j; }
        if (PRM[i].opts) { int j; for (j = 0; j <= PRM[i].hi - PRM[i].lo; j++) if (!strcmp(v, PRM[i].opts[j])) val = PRM[i].lo + j; }
        set_value(I, i, val); return;
    }
}


static int rg_get(void *p, const char *k, char *buf, int len) {
    inst_t *I = (inst_t *)p; int i;
    if (!I || !k || !buf || len <= 0) return -1;
    if (!strncmp(k, "debug_bar:", 10)) {
        char id[40]; int seed, bar, layers, pi = -1, n, j; double d, v, t; rg_ev_t ev[MAX_EV]; int pos = 0;
        double rc = 0.0, rd = 0.2; int rr = 1, rg = 1, rp = 2, ns;
        ns = sscanf(k + 10, "%39[^:]:%d:%d:%d:%lf:%lf:%lf:%lf:%d:%d:%d:%lf", id, &seed, &bar, &layers, &d, &v, &t, &rc, &rr, &rg, &rp, &rd);
        if (!strncmp(k + 10, "F:", 2)) {                /* F:style:seed:bar:layers:density:variation:kick:snare:muted pads (hex) */
            unsigned long long mk, ms, mp; uint64_t fm[3];
            if (sscanf(k + 12, "%39[^:]:%d:%d:%d:%lf:%lf:%llx:%llx:%llx", id, &seed, &bar, &layers, &d, &v, &mk, &ms, &mp) != 9) return -1;
            for (j = 0; j < RG_NPRESET; j++) if (!strcmp(id, RG_PRESETS[j].id)) pi = j;
            if (pi < 0) return -1;
            fm[0] = mk; fm[1] = ms; fm[2] = mp;
            n = rg_generate_bar(pi, d, v, layers, 0.0, seed, bar, 0.0, 1, 1, 2, 0.2, fm, ev);
            goto dump;
        }
        if (ns != 7 && ns != 12) return -1;
        for (j = 0; j < RG_NPRESET; j++) if (!strcmp(id, RG_PRESETS[j].id)) pi = j;
        if (pi < 0) return -1;
        n = rg_generate_bar(pi, d, v, layers, t, seed, bar, rc, rr, rg, rp, rd, NULL, ev);
    dump:
        buf[0] = 0;
        for (j = 0; j < n; j++) {
            int w = snprintf(buf + pos, (size_t)(len - pos), "%s%d:%d:%d", j ? " " : "", ev[j].tick, ev[j].pad, ev[j].vel);
            if (w < 0 || w >= len - pos) return -1;
            pos += w;
        }
        return pos;
    }
    if (!strcmp(k, "state"))
        RET("{\"style\":%d,\"density\":%d,\"variation\":%d,\"triplet\":%d,\"layers\":%d,\"swap\":%d,\"repeat\":%d,\"rate\":%d,\"gate\":%d,\"pos\":%d,\"decay\":%d,\"play\":%d,\"follow\":%d,\"seed\":%d}",
            I->v[P_STYLE], I->v[P_DENS], I->v[P_VAR], I->v[P_TRIP], I->v[P_LAYERS], I->v[P_SWAP], I->v[P_REPEAT], I->v[P_RATE], I->v[P_GATE], I->v[P_POS], I->v[P_DECAY], I->v[P_PLAY], I->v[P_FOLLOW], I->seed);
    for (i = 0; i < NP; i++) if (!strcmp(k, PRM[i].key)) {
        if (i == P_STYLE) RET("%s", RG_PRESETS[I->v[i]].id);
        if (PRM[i].opts) RET("%s", PRM[i].opts[I->v[i] - PRM[i].lo]);
        RET("%d", I->v[i]);
    }
    if (!strcmp(k, "step_leds") || !strcmp(k, "pad_leds")) {
        /* Pattern view, one colour per instrument (not note flashes).
         * pad_leds: 32 rack pads (note 36+v), lit in the colour of their instrument when it plays in this bar, dim grey otherwise.
         * step_leds: 16 steps, coloured by the most important instrument hitting that step; playhead = white on empty steps. */
        /* one distinct hue per instrument (palette indices checked on the Move mirror) */
        static const uint8_t COL[17] = { 0, 127 /*P1 kick red*/, 125 /*P2 snare blue*/, 46 /*P3 clap cyan*/, 23 /*P4 rim violet*/,
            7 /*P5 closed hat yellow*/, 38 /*P6 open hat light orange*/, 9 /*P7 shaker lime*/, 3 /*P8 low tom orange*/, 28 /*P9 mid tom brown*/, 37 /*P10 hi tom salmon*/,
            15 /*P11 crash teal*/, 16 /*P12 ride sky blue*/, 26 /*P13 cowbell magenta*/, 30 /*P14 woodblock olive*/, 126 /*P15 tamb green*/, 25 /*P16 sub pink-red*/ };
        static const uint8_t DIM[17] = { 0, 67, 101, 96, 107, 73, 71, 87, 71, 78, 73, 96, 103, 111, 78, 85, 68 };   /* same hue, ~30% */
        static const int PRIO[16] = { 1, 16, 2, 3, 5, 6, 7, 15, 4, 8, 9, 10, 11, 12, 13, 14 };
        rg_ev_t pv[MAX_EV]; const rg_ev_t *e = I->ev; int n = I->nev, j, s2, v; unsigned stepmask[16], padmask = 0;
        if (I->last_tick == -2 || I->cur_bar < 0)          /* stopped: preview the pattern the next bar will have */
            { uint64_t fm[3]; int any = follow_predict(I, 0, fm);
              n = rg_generate_bar(I->v[P_STYLE], I->v[P_DENS] / 100.0, I->v[P_VAR] / 100.0, I->v[P_LAYERS], I->v[P_TRIP] / 100.0, I->seed, 0,
                                    I->v[P_REPEAT] * 0.5, I->v[P_RATE], I->v[P_GATE], I->v[P_POS], I->v[P_DECAY] / 100.0, I->v[P_FOLLOW] ? fm : NULL, pv); if (I->v[P_FOLLOW] && !any) n = 0; e = pv; }
        if (!I->v[P_PLAY]) {                               /* generator off: the clip plays. Its steps are Movy's to paint; pads light as they sound */
            if (!strcmp(k, "step_leds")) { if (len > 0) buf[0] = 0; return 0; }
            n = 0;
        }
        if (I->v[P_FOLLOW] && !strcmp(k, "step_leds")) { buf[0] = 0; return 0; }   /* the steps are where the user writes kick and snare */
        memset(stepmask, 0, sizeof stepmask);
        for (j = 0; j < n; j++) {                           /* tick -> step: 0,3,6,9 binary slots; triplet 4 -> step 1, 8 -> step 3 */
            int st = (e[j].tick % TPB + 1) / 3;
            stepmask[(e[j].tick / TPB) * 4 + (st > 3 ? 3 : st)] |= 1u << e[j].pad;
            padmask |= 1u << e[j].pad;
        }
        if (!strcmp(k, "pad_leds")) {
            int col[32], p;
            if (len < 65) return -1;
            for (p = 0; p < 32; p++) col[p] = 115;           /* no instrument on this pad: dim blue, never off */
            for (p = 1; p <= 16; p++) {                      /* reference pass: both banks show every instrument, dim */
                int a = RG_PAD_NOTE[p] - 36, bnk = RG_PAD_NOTE[p] + 16 - 36;
                if (a >= 0 && a < 32) col[a] = DIM[p];
                if (bnk >= 0 && bnk < 32) col[bnk] = DIM[p];
            }
            for (p = 1; p <= 16; p++) {                      /* active pass: where the sound really is (Swap), bright if it plays this bar */
                int v = pad_note_sw(I, p) - 36;
                if (v >= 0 && v < 32) col[v] = (padmask >> p & 1u) ? COL[p] : DIM[p];
            }
            if (!I->v[P_PLAY] || I->v[P_FOLLOW]) for (v = 0; v < 32; v++) if (I->hit[36 + v] > 0) {
                int c = 120;                                 /* a sound outside the kit: white */
                for (p = 1; p <= 16; p++) if (RG_PAD_NOTE[p] == 36 + v || RG_PAD_NOTE[p] + 16 == 36 + v) { c = COL[p]; if (pad_note_sw(I, p) == 36 + v) break; }
                col[v] = c;
            }
            for (v = 0; v < 32; v++) snprintf(buf + v * 2, 3, "%02X", col[v]);
            return 64;
        }
        if (len < 33) return -1;
        int play = (I->last_tick >= 0) ? (I->last_tick % BAR_TICKS) / 3 : -1;
        for (s2 = 0; s2 < 16; s2++) {
            int c = (s2 % 4 == 0) ? 115 : 119, p;           /* empty step: dim blue on each beat start, near-black elsewhere */
            for (p = 0; p < 16; p++) if (stepmask[s2] >> PRIO[p] & 1u) { c = COL[PRIO[p]]; break; }
            if (s2 == play && !stepmask[s2]) c = 120;
            snprintf(buf + s2 * 2, 3, "%02X", c);
        }
        return 32;
    }
    if (!strcmp(k, "status_text")) RET("%u:%s", I->st_seq, I->st);
    if (!strcmp(k, "chain_params")) {
        int n = snprintf(buf, (size_t)len, "[");
        for (i = 0; i < NP && n < len; i++) {
            const prm_t *q = &PRM[i];
            n += snprintf(buf + n, (size_t)(len - n), "%s{\"key\":\"%s\",\"name\":\"%s\",\"short_name\":\"%s\",", i ? "," : "", q->key, q->name, q->tag);
            if (i == P_STYLE) {
                int j;
                n += snprintf(buf + n, (size_t)(len - n), "\"type\":\"enum\",\"options_as_string\":true,\"options\":[");
                for (j = 0; j < RG_NPRESET && n < len; j++) n += snprintf(buf + n, (size_t)(len - n), "%s\"%s\"", j ? "," : "", RG_PRESETS[j].id);
                n += snprintf(buf + n, (size_t)(len - n), "],\"short_options\":[");
                for (j = 0; j < RG_NPRESET && n < len; j++) n += snprintf(buf + n, (size_t)(len - n), "%s\"%s\"", j ? "," : "", RG_PRESETS[j].shortn);
                n += snprintf(buf + n, (size_t)(len - n), "],\"peek\":false,\"default\":%d}", q->def);
            } else if (q->opts) {
                int j;
                n += snprintf(buf + n, (size_t)(len - n), "\"type\":\"enum\",\"options_as_string\":true,\"options\":[");
                for (j = 0; j <= q->hi - q->lo && n < len; j++) n += snprintf(buf + n, (size_t)(len - n), "%s\"%s\"", j ? "," : "", q->opts[j]);
                n += snprintf(buf + n, (size_t)(len - n), "],\"short_options\":[");
                for (j = 0; j <= q->hi - q->lo && n < len; j++) n += snprintf(buf + n, (size_t)(len - n), "%s\"%s\"", j ? "," : "", q->sopts[j]);
                n += snprintf(buf + n, (size_t)(len - n), "],\"peek\":false,\"default\":%d}", q->def);
            } else n += snprintf(buf + n, (size_t)(len - n), "\"type\":\"int\",\"min\":%d,\"max\":%d,\"default\":%d,\"step\":1%s}", q->lo, q->hi, q->def, i == P_BPM ? ",\"readonly\":true" : "");
        }
        if (n < len) n += snprintf(buf + n, (size_t)(len - n), "]");
        return n < len ? n : -1;
    }
    return -1;
}

static const midi_fx_api_v1_t g_api = {
    .api_version = MIDI_FX_API_VERSION, .create_instance = rg_create, .destroy_instance = rg_destroy,
    .process_midi = rg_process, .tick = rg_tick, .set_param = rg_set, .get_param = rg_get
};
midi_fx_api_v1_t *move_midi_fx_init(const struct host_api_v1 *host) { g_host = host; return (midi_fx_api_v1_t *)&g_api; }
