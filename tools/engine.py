"""Reference rules engine for RithmGen (pure stdlib)."""
import json
import math
import os

MASK64 = (1 << 64) - 1


class Rng:
    """Portable PRNG shared with the C port: FNV-1a 64 of the key string seeds splitmix64."""

    def __init__(self, key):
        h = 0xcbf29ce484222325
        for b in key.encode("utf-8"):
            h = ((h ^ b) * 0x100000001b3) & MASK64
        self.state = h

    def random(self):
        self.state = (self.state + 0x9e3779b97f4a7c15) & MASK64
        z = self.state
        z = ((z ^ (z >> 30)) * 0xbf58476d1ce4e5b9) & MASK64
        z = ((z ^ (z >> 27)) * 0x94d049bb133111eb) & MASK64
        z ^= z >> 31
        return (z >> 11) / 9007199254740992.0

TICKS_PER_BEAT = 12
BAR_TICKS = 48
# Swap: sounds trade pads in pairs inside the 16-pad kit (36-51); kick 36 and sub 41 stay.
SWAP_PAIRS = ((37, 39), (38, 40), (42, 44), (43, 47), (45, 48), (46, 51), (49, 50))
SWAP_NOTE = {a: b for x, y in SWAP_PAIRS for a, b in ((x, y), (y, x))}
DEFAULT_INVARIANTS = {"kick_downbeat": True, "backbeat": True,
                      "accent_early": False, "max_kick": 6}
ACCENT_PADS_NO_EARLY = ("P4", "P8", "P9", "P10", "P11", "P12", "P13", "P14")


REPEAT_RATE_TICKS = (12, 6, 4, 3, 2)     # 1/4, 1/8, 1/8T, 1/16, 1/16T
REPEAT_GATE_TICKS = (6, 12, 24, 48)      # 1/2 beat, 1, 2, 4 beats


def load_data(root):
    with open(os.path.join(root, "data", "figures.json"), encoding="utf-8") as f:
        figures = json.load(f)
    presets = {}
    pdir = os.path.join(root, "data", "presets")
    for name in sorted(os.listdir(pdir)):
        if name.endswith(".json"):
            with open(os.path.join(pdir, name), encoding="utf-8") as f:
                p = json.load(f)
            presets[p["id"]] = p
    return figures, presets


def _base_figure(weights):
    best, bw = None, None
    for fid, w in weights.items():
        if bw is None or w > bw:
            best, bw = fid, w
    return best


def _pick(rng, weights, figures, density):
    items = []
    for fid, w in weights.items():
        hits = figures["figures"][fid]["hits"]
        fill = sum(hits) / len(hits)
        items.append((fid, math.sqrt(w) * ((1 - density) * (1 - fill) + density * fill + 0.1)))
    total = sum(w for _, w in items)
    r = rng.random() * total
    acc = 0.0
    for fid, w in items:
        acc += w
        if r < acc:
            return fid
    return items[-1][0]


def _fig_ticks(figures, fid, b):
    fig = figures["figures"][fid]
    slots = figures["binary_slots"] if fig["grid"] == "binary" else figures["ternary_slots"]
    return [b * TICKS_PER_BEAT + s for s, h in zip(slots, fig["hits"]) if h]


def _strength(t):
    if t % 12 == 0:
        return 3
    if t % 6 == 0:
        return 2
    if t % 3 == 0:
        return 1
    return 0


FOLLOW_GAP_PADS = ("P4", "P6", "P8", "P9", "P10", "P13", "P14")


def _to_gaps(ts, busy, order):
    """A hit on a busy tick moves to the first free slot of its beat, or drops out if there is none."""
    out = ts - busy
    for t in sorted(ts & busy):
        for o in order:
            c = t // 12 * 12 + o
            if c not in busy and c not in out:
                out.add(c)
                break
    return out


