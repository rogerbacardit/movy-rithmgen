import json
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import engine  # noqa: E402

FIG, PRESETS = engine.load_data(ROOT)
# RG_STYLES=a,b limits the big parameter grid to those styles, so tools/check.sh can split it over several processes
GRID_STYLES = [p for p in os.environ.get("RG_STYLES", "").split(",") if p] or list(PRESETS)
GRID = [(p, l, d, v, tm) for p in GRID_STYLES for l in (1, 2, 3, 4)
        for d in (0.0, 0.5, 1.0) for v in (0.0, 0.5, 1.0) for tm in (0.0, 0.5)]


def gen(pid, layers, d, v, tm, seed, swap=False):
    return engine.generate_bar(PRESETS[pid], FIG, density=d, variation=v,
                               layers=layers, triplet_mix=tm, seed=seed, swap=swap)


def pad_ticks(ev, pad):
    return {e["tick"] for e in ev if e["pad"] == pad}


class TestData(unittest.TestCase):
    def test_validation(self):
        for pid, p in PRESETS.items():
            seen = []
            for grp in p["layer_order"]:
                for pad in grp:
                    self.assertIn(pad, FIG["pads"])
                    seen.append(pad)
            self.assertEqual(len(seen), len(set(seen)), pid)
            for pad, r in p["rules"].items():
                self.assertIn(pad, FIG["pads"])
                for b in range(1, 5):
                    self.assertIn(f"T{b}", r)
                    for fid in r[f"T{b}"]:
                        self.assertIn(fid, FIG["figures"])
            active = {pad for grp in p["layer_order"] for pad in grp}
            for pad in active:
                self.assertIn(pad, p["rules"], (pid, pad))
            for pad in FIG["pads"]:
                self.assertIn(pad, p["rules"], (pid, pad))
            for key in ("name", "suggested_bpm", "kit", "swing_default", "accent_velocity"):
                self.assertIn(key, p, pid)
            self.assertTrue(1 <= len(p["layer_order"]) <= 8, pid)

    def test_new_schema_keys(self):
        self.assertEqual(set(PRESETS), {
            "french_touch", "industrial", "pop_rock_alt", "minimal",
            "full_bigbeat", "jazz_fusion", "bossa_nova", "experimental",
            "reggaeton", "dembow", "dancehall", "one_drop", "dub_steppers", "nyabinghi",
            "cumbia", "son_clave", "bachata", "afrobeats", "amapiano", "organic_house",
            "lofi", "trip_hop", "downtempo", "ambient_pulse", "ambient_drift", "ambient_tribal",
            "phasing", "dub_techno", "microhouse", "uk_garage", "half_time", "motorik"})
        for pid, p in PRESETS.items():
            d, inv = p["defaults"], p["invariants"]
            self.assertEqual(set(d), {"density", "variation", "triplet", "layers"}, pid)
            for k in ("density", "variation", "triplet"):
                self.assertIsInstance(d[k], int, pid)
                self.assertTrue(0 <= d[k] <= 100, (pid, k))
            self.assertIsInstance(d["layers"], int)
            self.assertTrue(1 <= d["layers"] <= 16, pid)
            self.assertEqual(set(inv), {"kick_downbeat", "backbeat", "accent_early", "max_kick"}, pid)
            for k in ("kick_downbeat", "backbeat", "accent_early"):
                self.assertIsInstance(inv[k], bool, (pid, k))
            self.assertTrue(1 <= inv["max_kick"] <= 16, pid)


