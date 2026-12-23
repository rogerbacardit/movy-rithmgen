/* Host test: dlopen RithmGen; golden comparison against tools/engine.py, clocked run, stop, regen, passthrough. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include "host/midi_fx_api_v1.h"
#include "host/plugin_api_v1.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 30) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static midi_fx_api_v1_t *A; static void *S;
static double g_beat = -1.0;
static double fake_beat(void) { return g_beat; }
static int g_nrep; static host_api_v1_t *host_ref;
static int fake_send(const uint8_t *m, int len) { if (len == 4 && (m[0] == 8 || m[0] == 9) && m[1] >> 4 == m[0]) g_nrep++; return len; }
static char *gp(const char *k) { static char b[16384]; b[0] = 0; A->get_param(S, k, b, sizeof b); return b; }
static void sp(const char *k, const char *v) { A->set_param(S, k, v); }

typedef struct { int tick, note, vel, on; } rec_t;
static rec_t R[20000]; static int NR;
static int onstate[128];

/* run `bars` bars at 120 BPM in 128-frame blocks starting at beat `b0`; records every emitted message with the tick it landed in */
static void run(double b0, int bars) {
    const double bpb = 128.0 / 44100.0 * 120.0 / 60.0;
    double b = b0;
    double end = b0 + bars * 4.0;
    uint8_t o[MIDI_FX_MAX_OUT_MSGS][3]; int l[MIDI_FX_MAX_OUT_MSGS];
    while (b < end) {
        g_beat = b;
        int n = A->tick(S, 128, 44100, o, l, MIDI_FX_MAX_OUT_MSGS), i;
        CHECK(n <= MIDI_FX_MAX_OUT_MSGS, "too many msgs");
        for (i = 0; i < n; i++) {
            int on = (o[i][0] == 0x99 && o[i][2]);
            CHECK(on || o[i][0] == 0x89, "unexpected status %02X", o[i][0]);
            if (NR < 20000) { R[NR].tick = (int)(b * 12 + 1e-6); R[NR].note = o[i][1]; R[NR].vel = o[i][2]; R[NR].on = on; NR++; }
            CHECK(o[i][1] >= 36 && o[i][1] <= 51, "note %d is outside a 16-pad kit", o[i][1]);
            if (on) { CHECK(onstate[o[i][1]] == 0, "double note-on %d", o[i][1]); onstate[o[i][1]] = 1; }
            else { CHECK(onstate[o[i][1]] == 1, "stray note-off %d", o[i][1]); onstate[o[i][1]] = 0; }
        }
        b += bpb;
    }
}
static int allclear(void) { int i; for (i = 0; i < 128; i++) if (onstate[i]) return 0; return 1; }

static int parse_events(const char *s, int tick0, int *t, int *pad, int *vel) {
    int n = 0; (void)tick0;
    while (*s) {
        int a, b, c, k;
        if (sscanf(s, "%d:%d:%d%n", &a, &b, &c, &k) != 3) break;
        t[n] = a; pad[n] = b; vel[n] = c; n++; s += k; while (*s == ' ') s++;
    }
    return n;
}
static int pad_note[17] = {0, 36, 38, 39, 37, 42, 46, 44, 43, 45, 47, 49, 51, 48, 40, 50, 41};