def generate_bar(preset, figures, density=0.5, variation=0.3, layers=16,
                 triplet_mix=0.0, seed=1, bar_index=0, swap=False,
                 repeat=0.0, rate=1, gate=1, pos=2, decay=0.2, follow=None):
    """follow = (kick ticks, snare ticks[, pads the user plays, kept silent here]) played by the user: those two are never generated and the rest adapts to them.
    Both empty = nothing heard yet: only a plain eighth-note closed hat."""
    active = [p for grp in preset["layer_order"] for p in grp][:max(1, layers)]   # layers = number of instruments (1..16), in the style's priority order
    rules = preset["rules"]
    base_figs = {}
    ticks = {}
    for pad in active:
        if pad not in rules:
            continue
        prules = rules[pad]
        prob = prules.get("probability")
        if prob is not None:
            if Rng(f"{seed}:{bar_index}:{pad}:prob").random() >= prob:
                continue
        role = figures["pads"][pad]["role"]
        s = set()
        for b in range(4):
            weights = prules[f"T{b + 1}"]
            rng = Rng(f"{seed}:{bar_index}:{pad}:{b}")
            base = _base_figure(weights)
            base_figs[(pad, b)] = base
            if rng.random() < (1 - variation):
                fid = base
            else:
                fid = _pick(rng, weights, figures, density)
            if role == "motion" and rng.random() < triplet_mix:
                fid = "triplet" if rng.random() < 0.5 else "triplet_skip"
            s.update(_fig_ticks(figures, fid, b))
        ticks[pad] = s

    if follow is not None:
        fk, fs = set(follow[0]), set(follow[1])
        ticks.pop("P1", None)
        ticks.pop("P2", None)
        if "P16" in ticks:
            ticks["P16"] = set(fk)
        clap = {t for t in fs if t % 12 == 0} or fs      # claps back the main snare hits, not the ghosts
        if "P3" in ticks and fs:
            ticks["P3"] = set(clap)

    # Density: real thinning (<0.5) / filling (>0.5). Variation 0 keeps the groove fixed (seed-independent).
    ks = f"{seed}:{bar_index}" if variation > 0 else "0:0"
    for pad in list(ticks):
        ts = ticks[pad]
        rng = Rng(f"{ks}:{pad}:dens")
        if density < 0.5:
            p = (0.5 - density) * 2 * 0.97
            keep = set()
            for t in sorted(ts):
                prot = ((pad in ("P1", "P16") and t % 12 == 0) or
                        (pad in ("P2", "P3") and t in (12, 36)))
                r = rng.random()
                if prot or r >= p * (1.0, 0.9, 0.7, 0.35)[_strength(t)]:
                    keep.add(t)
            ticks[pad] = keep
        elif density > 0.5:
            q = (density - 0.5) * 2 * 1.0
            role = figures["pads"][pad]["role"]
            add = set(ts)
            for t in range(BAR_TICKS):
                if t in ts:
                    continue
                pr = 0.0
                if role == "motion" and t % 3 == 0:
                    pr = q * (0.8 if t % 6 == 0 else 1.0)
                elif pad in ("P1", "P16") and t % 12 == 6:
                    pr = q * 0.5
                elif pad == "P2" and t in (39, 42, 45):
                    pr = q * 0.4
                elif pad in ("P8", "P9", "P10") and t >= 36 and t % 3 == 0 and t != 36:
                    pr = q * 0.4
                if pr > 0.0 and rng.random() < pr:
                    add.add(t)
            ticks[pad] = add
    # Phrase fills: bar 4 of every 4 gets a tom fill, bar 1 may open with a crash (strength = variation)
    if variation > 0:
        if bar_index % 4 == 3:
            rng = Rng(f"{seed}:{bar_index}:fill")
            for t, pad in ((30, "P10"), (33, "P10"), (39, "P9"), (42, "P8"), (45, "P8")):
                if rng.random() < variation and pad in ticks:
                    ticks[pad].add(t)
        if bar_index % 4 == 0:
            rng = Rng(f"{seed}:{bar_index}:crash")
            if rng.random() < variation * 0.5 and "P11" in ticks:
                ticks["P11"].add(0)

    # Invariants (per-preset flags)
    inv = dict(DEFAULT_INVARIANTS)
    inv.update(preset.get("invariants", {}))
    if inv["kick_downbeat"] and follow is None:
        if "P1" in ticks:
            ticks["P1"].add(0)
        elif "P16" in ticks:
            ticks["P16"].add(0)
    if inv["backbeat"]:
        if "P2" in ticks:
            ticks["P2"] = {t for t in ticks["P2"] if t in (12, 36, 45)} | {12, 36}
        if "P3" in ticks and not (follow is not None and follow[1]):
            keep = {t for t in ticks["P3"] if t == 45}
            if base_figs.get(("P3", 1)) == "quarter":
                keep.add(12)
            if base_figs.get(("P3", 3)) == "quarter":
                keep.add(36)
            ticks["P3"] = keep
    if not inv["accent_early"]:
        for pad in ACCENT_PADS_NO_EARLY:
            if pad in ticks:
                ticks[pad] = {t for t in ticks[pad]
                              if t >= 24 or (pad == "P11" and t == 0)}
    mk = inv["max_kick"]
    if "P1" in ticks and len(ticks["P1"]) > mk:
        keep0 = inv["kick_downbeat"]
        rest = sorted((t for t in ticks["P1"] if not (keep0 and t == 0)),
                      key=lambda t: (-_strength(t), t))
        ticks["P1"] = ({0} if keep0 else set()) | set(rest[:mk - (1 if keep0 else 0)])
    if follow is not None:
        if not fk and not fs:
            ticks = {"P5": set(range(0, BAR_TICKS, 6))}
        if "P16" in ticks:
            ticks["P16"] &= fk
        if "P3" in ticks and fs:
            ticks["P3"] &= clap
        for pad in FOLLOW_GAP_PADS:                      # these look for the gaps the user leaves
            if pad in ticks:
                ticks[pad] = _to_gaps(ticks[pad], fk if pad == "P6" else fk | fs,
                                      (6, 9, 3) if pad == "P6" else (9, 6, 3))
        for pad in follow[2] if len(follow) > 2 else ():
            ticks.pop(pad, None)
    if "P5" in ticks and "P6" in ticks:
        ticks["P5"] -= ticks["P6"]

    vel = preset["accent_velocity"]
    events = []
    for pad, ts in ticks.items():
        note = figures["pads"][pad]["note"]
        if swap:
            note = SWAP_NOTE.get(note, note)
        for t in ts:
            pv = preset.get("pad_velocity", {}).get(pad, {})
            cls = "beat" if t % 12 == 0 else "off" if t % 12 == 6 else "sixteenth" if t % 3 == 0 else "other"
            if pad in ("P2", "P3") and t == 45:
                v = vel["ghost"]
            elif cls in pv:
                v = pv[cls]
            elif t % TICKS_PER_BEAT == 0:
                v = vel["beat_downbeat"]
            else:
                v = vel["normal"]
            events.append({"tick": t, "pad": pad, "note": note,
                           "velocity": max(1, min(127, v))})
    events = _beat_repeat(events, seed, bar_index, repeat, rate, gate, pos, decay)
    events.sort(key=lambda e: (e["tick"], e["pad"]))
    return events


