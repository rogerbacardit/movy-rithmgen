"""Write test/golden.txt: engine.generate_bar output over a grid of params.

Every style gets the full grid with `--full OUT STYLE...` (tools/check.sh runs that for all of them, in parallel).
The committed test/golden.txt keeps the full grid for the first 8 styles and fewer seeds for the later ones, to stay small."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import engine  # noqa: E402


FIRST = ("french_touch", "industrial", "pop_rock_alt", "minimal", "full_bigbeat", "jazz_fusion", "bossa_nova", "experimental")


def main():
    fig, presets = engine.load_data(ROOT)
    out = os.path.join(ROOT, "test", "golden.txt")
    full = sys.argv[1:2] == ["--full"]
    if full:
        out = sys.argv[2]
        presets = {pid: presets[pid] for pid in sys.argv[3:]}
    lines = []
    for pid in presets:
        for seed in range(1, 9 if full or pid in FIRST else 2):
            for bar in range(4):
                for layers in (1, 3, 6, 10, 16):
                    for d in (0.0, 0.5, 1.0):
                        for v in (0.0, 0.5, 1.0):
                            for tm in (0.0, 0.5):
                                ev = engine.generate_bar(presets[pid], fig, density=d, variation=v, layers=layers,
                                                         triplet_mix=tm, seed=seed, bar_index=bar)
                                body = " ".join("%d:%s:%d" % (e["tick"], e["pad"][1:], e["velocity"]) for e in ev)
                                lines.append("%s %d %d %d %s %s %s | %s" % (pid, seed, bar, layers, d, v, tm, body))
    for pid in presets:                      # Beat Repeat: chance 1 forces it; every rate x gate x position, two decays
        for seed in (1, 2) if full or pid in FIRST else (1,):
            for bar in (0, 1):
                for rate in range(5):
                    for gate in range(4):
                        for pos in range(4):
                            for decay in (0.2, 0.5):
                                ev = engine.generate_bar(presets[pid], fig, density=0.5, variation=0.5, layers=16,
                                                         triplet_mix=0.0, seed=seed, bar_index=bar,
                                                         repeat=1.0, rate=rate, gate=gate, pos=pos, decay=decay)
                                body = " ".join("%d:%s:%d" % (e["tick"], e["pad"][1:], e["velocity"]) for e in ev)
                                lines.append("%s %d %d %d %s %s %s %s %d %d %d %s | %s" % (
                                    pid, seed, bar, 16, 0.5, 0.5, 0.0, 1.0, rate, gate, pos, decay, body))
    grooves = (((), ()), ((0, 24), (12, 36)), ((0, 6, 30), (12, 36, 45)), ((0, 12, 24, 36), ()), ((), (24,)),
               ((0, 9, 18, 27, 42), (12, 36)), ((0, 4, 8, 24), (15, 33)), (tuple(range(0, 48, 3)), (12, 36)))
    for pid in presets:                      # Follow: the user's kick and snare
        for seed in (1, 2, 3) if full or pid in FIRST else (1,):
            for bar in (0, 3):
                for layers in (2, 6, 16):
                    for d in (0.0, 0.5, 1.0):
                        for v in (0.0, 0.6):
                            for gi, (k, s) in enumerate(grooves):
                                mute = ((), (4,), (3, 5), (6, 16))[gi % 4]
                                ev = engine.generate_bar(presets[pid], fig, density=d, variation=v, layers=layers,
                                                         seed=seed, bar_index=bar, follow=(k, s, ["P%d" % p for p in mute]))
                                body = " ".join("%d:%s:%d" % (e["tick"], e["pad"][1:], e["velocity"]) for e in ev)
                                lines.append("F %s %d %d %d %s %s %x %x %x | %s" % (
                                    pid, seed, bar, layers, d, v, sum(1 << t for t in k), sum(1 << t for t in s), sum(1 << p for p in mute), body))
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