int main(int argc, char **argv) {
    static host_api_v1_t host; FILE *f; static char line[16384]; int gl = 0, gfail = 0;
    if (argc < 2) return 2;
    void *h = dlopen(argv[1], RTLD_NOW); if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
    midi_fx_init_fn init = (midi_fx_init_fn)dlsym(h, MIDI_FX_INIT_SYMBOL);
    host.get_beat_position = fake_beat; host.midi_send_internal = fake_send; host_ref = &host;
    A = init(&host); S = A->create_instance(".", NULL); CHECK(S != NULL, "create");

    /* (a) golden */
    f = fopen(argc > 2 ? argv[2] : "test/golden.txt", "r"); if (!f) { printf("no test/golden.txt\n"); return 1; }
    while (fgets(line, sizeof line, f)) {
        char pre[40], d[16], v[16], t[16], rc[16], rr[16], rg[16], rp[16], rd[16], key[256], *bar_, *exp, *bp; int seed, bar, layers, k, ns;
        size_t ln = strlen(line); while (ln && (line[ln - 1] == '\n' || line[ln - 1] == '\r')) line[--ln] = 0;
        if (line[0] == 'F') {                       /* Follow */
            char *q; bp = strstr(line, " | "); if (!bp) { bp = strstr(line, " |"); }
            if (!bp) { CHECK(0, "bad follow line"); continue; }
            exp = bp + 2; while (*exp == ' ') exp++;
            *bp = 0; for (q = line; *q; q++) if (*q == ' ') *q = ':';
            snprintf(key, sizeof key, "debug_bar:%s", line); gl++;
            if (strcmp(gp(key), exp) != 0) { gfail++; CHECK(0, "golden mismatch: %s\n  want: %s\n  got:  %s", key, exp, gp(key)); }
            continue;
        }
        bp = strchr(line, '|'); if (!bp) { CHECK(0, "bad golden line %d", gl); continue; }
        *bp = 0; k = (int)(bp - line) + 1;
        ns = sscanf(line, "%39s %d %d %d %15s %15s %15s %15s %15s %15s %15s %15s", pre, &seed, &bar, &layers, d, v, t, rc, rr, rg, rp, rd);
        if (ns == 12) snprintf(key, sizeof key, "debug_bar:%s:%d:%d:%d:%s:%s:%s:%s:%s:%s:%s:%s", pre, seed, bar, layers, d, v, t, rc, rr, rg, rp, rd);
        else if (ns == 7) snprintf(key, sizeof key, "debug_bar:%s:%d:%d:%d:%s:%s:%s", pre, seed, bar, layers, d, v, t);
        else { CHECK(0, "bad golden line %d", gl); continue; }
        (void)bar_;
        exp = line + k; while (*exp == ' ') exp++;
        gl++;
        if (strcmp(gp(key), exp) != 0) { gfail++; CHECK(0, "golden mismatch: %s\n  want: %s\n  got:  %s", key, exp, gp(key)); }
    }
    fclose(f);
    CHECK(gl > 3000, "golden lines %d", gl);

    /* (b) clocked run, french_touch seed 1, density 50 var 30 trip 0 layers 4: events land on the right ticks */
    {
        int t[256], pad[256], vel[256], n, bar, i, j, ons = 0, offs = 0;
        sp("variation", "0"); sp("style", "french_touch"); sp("layers", "4"); sp("density", "50"); sp("triplet", "0");
        NR = 0; memset(onstate, 0, sizeof onstate);
        run(0.0, 4);
        for (bar = 0; bar < 3; bar++) {   /* bar 3 is cut short by the loop end (note-offs); check bars 0..2 */
            char key[128]; snprintf(key, sizeof key, "debug_bar:french_touch:1:%d:4:0.5:0.0:0.0", bar);
            n = parse_events(gp(key), 0, t, pad, vel);
            CHECK(n > 0, "events in bar %d", bar);
            for (i = 0; i < n; i++) {
                int found = 0;
                for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == bar * 48 + t[i] && R[j].note == pad_note[pad[i]] && R[j].vel == vel[i]) found++;
                CHECK(found == 1, "bar %d tick %d pad %d expected once, found %d", bar, t[i], pad[i], found);
            }
        }
        for (j = 0; j < NR; j++) { if (R[j].on) ons++; else offs++; }
        run(16.0, 1); (void)offs; /* settle; then stop */
        g_beat = -1.0; { uint8_t o[16][3]; int l[16], k, nn = A->tick(S, 128, 44100, o, l, 16);
            for (k = 0; k < nn; k++) if (o[k][0] == 0x89) onstate[o[k][1]] = 0; else CHECK(0, "note-on on stop"); }
        { uint8_t o[16][3]; int l[16], k, nn; for (k = 0; k < 4; k++) { nn = A->tick(S, 128, 44100, o, l, 16); for (i = 0; i < nn; i++) if (o[i][0] == 0x89) onstate[o[i][1]] = 0; } }
        CHECK(ons > 20, "note-ons %d", ons);
        CHECK(allclear(), "(c) stop must release everything");
    }
    /* every note-on had exactly one off 3 or 6 ticks later is enforced via onstate; check hat length explicitly */
    {
        int j, k, ok = 1;
        for (j = 0; j < NR; j++) if (R[j].on && R[j].note == 42) {
            for (k = j + 1; k < NR; k++) if (!R[k].on && R[k].note == 42) { if (R[k].tick - R[j].tick != 3) ok = 0; break; }
        }
        CHECK(ok, "closed hat length is 3 ticks");
    }

    /* (c) stop in the middle of notes: onset then stop releases */
    {
        uint8_t o[16][3]; int l[16], n, i, any = 0;
        sp("variation", "0"); memset(onstate, 0, sizeof onstate);
        g_beat = 0.0; n = A->tick(S, 128, 44100, o, l, 16);
        for (i = 0; i < n; i++) if (o[i][0] == 0x99) { onstate[o[i][1]] = 1; any = 1; }
        CHECK(any, "note-ons at tick 0");
        g_beat = -1.0; n = A->tick(S, 128, 44100, o, l, 16);
        for (i = 0; i < n; i++) if (o[i][0] == 0x89) onstate[o[i][1]] = 0;
        CHECK(allclear(), "stop releases pending notes");
    }

    /* (e) variation 0: bars repeat identically (apart from the bar_index-seeded probability pads, none in P1..) */
    {
        int i, same = 1, diff = 0; sp("variation", "0"); sp("triplet", "0"); sp("style", "french_touch"); sp("layers", "2");
        NR = 0; memset(onstate, 0, sizeof onstate);
        run(0.0, 3);
        for (i = 0; i < NR; i++) if (R[i].on && R[i].tick < 48) {
            int j, c = 0; for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == R[i].tick + 48 && R[j].note == R[i].note && R[j].vel == R[i].vel) c++;
            if (c != 1) same = 0;
        }
        (void)diff;
        CHECK(same, "variation 0: bar 1 equals bar 0");
        g_beat = -1.0; { uint8_t o[16][3]; int l[16]; A->tick(S, 128, 44100, o, l, 16); } memset(onstate, 0, sizeof onstate);
    }

    /* (d) regen changes the seed so the next bar differs at variation 100 */
    {
        char b0[1024], b1[1024]; int differ = 0, s;
        sp("variation", "100"); sp("density", "50"); sp("layers", "4");
        for (s = 0; s < 6 && !differ; s++) {
            char k0[128], k1[128]; int sd = s + 1;
            snprintf(k0, sizeof k0, "debug_bar:french_touch:%d:0:4:0.5:1.0:0.0", sd);
            snprintf(k1, sizeof k1, "debug_bar:french_touch:%d:0:4:0.5:1.0:0.0", sd + 1);
            strcpy(b0, gp(k0)); strcpy(b1, gp(k1)); if (strcmp(b0, b1)) differ = 1;
        }
        CHECK(differ, "different seeds give different bars");
        /* live: run bar 0 with seed, regen, then compare bar 1 with a fresh seed-2 bar 1 */
        {
            int i, j, t2[256], p2[256], v2[256], n2; char key[128];
            NR = 0; memset(onstate, 0, sizeof onstate);
            run(0.0, 1);                                  /* bar 0 under seed 1 (nothing from bar 1 yet) */
            sp("regen", "1");
            run(4.0, 1);                                  /* bar 1: seed 2 */
            snprintf(key, sizeof key, "debug_bar:french_touch:2:1:4:0.5:1.0:0.0");
            n2 = parse_events(gp(key), 0, t2, p2, v2);
            for (i = 0; i < n2; i++) {
                int found = 0; for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == 48 + t2[i] && R[j].note == pad_note[p2[i]]) found++;
                CHECK(found == 1, "after regen bar 1 uses seed 2 (tick %d pad %d)", t2[i], p2[i]);
            }
            g_beat = -1.0; { uint8_t o[16][3]; int l[16]; A->tick(S, 128, 44100, o, l, 16); } memset(onstate, 0, sizeof onstate);
        }
    }

    /* (f) passthrough */
    {
        uint8_t m[3] = { 0x90, 60, 100 }, o[4][3]; int l[4], n;
        n = A->process_midi(S, m, 3, o, l, 4);
        CHECK(n == 1 && l[0] == 3 && !memcmp(o[0], m, 3), "note passes unchanged");
        m[0] = 0xF8; n = A->process_midi(S, m, 1, o, l, 4);
        CHECK(n == 1 && l[0] == 1 && o[0][0] == 0xF8, "clock passes");
    }
    /* metadata */
    CHECK(strstr(gp("chain_params"), "\"key\":\"style\"") && 1, "metadata");
    CHECK(strstr(gp("status_text"), "BPM") != NULL, "status_text %s", gp("status_text"));
    CHECK(atoi(gp("bpm_hint")) > 0, "bpm_hint");
        { char pb[80]; int r = A->get_param(S, "pad_leds", pb, sizeof pb); CHECK(r == 64 && strlen(pb) == 64, "pad_leds is 64 hex chars, got %d", r);
      CHECK(strncmp(pb, "7F", 2) == 0, "pad 1 (kick) is red when it plays, got %.2s ", pb); }
    { char lb[64]; int r = A->get_param(S, "step_leds", lb, sizeof lb); CHECK(r == 32 && strlen(lb) == 32, "step_leds is 32 hex chars, got %d", r);
      CHECK(lb[0] != '0' || lb[1] != '0', "step 1 (kick on the one) must be lit"); }
    /* style defaults + Swap */
    sp("style", "jazz_fusion"); CHECK(atoi(gp("density")) == 45 && atoi(gp("layers")) == 6 && atoi(gp("triplet")) == 60, "jazz_fusion brings its defaults");
    sp("style", "minimal"); CHECK(atoi(gp("density")) == 25 && atoi(gp("layers")) == 3, "minimal brings its defaults");
    sp("style", "french_touch"); sp("layers", "16"); sp("swap", "Off");
    { char pb[80]; A->get_param(S, "pad_leds", pb, sizeof pb);
      CHECK(strncmp(pb + 4, "7D", 2) == 0, "snare (note 38) lights pad 3 without Swap, got %.2s", pb + 4);
      sp("swap", "On"); CHECK(strcmp(gp("swap"), "On") == 0, "swap reads On");
      A->get_param(S, "pad_leds", pb, sizeof pb);
      CHECK(strncmp(pb + 4, "7D", 2) != 0, "with Swap the snare leaves pad 3");
      CHECK(strncmp(pb + 8, "7D", 2) == 0, "with Swap the snare lights pad 5 (note 40), got %.2s", pb + 8);
      CHECK(strncmp(pb, "7F", 2) == 0, "kick never moves"); sp("swap", "Off"); }
    /* Live repeat: switched on at bar 1, it repeats the slice that just played; switched off, the groove returns */
    {
        int j, bad = 0, firstv = -1, lastv = 127, ons48 = 0, hit36 = 0, n0 = -1; unsigned mask0 = 0, mask1 = 0;
        sp("style", "french_touch"); sp("layers", "16"); sp("density", "50"); sp("variation", "0"); sp("triplet", "0");
        sp("repeat", "Off"); sp("pos", "Live"); sp("rate", "1/8"); sp("decay", "20");
        NR = 0; memset(onstate, 0, sizeof onstate);
        run(0.0, 1);                                   /* bar 0 plays normally */
        sp("repeat", "100%");
        run(4.0, 1);                                   /* bar 1: Live repeat from its first tick */
        for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == 42) mask0 |= 1u << (R[j].note % 32);
        for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == 48) { mask1 |= 1u << (R[j].note % 32); ons48++; }
        CHECK(ons48 > 0 && mask1 == mask0, "Live repeat starts at once with the slice that just played (%u vs %u)", mask1, mask0);
        for (j = 0; j < NR; j++) if (R[j].on && R[j].tick >= 48 && R[j].tick < 90) {          /* every note-on has the same note 6 ticks later */
            int k, found = 0; for (k = 0; k < NR; k++) if (R[k].on && R[k].tick == R[j].tick + 6 && R[k].note == R[j].note) found = 1;
            if (!found) bad++;
        }
        CHECK(bad == 0, "Live repeat is periodic (%d notes without a repeat)", bad);
        for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == 48) { n0 = R[j].note; break; }
        for (j = 0; j < NR; j++) if (R[j].on && R[j].note == n0 && R[j].tick >= 48 && R[j].tick < 96) { if (firstv < 0) firstv = R[j].vel; CHECK(R[j].vel <= lastv, "decay never gets louder"); lastv = R[j].vel; }
        CHECK(firstv > 0 && lastv < firstv, "repeats get softer (%d -> %d)", firstv, lastv);
        sp("repeat", "Off");
        run(8.0, 1);                                   /* bar 2: groove back, kick on the one */
        for (j = 0; j < NR; j++) if (R[j].on && R[j].tick == 96 && R[j].note == 36) hit36 = 1;
        CHECK(hit36, "after Live repeat the groove returns");
        g_beat = -1.0; { uint8_t o[16][3]; int l[16], k, nn = A->tick(S, 128, 44100, o, l, 16); for (k = 0; k < nn; k++) if (o[k][0] == 0x89) onstate[o[k][1]] = 0; }
        sp("pos", "End");
    }
    /* Capture (Movy): every generated message is reported once, passthrough is not; "captured" hands over to the clip */
    {
        int j, n36 = 0, late = 0; uint8_t o[16][3]; int l[16], k, nn; const uint8_t in[3] = { 0x99, 40, 90 };
        sp("play", "On"); sp("repeat", "Off");
        NR = 0; memset(onstate, 0, sizeof onstate); g_nrep = 0;
        run(0.0, 1);
        CHECK(NR > 0 && g_nrep == NR, "reported %d of %d", g_nrep, NR);
        A->process_midi(S, in, 3, o, l, 16);
        CHECK(g_nrep == NR, "passthrough is not reported");
        sp("captured", "bar");
        CHECK(!strcmp(gp("play"), "On"), "still playing until the bar");
        j = NR; run(4.0, 1);
        for (; j < NR; j++) if (R[j].on) late++;
        CHECK(late == 0 && !strcmp(gp("play"), "Off"), "silent from the bar on (%d notes)", late);
        CHECK(allclear(), "no note left hanging");
        CHECK(strstr(gp("state"), "\"play\":0") != NULL, "Play is saved");
        sp("play", "On"); j = NR; run(8.0, 1);
        for (; j < NR; j++) if (R[j].on && R[j].note == 36) n36++;
        CHECK(n36 > 0, "Play On generates again");
        host_ref->midi_inject_to_move = fake_send; k = g_nrep; run(12.0, 1);
        CHECK(g_nrep == k, "plain Schwung is told nothing");
        host_ref->midi_inject_to_move = NULL;
        sp("captured", "now"); CHECK(!strcmp(gp("play"), "Off"), "captured now");
        {   /* generator off: steps are handed back to Movy, a pad lights only while its note sounds */
            char dark[80], lit[80]; const uint8_t kick[3] = { 0x90, 36, 100 }, snare[3] = { 0x90, 38, 100 };
            for (k = 0; k < 60; k++) A->tick(S, 128, 44100, o, l, 16);
            CHECK(gp("step_leds")[0] == 0, "steps handed back");
            snprintf(dark, sizeof dark, "%s", gp("pad_leds")); CHECK(strlen(dark) == 64, "pads still painted");
            A->process_midi(S, kick, 3, o, l, 16);
            snprintf(lit, sizeof lit, "%s", gp("pad_leds"));
            CHECK(!strncmp(lit, "7F", 2) && strcmp(lit + 2, dark + 2) == 0, "only the kick lights, in red (%.4s)", lit);
            A->process_midi(S, snare, 3, o, l, 16);
            CHECK(!strncmp(gp("pad_leds") + 4, "7D", 2), "the snare lights in blue");
            for (k = 0; k < 40; k++) A->tick(S, 128, 44100, o, l, 16);
            CHECK(!strcmp(gp("pad_leds"), dark), "and goes out again");
        }
        sp("play", "On");
        g_beat = -1.0; nn = A->tick(S, 128, 44100, o, l, 16); for (k = 0; k < nn; k++) if (o[k][0] == 0x89) onstate[o[k][1]] = 0;
    }
    /* Follow: the user's kick and snare come through process_midi; the rest adapts to them */
    {
        int r, i, j, b; uint8_t o[16][3]; int l[16];
        static const int K1[] = { 0, 18, 30, -1 }, K2[] = { 0, 9, 24, -1 }, SN[] = { 12, 36, -1 };
        const int *ph[4] = { K1, K1, K1, K2 };
        sp("style", "french_touch"); sp("layers", "16"); sp("density", "100"); sp("variation", "50"); sp("swap", "Off");
        CHECK(!strcmp(gp("follow"), "Off"), "Follow starts Off"); sp("follow", "On");
        CHECK(strstr(gp("state"), "\"follow\":1") != NULL, "Follow is saved");
        CHECK(gp("step_leds")[0] == 0, "steps belong to the clip");
        NR = 0;                                      /* notes of an earlier clip are remembered here: an empty clip must be silent all the same */
        for (i = 0; i < 6 * 48; i++) {
            g_beat = i / 12.0 + 0.004; b = A->tick(S, 128, 44100, o, l, 16);
            for (j = 0; j < b; j++) if (o[j][0] == 0x99) NR++;
        }
        CHECK(NR == 0, "a new empty clip starts silent (%d notes)", NR);
        g_beat = -1.0; A->tick(S, 128, 44100, o, l, 16);
        for (r = 0; r < 2; r++) {                    /* second Play starts already adapted */
            const int bars = 12, *q;
            NR = 0; memset(onstate, 0, sizeof onstate);
            for (i = 0; i < bars * 48; i++) {
                const uint8_t k[3] = { 0x90, 36, 110 }, s[3] = { 0x90, 38, 110 };
                g_beat = i / 12.0 + 0.004;           /* as Movy does: the clip's note first, then the module's tick */
                for (q = ph[i / 48 % 4]; *q >= 0; q++) if (*q == i % 48) A->process_midi(S, k, 3, o, l, 16);
                for (q = SN; *q >= 0; q++) if (*q == i % 48) A->process_midi(S, s, 3, o, l, 16);
                b = A->tick(S, 128, 44100, o, l, 16);
                for (j = 0; j < b; j++) { R[NR].tick = i; R[NR].note = o[j][1]; R[NR].on = o[j][0] == 0x99; NR++; }
            }
            for (j = 0; j < NR; j++) if (R[j].on) CHECK(R[j].note != 36 && R[j].note != 38, "never plays the user's kick or snare");
            for (j = 0; j < NR; j++) if (R[j].on && !r && R[j].tick < 48) CHECK(0, "the listening bar is silent, got %d", R[j].note);
            for (b = r ? 0 : 4; b < bars; b++) {     /* the sub plays exactly the kick of THIS bar of the 4-bar phrase */
                unsigned long long want = 0, got = 0;
                for (q = ph[b % 4]; *q >= 0; q++) want |= 1ULL << *q;
                for (j = 0; j < NR; j++) if (R[j].on && R[j].note == 41 && R[j].tick / 48 == b) got |= 1ULL << (R[j].tick % 48);
                CHECK(got == want, "play %d bar %d: sub %llx, kick %llx", r, b, got, want);
            }
            g_beat = -1.0; A->tick(S, 128, 44100, o, l, 16);
        }
        /* a one-bar clip edited while it plays is followed on the next bar */
        for (i = 0; i < 12 * 48; i++) {
            const uint8_t k[3] = { 0x90, 36, 110 }; int kt = i / 48 < 10 ? 0 : 6;
            if (i == 0) NR = 0;
            g_beat = i / 12.0 + 0.004;
            if (i % 48 == kt) A->process_midi(S, k, 3, o, l, 16);
            b = A->tick(S, 128, 44100, o, l, 16);
            for (j = 0; j < b; j++) if (o[j][0] == 0x99 && o[j][1] == 41 && i >= 480) { R[NR].tick = i - 480; NR++; }
        }
        CHECK(NR == 2 && R[0].tick == 0 && R[1].tick == 54, "edit followed on the next bar (%d, %d)", NR, NR > 1 ? R[1].tick : -1);
        g_beat = -1.0; A->tick(S, 128, 44100, o, l, 16);
        /* the clip is emptied (or a new one starts): silence, however long it runs */
        NR = 0;
        for (i = 0; i < 12 * 48; i++) {
            g_beat = i / 12.0 + 0.004; b = A->tick(S, 128, 44100, o, l, 16);
            for (j = 0; j < b; j++) if (o[j][0] == 0x99) NR++;
        }
        CHECK(NR == 0, "an empty clip stays silent (%d notes)", NR);
        g_beat = -1.0; A->tick(S, 128, 44100, o, l, 16);
        /* a kit with its snare on pad 37 (Move's "LDre Mellow Kit"): heard as the snare, and the rim generator stays off it */
        sp("regen", "1");
        for (i = 0; i < 12 * 48; i++) {
            const uint8_t k[3] = { 0x90, 36, 110 }, s[3] = { 0x90, 37, 110 };
            if (i == 0) NR = 0;
            g_beat = i / 12.0 + 0.004;
            if (i % 48 == 0) A->process_midi(S, k, 3, o, l, 16);
            if (i % 48 == 12 || i % 48 == 36) A->process_midi(S, s, 3, o, l, 16);
            b = A->tick(S, 128, 44100, o, l, 16);
            for (j = 0; j < b; j++) if (o[j][0] == 0x99 && i >= 96) { R[NR].tick = i % 48; R[NR].note = o[j][1]; NR++; }
        }
        { int claps = 0, bad = 0, hats = 0;
          for (j = 0; j < NR; j++) { if (R[j].note == 36 || R[j].note == 37 || R[j].note == 38) bad++; if (R[j].note == 42) hats++;
              if (R[j].note == 39) { claps++; if (R[j].tick != 12 && R[j].tick != 36) bad++; } }
          CHECK(claps && hats && !bad, "snare on 37: claps %d hats %d bad %d", claps, hats, bad); }
        g_beat = -1.0; A->tick(S, 128, 44100, o, l, 16);
        sp("follow", "Off"); memset(onstate, 0, sizeof onstate);
    }
    /* Beat Repeat params */
    CHECK(strcmp(gp("repeat"), "Off") == 0 && strcmp(gp("rate"), "1/8") == 0 && strcmp(gp("gate"), "1") == 0 && strcmp(gp("pos"), "End") == 0 && atoi(gp("decay")) == 20, "repeat defaults");
    sp("rate", "1/16T"); CHECK(strcmp(gp("rate"), "1/16T") == 0, "rate set by text"); sp("rate", "1/8");
    sp("pos", "Random"); CHECK(strcmp(gp("pos"), "Random") == 0, "pos set by text"); sp("pos", "End");
    CHECK(strstr(gp("chain_params"), "\"key\":\"repeat\"") && strstr(gp("chain_params"), "1/16T") && strstr(gp("chain_params"), "Random"), "chain_params lists the repeat params");
    A->destroy_instance(S);
    printf("%d checks, %d failures (golden lines %d, mismatches %d)\n", checks, fails, gl, gfail);
    return fails ? 1 : 0;
}