class TestEngine(unittest.TestCase):
    def test_determinism(self):
        for pid in PRESETS:
            self.assertEqual(gen(pid, 4, .5, .5, .5, 7), gen(pid, 4, .5, .5, .5, 7))
            outs = {repr(gen(pid, 4, .5, 1.0, .5, s)) for s in range(20)}
            self.assertGreater(len(outs), 1)

    def test_invariants(self):
        for (pid, l, d, v, tm) in GRID:
            p = PRESETS[pid]
            inv = p["invariants"]
            for seed in range(200):
                ev = gen(pid, l, d, v, tm, seed)
                ctx = (pid, l, d, v, tm, seed)
                active = [x for g in p["layer_order"] for x in g][:l]
                if inv["kick_downbeat"]:
                    if "P1" in active:
                        self.assertIn(0, pad_ticks(ev, "P1"), ctx)
                    elif "P16" in active:
                        self.assertIn(0, pad_ticks(ev, "P16"), ctx)
                if inv["backbeat"]:
                    if "P2" in active:
                        t = pad_ticks(ev, "P2")
                        self.assertTrue({12, 36} <= t, ctx)
                        self.assertTrue(t <= {12, 36, 45}, ctx)
                    if "P3" in active:
                        t = pad_ticks(ev, "P3")
                        self.assertTrue(t <= {12, 36, 45}, ctx)
                        for tk, b in ((12, "T2"), (36, "T4")):
                            base = max(p["rules"]["P3"][b].items(), key=lambda kv: kv[1])[0]
                            if base != "quarter":
                                self.assertNotIn(tk, t, ctx)
                if not inv["accent_early"]:
                    for e in ev:
                        if e["pad"] in engine.ACCENT_PADS_NO_EARLY and e["tick"] < 24:
                            self.assertEqual((e["pad"], e["tick"]), ("P11", 0), ctx)
                self.assertLessEqual(len(pad_ticks(ev, "P1")), inv["max_kick"], ctx)
                self.assertFalse(pad_ticks(ev, "P5") & pad_ticks(ev, "P6"), ctx)

    def test_legacy_snapshot(self):
        with open(os.path.join(ROOT, "test", "snapshot_legacy.json"), encoding="utf-8") as f:
            snap = json.load(f)
        self.assertEqual(len(snap), 160)
        for key, exp in snap.items():
            pid, l, seed = key.split("|")
            got = engine.generate_bar(PRESETS[pid], FIG, density=.5, variation=.5,
                                      layers=int(l), triplet_mix=.25, seed=int(seed))
            self.assertEqual(got, exp, key)

    def test_defaults_generate(self):
        for pid, p in PRESETS.items():
            d = p["defaults"]
            for seed in range(20):
                ev = gen(pid, d["layers"], d["density"] / 100, d["variation"] / 100,
                         d["triplet"] / 100, seed)
                self.assertTrue(ev, (pid, seed))

    def test_swap(self):
        for pid in PRESETS:
            for l in (1, 2, 3, 4):
                for seed in range(20):
                    a = gen(pid, l, .6, .6, .3, seed)
                    b = gen(pid, l, .6, .6, .3, seed, swap=True)
                    self.assertEqual([(e["tick"], e["pad"], e["velocity"]) for e in a],
                                     [(e["tick"], e["pad"], e["velocity"]) for e in b])
                    for x, y in zip(a, b):
                        if x["pad"] in ("P1", "P16"):
                            self.assertEqual(x["note"], y["note"])
                        else:
                            self.assertNotEqual(x["note"], y["note"])
                            self.assertEqual(engine.SWAP_NOTE[y["note"]], x["note"])

    def test_every_pad_of_a_16_pad_kit_once(self):
        notes = sorted(p["note"] for p in FIG["pads"].values())
        self.assertEqual(notes, list(range(36, 52)))
        self.assertEqual(sorted(engine.SWAP_NOTE.get(n, n) for n in notes), notes)

    def test_new_presets_sane(self):
        for pid in ("minimal", "full_bigbeat", "pop_rock_alt", "bossa_nova"):
            for seed in range(100):
                for l in (1, 2, 3, 4):
                    self.assertIn(0, pad_ticks(gen(pid, l, .5, .5, .0, seed), "P1"), (pid, l, seed))
        for seed in range(50):
            for l in (1, 2, 3, 4):
                self.assertTrue(pad_ticks(gen("jazz_fusion", l, .45, .55, .6, seed), "P12"))
        ev = gen("bossa_nova", 16, .5, 0.0, 0.0, 0)
        self.assertEqual(pad_ticks(ev, "P4"), {0, 9, 18, 24, 42})
        for seed in range(50):
            ev = gen("bossa_nova", 4, .5, .5, 0.0, seed)
            self.assertFalse(pad_ticks(ev, "P2") | pad_ticks(ev, "P3"))
        n = lambda pid: sum(len(gen(pid, 16, .5, .5, 0.0, s)) for s in range(30))
        self.assertGreater(n("full_bigbeat"), 2 * n("minimal"))

    def test_signature_grooves(self):
        # variation 0 = the written groove, exactly
        want = {"reggaeton": {"P1": {0, 12, 24, 36}, "P2": {9, 18, 33, 42}},
                "one_drop": {"P1": {24}, "P4": {24}},
                "son_clave": {"P4": {0, 9, 18, 30, 36}, "P1": {9, 18, 33, 42}},
                "lofi": {"P1": {0, 20, 24}, "P2": {12, 36}, "P5": {0, 8, 12, 20, 24, 32, 36, 44}},
                "uk_garage": {"P1": {0, 30}, "P2": {12, 36}},
                "phasing": {"P4": set(range(0, 48, 9)), "P9": {0, 15, 30, 45}},
                "ambient_drift": {"P12": {0, 42}, "P5": {18, 33}}}
        for pid, pads in want.items():
            ev = gen(pid, PRESETS[pid]["defaults"]["layers"], .5, 0.0, 0.0, 1)
            for pad, t in pads.items():
                self.assertEqual(pad_ticks(ev, pad), t, (pid, pad))

    def test_beat_repeat(self):
        # chance 0 never changes anything
        for pid in PRESETS:
            a = engine.generate_bar(PRESETS[pid], FIG, density=.5, variation=.5, layers=16, seed=3)
            b = engine.generate_bar(PRESETS[pid], FIG, density=.5, variation=.5, layers=16, seed=3, repeat=0.0, rate=2, gate=2, pos=0)
            self.assertEqual(a, b)
        # chance 1: the zone repeats its first slice, softer each time
        for pid in PRESETS:
            for seed in range(10):
                for rate in range(5):
                    for gate in range(4):
                        for pos in range(4):
                            ev = engine.generate_bar(PRESETS[pid], FIG, density=.5, variation=.5, layers=16, seed=seed,
                                                     repeat=1.0, rate=rate, gate=gate, pos=pos, decay=.3)
                            L = engine.REPEAT_RATE_TICKS[rate]; G = engine.REPEAT_GATE_TICKS[gate]
                            for e in ev:
                                self.assertTrue(0 <= e["tick"] < 48 and 1 <= e["velocity"] <= 127)
                            if L >= G:
                                continue
                            plain = engine.generate_bar(PRESETS[pid], FIG, density=.5, variation=.5, layers=16, seed=seed)
                            changed = [e for e in ev if e not in plain]
                            if not changed:
                                continue
                            zs = min(e["tick"] for e in changed) // L * L
                            # every repeated event is a softer copy of a slice event, shifted by a multiple of L
                            for e in changed:
                                src = [p for p in plain if p["pad"] == e["pad"] and (e["tick"] - p["tick"]) % L == 0
                                       and p["tick"] < e["tick"] and p["velocity"] >= e["velocity"]]
                                self.assertTrue(src, (pid, seed, rate, gate, pos, e))
        # deterministic
        a = engine.generate_bar(PRESETS["french_touch"], FIG, seed=5, repeat=1.0, rate=3, gate=1, pos=3)
        b = engine.generate_bar(PRESETS["french_touch"], FIG, seed=5, repeat=1.0, rate=3, gate=1, pos=3)
        self.assertEqual(a, b)

    def test_layers1(self):
        for pid, p in PRESETS.items():
            allowed = set(p["layer_order"][0])
            for seed in range(50):
                ev = gen(pid, 1, .5, 1.0, .5, seed)
                self.assertTrue({e["pad"] for e in ev} <= allowed)

    def test_ranges_and_sorting(self):
        for (pid, l, d, v, tm) in GRID:
            for seed in range(5):
                ev = gen(pid, l, d, v, tm, seed)
                for e in ev:
                    self.assertTrue(0 <= e["tick"] <= 47)
                    self.assertTrue(1 <= e["velocity"] <= 127)
                keys = [(e["tick"], e["pad"]) for e in ev]
                self.assertEqual(keys, sorted(keys))

    def test_fixed_base_pattern(self):
        # variation 0 -> fixed pattern, except pads gated by "probability"
        for pid in PRESETS:
            gated = {pad for pad, r in PRESETS[pid]["rules"].items() if "probability" in r}
            strip = lambda ev: [e for e in ev if e["pad"] not in gated]
            ref = strip(gen(pid, 4, .5, 0.0, 0.0, 0))
            for seed in range(1, 30):
                self.assertEqual(ref, strip(gen(pid, 4, .5, 0.0, 0.0, seed)))


if __name__ == "__main__":
    unittest.main()
