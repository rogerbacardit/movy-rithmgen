"""One-off authoring helper (v0.6): writes the three redesigned presets with a distinct groove each.
Weights are preferences; the base figure of each beat is the heaviest one. Re-run only to regenerate these three files."""
import json, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PADS = ["P%d" % i for i in range(1, 17)]
REST = {"rest": 10}


def rule(t1=REST, t2=REST, t3=REST, t4=REST, prob=None):
    r = {"T1": t1, "T2": t2, "T3": t3, "T4": t4}
    if prob is not None:
        r["probability"] = prob
    return r


def every(d):
    return rule(d, d, d, d)


def build(fname, meta, rules, pad_vel):
    full = {p: rules.get(p, every(REST)) for p in PADS}
    out = dict(meta)
    out["pad_velocity"] = pad_vel
    out["rules"] = full
    with open(os.path.join(ROOT, "data", "presets", fname), "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)
        f.write("\n")


# ---------------- FRENCH TOUCH: four on the floor, open hat on every offbeat, clap 2/4, 16th closed hats ----------------
ft = {
    "P1":  rule(*[{"quarter": 10, "dotted_semi": 0.4}] * 4),
    "P16": rule({"quarter": 7, "rest": 3}, {"offbeat": 7, "rest": 3}, {"offbeat": 7, "rest": 3}, {"offbeat": 7, "rest": 3}),
    "P2":  rule(REST, {"quarter": 10}, REST, {"quarter": 10, "syncopa": 0.5}),
    "P3":  rule(REST, {"quarter": 10}, REST, {"quarter": 10}),
    "P5":  rule(*[{"four_sixteen": 8, "rest_3semi": 2, "eighth_2semi": 2}] * 4),
    "P6":  rule(*[{"offbeat": 10, "rest": 1.5}] * 4),
    "P7":  rule(*[{"four_sixteen": 7, "two_eighths": 3}] * 4),
    "P15": rule(REST, {"offbeat": 6, "rest": 4}, REST, {"offbeat": 6, "rest": 4}),
    "P4":  rule(REST, REST, {"rest": 8, "offbeat": 2}, {"rest": 7, "offbeat": 3}),
    "P8":  rule(REST, REST, REST, {"rest": 9, "triplet": 1}),
    "P9":  rule(REST, REST, REST, {"rest": 9, "triplet_skip": 1}),
    "P10": rule(REST, REST, REST, {"rest": 9, "triplet": 1}),
    "P11": rule({"rest": 8, "quarter": 2}),
    "P13": rule(REST, REST, {"rest": 8, "offbeat": 2}, {"rest": 8, "offbeat": 2}, prob=0.36),
    "P14": rule(REST, REST, {"rest": 9, "offbeat": 1}, {"rest": 9, "offbeat": 1}),
}
build("french-touch.json", {
    "id": "french_touch", "name": "French Touch / House (TR-909 Detroit)", "suggested_bpm": 120, "kit": "TR-8S 909",
    "swing_default": 0.08, "defaults": {"density": 50, "variation": 25, "triplet": 0, "layers": 10},
    "invariants": {"kick_downbeat": True, "backbeat": True, "accent_early": False, "max_kick": 6},
    "layer_order": [["P1"], ["P3"], ["P6"], ["P5"], ["P16"], ["P7"], ["P2"], ["P15", "P4", "P11", "P8", "P9", "P10", "P12", "P13", "P14"]],
    "accent_velocity": {"beat_downbeat": 112, "normal": 90, "ghost": 50}},
    ft, {"P1": {"beat": 118, "off": 100}, "P2": {"beat": 70}, "P3": {"beat": 112},
         "P5": {"beat": 55, "off": 75, "sixteenth": 50, "other": 45}, "P6": {"off": 105, "beat": 90},
         "P7": {"beat": 48, "off": 58, "sixteenth": 42, "other": 40}, "P15": {"off": 85}, "P16": {"beat": 100, "off": 108}})

# ---------------- INDUSTRIAL: slow, heavy, syncopated kick, cracking snare, mechanical hats ----------------
ind = {
    "P1":  rule({"quarter": 10}, {"offbeat": 7, "rest": 2, "dotted_semi": 1}, {"quarter": 8, "dotted_semi": 2}, {"rest": 7, "dotted_semi": 2, "offbeat": 2}),
    "P16": rule({"quarter": 9, "rest": 1}, REST, {"quarter": 8, "rest": 2}, {"rest": 8, "offbeat": 2}),
    "P2":  rule(REST, {"quarter": 10}, REST, {"quarter": 10, "2semi_eighth": 1}),
    "P3":  rule(REST, {"rest": 8, "quarter": 2}, REST, {"rest": 8, "quarter": 2}),
    "P4":  rule(REST, REST, {"offbeat": 6, "rest": 4}, {"rest": 6, "offbeat": 3, "dotted_semi": 1}),
    "P5":  rule({"two_eighths": 7, "rest": 3}, {"two_eighths": 7, "rest": 3}, {"two_eighths": 7, "rest": 3}, {"four_sixteen": 8, "two_eighths": 2}),
    "P6":  rule(REST, REST, REST, {"offbeat": 6, "rest": 4}),
    "P7":  rule(REST, {"rest": 8, "offbeat": 2}, REST, {"rest": 8, "offbeat": 2}),
    "P8":  rule(REST, REST, REST, {"rest": 6, "2semi_eighth": 4}),
    "P9":  rule(REST, REST, REST, {"rest": 6, "eighth_2semi": 4}),
    "P10": rule(REST, REST, REST, {"rest": 7, "four_sixteen": 3}),
    "P11": rule({"rest": 7, "quarter": 3}),
    "P13": rule(REST, {"rest": 8, "offbeat": 2}, {"rest": 8, "offbeat": 2}, REST, prob=0.5),
    "P14": rule(REST, REST, {"rest": 6, "offbeat": 4}, {"rest": 8, "offbeat": 2}, prob=0.6),
    "P15": rule(REST, REST, REST, REST),
}
build("industrial.json", {
    "id": "industrial", "name": "Industrial / Alt-Rock (FM, NIN-style)", "suggested_bpm": 90, "kit": "TR-8S FM",
    "swing_default": 0.0, "defaults": {"density": 45, "variation": 30, "triplet": 0, "layers": 8},
    "invariants": {"kick_downbeat": True, "backbeat": True, "accent_early": False, "max_kick": 6},
    "layer_order": [["P1"], ["P2"], ["P16"], ["P5"], ["P4"], ["P6"], ["P3"], ["P14", "P13", "P8", "P9", "P10", "P11", "P7", "P12", "P15"]],
    "accent_velocity": {"beat_downbeat": 124, "normal": 100, "ghost": 45}},
    ind, {"P1": {"beat": 124, "off": 112, "other": 100}, "P2": {"beat": 122}, "P16": {"beat": 110, "off": 100},
          "P5": {"beat": 72, "off": 62, "sixteenth": 56, "other": 52}, "P6": {"off": 90}, "P4": {"off": 95, "other": 85}})

# ---------------- POP-ROCK ALT: kick 1, &2, 3; snare 2/4; steady 8th hats with accents; crash on phrase openings ----------------
pop = {
    "P1":  rule({"quarter": 10}, {"offbeat": 7, "rest": 3}, {"quarter": 9, "dotted_semi": 1}, {"rest": 7, "offbeat": 3}),
    "P16": rule({"quarter": 5, "rest": 5}, REST, {"quarter": 4, "rest": 6}, REST),
    "P2":  rule(REST, {"quarter": 10}, REST, {"quarter": 10}),
    "P3":  every(REST),
    "P5":  rule(*[{"two_eighths": 10, "four_sixteen": 1}] * 4),
    "P6":  rule(REST, REST, {"rest": 9, "offbeat": 1}, {"rest": 7, "offbeat": 3}),
    "P7":  every(REST),
    "P4":  rule(REST, REST, {"rest": 8, "offbeat": 2}, {"rest": 8, "offbeat": 2}),
    "P15": rule(REST, {"rest": 7, "quarter": 3}, REST, {"rest": 7, "quarter": 3}),
    "P8":  rule(REST, REST, REST, {"rest": 6, "eighth_2semi": 4}),
    "P9":  rule(REST, REST, REST, {"rest": 6, "2semi_eighth": 4}),
    "P10": rule(REST, REST, REST, {"rest": 7, "four_sixteen": 3}),
    "P11": rule({"rest": 6, "quarter": 4}),
    "P12": every(REST),
    "P13": rule(REST, REST, {"rest": 9, "offbeat": 1}, REST, prob=0.2),
    "P14": every(REST),
}
build("pop-rock-alt.json", {
    "id": "pop_rock_alt", "name": "Pop-Rock Alternativo", "suggested_bpm": 100, "kit": "TR-8S Rock",
    "swing_default": 0.0, "defaults": {"density": 50, "variation": 35, "triplet": 0, "layers": 7},
    "invariants": {"kick_downbeat": True, "backbeat": True, "accent_early": False, "max_kick": 6},
    "layer_order": [["P1"], ["P2"], ["P5"], ["P6"], ["P11"], ["P8", "P9", "P10"], ["P4", "P15"], ["P16", "P3", "P7", "P12", "P13", "P14"]],
    "accent_velocity": {"beat_downbeat": 115, "normal": 92, "ghost": 52}},
    pop, {"P1": {"beat": 112, "off": 98}, "P2": {"beat": 118}, "P5": {"beat": 96, "off": 68, "sixteenth": 58, "other": 55},
          "P6": {"off": 100}, "P11": {"beat": 120}, "P15": {"beat": 70}})