def _beat_repeat(events, seed, bar_index, chance, rate, gate, pos, decay):
    """Beat Repeat: with probability `chance` a zone of the bar (gate length, placed at Start/Mid/End/Random)
    keeps only its first slice (rate length) and repeats it, each repeat softer by `decay`."""
    if chance <= 0.0 or pos >= 4:     # pos 4 = Live: handled in real time by the C DSP
        return events
    rng = Rng(f"{seed}:{bar_index}:rep")
    r1 = rng.random()
    r2 = rng.random()
    if r1 >= chance:
        return events
    L = REPEAT_RATE_TICKS[rate]
    G = REPEAT_GATE_TICKS[gate]
    if pos == 0:
        zs = 0
    elif pos == 1:
        zs = ((BAR_TICKS - G) // 2) // 12 * 12
    elif pos == 2:
        zs = BAR_TICKS - G
    else:
        zs = int(r2 * 4) * 12
        if zs + G > BAR_TICKS:
            zs = BAR_TICKS - G
    ze = zs + G
    if L >= G:
        return events
    slice_ev = [e for e in events if zs <= e["tick"] < zs + L]
    if not slice_ev:
        return events
    out = [e for e in events if not (zs + L <= e["tick"] < ze)]
    k = 1
    f = 1.0
    while zs + k * L < ze:
        f *= (1.0 - decay)
        for e in slice_ev:
            t = e["tick"] + k * L
            if t < ze:
                out.append({"tick": t, "pad": e["pad"], "note": e["note"],
                            "velocity": max(1, min(127, int(e["velocity"] * f)))})
        k += 1
    return out
