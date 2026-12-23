"""Write docs/index.html. Every groove drawn there is real output of tools/engine.py; style texts come from README.md."""
import html
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import engine  # noqa: E402

COL = {"P1": "#ff0000", "P2": "#3b5bff", "P3": "#80f3ff", "P4": "#972bff", "P5": "#fadc3b", "P6": "#ffbf5f", "P7": "#b6ff0e",
       "P8": "#c93c00", "P9": "#995628", "P10": "#ff9b76", "P11": "#269e72", "P12": "#31adff", "P13": "#ff2bd4",
       "P14": "#90821f", "P15": "#00ff00", "P16": "#ff1032"}      # as on the Move (snare lightened to read on a dark page)
DARK_TEXT = ("P3", "P5", "P6", "P7", "P10", "P12", "P15")


def grid(rows, names):
    """rows = [(pad, {tick: velocity})]; one bar, 48 ticks."""
    lw, w, rh = 82, 384, 17
    h = rh * len(rows) + 4
    s = ['<svg viewBox="0 0 %d %d" role="img" aria-label="One bar, one row per sound">' % (lw + w, h)]
    for st in range(16):
        s.append('<rect class="%s" x="%d" y="0" width="22" height="%d"/>' % ("b" if st // 4 % 2 == 0 else "o", lw + st * 24 + 1, h))
    for i, (pad, hits) in enumerate(rows):
        y = i * rh + 3
        s.append('<text x="0" y="%d">%s</text>' % (y + 11, html.escape(names[pad])))
        for t, v in sorted(hits.items()):
            s.append('<rect x="%g" y="%d" width="%d" height="13" rx="2.5" fill="%s" opacity="%.2f"/>' % (
                lw + t * 8 + 2, y, 14 if t % 3 else 20, COL[pad], 0.35 + 0.65 * min(1, v / 115)))
    return "".join(s) + "</svg>"


def rows_of(ev, preset):
    by = {}
    for e in ev:
        by.setdefault(e["pad"], {})[e["tick"]] = e["velocity"]
    order = [p for g in preset["layer_order"] for p in g]
    return [(p, by[p]) for p in order if p in by]


def main():
    F, P = engine.load_data(ROOT)
    names = {k: v["name"] for k, v in F["pads"].items()}
    readme = open(os.path.join(ROOT, "README.md"), encoding="utf-8").read()
    texts = re.findall(r"^\| ([^|]+?) \| (\d+) \| ([^|]+?) \|$", readme.split("## Styles")[1].split("\n## ")[0], re.M)
    ids = json.load(open(os.path.join(ROOT, "module.json")))["params_spec"]["style"]["values"]
    assert len(texts) == len(ids), (len(texts), len(ids))

    cards = []
    for pid, (name, bpm, text) in zip(ids, texts):
        p, d = P[pid], P[pid]["defaults"]
        assert int(bpm) == p["suggested_bpm"], pid
        ev = engine.generate_bar(p, F, density=0.5, variation=0, layers=d["layers"], triplet_mix=0)
        cards.append('<figure><figcaption><b>%s</b> <i>%s BPM</i><br>%s</figcaption>%s</figure>' % (
            html.escape(name), bpm, html.escape(text), grid(rows_of(ev, p), names)))

    by_note = {v["note"]: k for k, v in F["pads"].items()}
    pads = []
    for row in range(3, -1, -1):
        for c in range(4):
            n = 36 + row * 4 + c
            p = by_note[n]
            pads.append('<div style="background:%s;color:%s"><b>%s</b>%d</div>' % (COL[p], "#111" if p in DARK_TEXT else "#fff", names[p], n))

    k, s = (0, 18, 30), (12, 36)
    ft = P["french_touch"]
    ev = engine.generate_bar(ft, F, density=0.5, variation=0, layers=ft["defaults"]["layers"], follow=(k, s))
    yours = grid([("P1", {t: 115 for t in k}), ("P2", {t: 115 for t in s})], names)
    rest = grid(rows_of(ev, ft), names)

    tpl = open(os.path.join(ROOT, "docs", "index.template.html"), encoding="utf-8").read()
    out = (tpl.replace("{{STYLES}}", "\n".join(cards)).replace("{{NSTYLES}}", str(len(ids))).replace("{{PADS}}", "".join(pads))
           .replace("{{YOURS}}", yours).replace("{{REST}}", rest)
           .replace("{{VERSION}}", json.load(open(os.path.join(ROOT, "module.json")))["version"]))
    assert "{{" not in out
    open(os.path.join(ROOT, "docs", "index.html"), "w", encoding="utf-8").write(out)


if __name__ == "__main__":
    main()
