import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import engine  # noqa: E402

FIG, PRESETS = engine.load_data(ROOT)
GRID = [(p, l, d, v, tm) for p in PRESETS for l in (1, 2, 3, 4)
        for d in (0.0, 0.5, 1.0) for v in (0.0, 0.5, 1.0) for tm in (0.0, 0.5)]


def gen(pid, layers, d, v, tm, seed):
    return engine.generate_bar(PRESETS[pid], FIG, density=d, variation=v,
                               layers=layers, triplet_mix=tm, seed=seed)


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


class TestEngine(unittest.TestCase):
    def test_determinism(self):
        for pid in PRESETS:
            self.assertEqual(gen(pid, 4, .5, .5, .5, 7), gen(pid, 4, .5, .5, .5, 7))
            outs = {repr(gen(pid, 4, .5, 1.0, .5, s)) for s in range(20)}
            self.assertGreater(len(outs), 1)

    def test_invariants(self):
        for (pid, l, d, v, tm) in GRID:
            p = PRESETS[pid]
            for seed in range(200):
                ev = gen(pid, l, d, v, tm, seed)
                ctx = (pid, l, d, v, tm, seed)
                active = [x for g in p["layer_order"][:l] for x in g]
                if "P1" in active:
                    self.assertIn(0, pad_ticks(ev, "P1"), ctx)
                elif "P16" in active:
                    self.assertIn(0, pad_ticks(ev, "P16"), ctx)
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
                for e in ev:
                    if e["pad"] in engine.ACCENT_PADS_NO_EARLY and e["tick"] < 24:
                        self.assertEqual((e["pad"], e["tick"]), ("P11", 0), ctx)
                self.assertLessEqual(len(pad_ticks(ev, "P1")), 6, ctx)
                self.assertFalse(pad_ticks(ev, "P5") & pad_ticks(ev, "P6"), ctx)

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
        for pid in PRESETS:
            ref = gen(pid, 4, .5, 0.0, 0.0, 0)
            for seed in range(1, 30):
                self.assertEqual(ref, gen(pid, 4, .5, 0.0, 0.0, seed))


if __name__ == "__main__":
    unittest.main()
