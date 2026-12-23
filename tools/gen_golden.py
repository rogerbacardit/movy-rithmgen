"""Write test/golden.txt: engine.generate_bar output over a grid of params."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import engine  # noqa: E402


def main():
    fig, presets = engine.load_data(ROOT)
    lines = []
    for pid in presets:
        for seed in range(1, 9):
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
        for seed in (1, 2):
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
    with open(os.path.join(ROOT, "test", "golden.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
