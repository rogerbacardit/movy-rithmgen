"""Authoring source of the styles added since v0.10: writes data/presets/<id>.json from drum grids.

A grid is one bar: four groups, one per beat. A group of 4 characters is a sixteenth grid, a group of 3 is a triplet
grid; x = hit. Each pad gets its base grid first, then alternatives that Variation can swap in, beat by beat.
Edit the grids and re-run; do not edit the generated JSON by hand."""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAD = {"kick": "P1", "snare": "P2", "clap": "P3", "rim": "P4", "hat": "P5", "open": "P6", "shaker": "P7", "low": "P8",
       "mid": "P9", "high": "P10", "crash": "P11", "ride": "P12", "bell": "P13", "wood": "P14", "tamb": "P15", "sub": "P16"}
WEIGHTS = (10, 3, 2)
FOUR = "x... x... x... x..."
BACK = ".... x... .... x..."
EIGHTHS = "x.x. x.x. x.x. x.x."
SIXTEENTHS = "xxxx xxxx xxxx xxxx"
OFFS = "..x. ..x. ..x. ..x."
DEMBOW = "...x ..x. ...x ..x."

# id: (name, short, bpm, variation, flags, {pad: (grids, (beat, off, sixteenth[, other]) velocities)}) - pads in Layers order.
# flags: k = kick always on the one, b = strict backbeat on 2 and 4, t = written in triplets (Density and fills add triplets,
# not sixteenths; give a fourth velocity, for the two inner notes of each triplet)
STYLES = {
    # ---- Caribbean and Latin ----
    "reggaeton": ("Reggaeton", "RGTN", 92, 20, "k", {
        "kick": ([FOUR, "x... x... x... x..x"], (118, 95, 90)),
        "snare": ([DEMBOW, "...x ..x. ...x ..xx"], (100, 112, 104)),
        "hat": ([EIGHTHS, "x.xx x.x. x.xx x.xx"], (70, 58, 44)),
        "sub": (["x... .... x... ..x.", "x..x .... x..x ...."], (112, 98, 92)),
        "clap": ([".... ..x. .... ..x.", DEMBOW], (90, 88, 78)),
        "shaker": (["..x. ..x. ..x. ..x.", SIXTEENTHS], (44, 56, 38)),
        "rim": ([".... .... .... ...x", ".... .x.. .... .x.x"], (70, 70, 64)),
        "high": ([".... .... .... ....", ".... .... .... ..xx"], (80, 84, 74))}),
    "dembow": ("Dominican Dembow", "DMBW", 118, 25, "k", {
        "kick": (["x..x x... x..x x...", "x... x..x x... x..x"], (118, 96, 98)),
        "snare": (["...x ..x. ...x ..xx", "...x ..x. ..xx ..x."], (104, 112, 106)),
        "hat": ([SIXTEENTHS, "x.xx x.xx x.xx xxxx"], (68, 60, 46)),
        "clap": ([DEMBOW], (90, 94, 88)),
        "sub": (["x..x .... x..x ....", "x... ..x. x... ..x."], (112, 98, 96)),
        "bell": ([".... x... .... x...", "..x. x... ..x. x..x"], (78, 70, 62)),
        "high": ([".... .... .... ..x.", ".... .... .... .xxx"], (84, 88, 80))}),
    "dancehall": ("Dancehall", "DNCH", 100, 25, "k", {
        "kick": (["x..x ..x. x..x ..x.", "x..x .... x..x ..x."], (116, 100, 104)),
        "snare": ([BACK, ".... x... .... x..x"], (110, 80, 62)),
        "hat": (["..x. ..x. ..x. ..xx", EIGHTHS], (55, 74, 50)),
        "rim": ([".... ..x. ...x ..x.", "...x ..x. ...x ...."], (74, 84, 78)),
        "sub": (["x... ..x. x... ....", "x..x .... x..x ...."], (112, 100, 96)),
        "shaker": ([SIXTEENTHS, "x.xx x.xx x.xx x.xx"], (50, 56, 38)),
        "high": ([".... .... .... ....", ".... .... .xx. ..x."], (80, 84, 76))}),
    "one_drop": ("Reggae One Drop", "1DRP", 75, 20, "", {
        "kick": ([".... .... x... ....", ".... .... x... ...x"], (116, 84, 78)),
        "rim": ([".... .... x... ....", ".... .... x... ..x."], (104, 78, 70)),
        "hat": ([EIGHTHS, "x.xx x.x. x.x. x.xx", "x.x x.x x.x x.x"], (58, 82, 42, 50)),
        "open": ([".... .... .... ..x.", "..x. .... .... ..x."], (70, 80, 60)),
        "tamb": ([".... x... .... x...", OFFS], (60, 64, 44)),
        "snare": ([".... .... .... ....", ".... .... .... x..x"], (92, 84, 72)),
        "high": ([".... .... .... ....", ".... .... .... x.x."], (78, 80, 70))}),
    "dub_steppers": ("Dub Steppers", "STEP", 140, 25, "k", {
        "kick": ([FOUR], (116, 90, 84)),
        "snare": ([".... .... x... ....", ".... .... x... ...x"], (108, 80, 66)),
        "hat": ([OFFS, "..xx ..x. ..xx ..x."], (55, 76, 44)),
        "sub": (["x... ..x. .... x...", "x... .... ..x. x..."], (112, 102, 92)),
        "rim": ([".... ...x .... ..x.", ".... ..x. .... .x.x"], (72, 76, 68)),
        "open": ([".... .... .... ..x.", "..x. .... ..x. ...."], (70, 74, 60)),
        "low": ([".... .... .... ....", ".... .... ..x. x..."], (86, 84, 74)),
        "high": ([".... .... .... ....", ".... .... .... .xx."], (82, 80, 74))}),
    "nyabinghi": ("Nyabinghi (heartbeat drums)", "NYAB", 70, 25, "k", {
        "kick": (["x.x. .... x.x. ....", "x.x. .... x.x. ...x"], (108, 74, 64)),
        "low": ([".... x... .... x...", ".... x.x. .... x..."], (80, 62, 54)),
        "high": (["...x ..x. ...x ..xx", "..xx ..x. .x.x ..x.", "..x xx. ..x x.x"], (64, 74, 60, 58)),
        "shaker": ([EIGHTHS, "x.xx x.x. x.xx x.x."], (54, 42, 34)),
        "hat": ([OFFS], (40, 48, 34)),
        "mid": ([".... .... ..x. ....", ".x.. .... ..xx ...."], (66, 70, 58))}),
    "cumbia": ("Cumbia", "CUMB", 92, 20, "k", {
        "kick": (["x... ..x. x... ..x.", "x... ..x. x... x.x."], (112, 90, 84)),
        "hat": (["x.xx x.xx x.xx x.xx"], (78, 60, 48)),
        "bell": ([FOUR, "x... x.x. x... x.x."], (84, 66, 58)),
        "high": (["..x. ..xx ..x. ..xx", "..x. .xx. ..xx ..x."], (76, 90, 72)),
        "low": ([".... x... .... x...", ".... x... .... x..x"], (86, 72, 66)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (62, 48, 38)),
        "rim": ([".... .... .... ....", "..x. .... ..x. ...."], (74, 76, 66))}),
    "son_clave": ("Son / Salsa (3-2 clave)", "SON", 95, 20, "", {
        "rim": (["x..x ..x. ..x. x..."], (104, 98, 96)),
        "high": (["..x. ..xx ..x. ..xx", "..x. x.xx ..x. ..xx"], (72, 92, 76)),
        "kick": (["...x ..x. ...x ..x.", "...x ..x. ...x ...."], (92, 100, 90)),
        "bell": (["x.x. x.xx x.xx x.x.", "x.xx x.x. x.xx x.xx"], (90, 64, 58)),
        "hat": ([EIGHTHS], (60, 48, 38)),
        "low": ([".... ..x. .... ..xx", ".... .... .... ..xx"], (80, 86, 78)),
        "shaker": ([SIXTEENTHS], (54, 44, 34))}),
    "bachata": ("Bachata", "BACH", 128, 20, "k", {
        "kick": (["x... .... x... x...", "x... .... x..x x..."], (108, 84, 76)),
        "high": ([EIGHTHS, "x.xx x.x. x.xx x.x."], (82, 60, 50)),
        "low": ([".... .... .... x...", ".... .... .... x.x."], (100, 80, 70)),
        "hat": (["x.xx x.xx x.xx x.xx", EIGHTHS], (72, 54, 44)),
        "rim": (["..x. ..x. ..x. ..x.", "..x. ..xx ..x. ..x."], (60, 66, 54)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (54, 42, 36))}),
    "afrobeats": ("Afrobeats", "AFRO", 104, 25, "k", {
        "kick": (["x... ..x. x... ..x.", "x... ...x ..x. ..x."], (112, 96, 90)),
        "rim": (["...x ..x. ..x. x...", "...x ..x. .... x.x."], (94, 92, 90)),
        "shaker": (["x.xx x.xx x.xx x.xx", SIXTEENTHS], (62, 50, 40)),
        "hat": (["x.xx x.xx x.xx x.xx", EIGHTHS], (62, 54, 40)),
        "high": (["..x. .... ...x ..x.", ".x.. ..x. ...x ...."], (72, 80, 72)),
        "low": ([".... ..x. .... ..x.", ".... ...x .... x..."], (80, 84, 76)),
        "open": ([".... .... .... ..x."], (60, 72, 56)),
        "snare": ([".... .... .... ....", ".... .... .... x..."], (84, 74, 60))}),
    "amapiano": ("Amapiano", "PIAN", 112, 25, "k", {
        "kick": ([FOUR, "x... x... x... ...."], (100, 78, 72)),
        "low": (["...x ..x. ...x ..xx", "...x ..x. .x.x ..x."], (92, 104, 100)),
        "hat": (["..x. ..x. ..x. ..x.", "x.xx x.xx x.xx x.xx"], (50, 70, 44)),
        "shaker": ([SIXTEENTHS], (54, 60, 40)),
        "rim": (["...x .... .x.. x...", "..x. ...x ..x. x..."], (82, 80, 80)),
        "sub": (["...x ..x. .... ..x.", ".... ..x. ...x ..x."], (98, 108, 102)),
        "clap": ([".... .... .... x...", BACK], (76, 60, 54)),
        "high": ([".... .... .... ....", ".... .x.. .... .x.x"], (70, 74, 68))}),
    "organic_house": ("Organic House", "ORGN", 116, 25, "k", {
        "kick": ([FOUR], (104, 78, 70)),
        "shaker": (["x.xx x.xx x.xx x.xx", SIXTEENTHS], (54, 46, 34)),
        "high": (["..x. .x.. ..xx ....", "...x .x.. ..x. .x.."], (68, 80, 70)),
        "hat": ([OFFS, "..x. ..xx ..x. ..x."], (46, 66, 42)),
        "low": ([".... ..x. .... ...x", ".... ...x .... ..x."], (76, 82, 76)),
        "rim": (["...x .... ..x. ....", "...x ..x. .... .x.."], (68, 72, 68)),
        "tamb": ([".... x... .... x..."], (54, 50, 40)),
        "ride": ([".... .... .... ....", "..x. .... ..x. ...."], (48, 52, 40))}),
    # ---- Calm ----
    "lofi": ("Lo-Fi Hip Hop (swung)", "LOFI", 78, 25, "kb", {
        "kick": (["x.. ..x x.. ...", "x.. ... ..x ..x", "x.. ..x ..x ..."], (100, 80, 74, 78)),
        "snare": ([BACK], (84, 60, 48)),
        "hat": (["x.x x.x x.x x.x", "x.. x.x x.. x.x"], (58, 44, 38, 40)),
        "rim": (["... ... ... ..x", "... ..x ... ..x"], (52, 50, 46, 50)),
        "open": (["... ... ... ...", "... ... ... ..x"], (50, 50, 46, 50)),
        "shaker": (["x.x x.x x.x x.x"], (36, 34, 30, 30)),
        "ride": (["... ... ... ...", "x.. ... x.. ..."], (44, 40, 36, 38))}),
    "trip_hop": ("Trip Hop", "TRIP", 84, 25, "kb", {
        "kick": (["x.x. ...x ..x. ....", "x.x. .... ..xx ....", "x... ...x .xx. ...."], (112, 94, 84)),
        "snare": ([BACK], (106, 70, 48)),
        "hat": ([EIGHTHS, "x.xx x.x. x.x. x.xx"], (66, 52, 38)),
        "ride": ([".... .... .... ....", "x... x... x... x..."], (56, 48, 40)),
        "open": ([".... .... .... ....", ".... .... .... ..x."], (64, 68, 54)),
        "rim": ([".... .... .x.. ....", "...x .... .x.. ...x"], (52, 52, 48)),
        "sub": (["x... .... ..x. ....", "x... ...x .... ...."], (104, 92, 84))}),
    "downtempo": ("Downtempo / Chillout", "DOWN", 95, 20, "kb", {
        "kick": (["x... .... ..x. ....", "x... ...x ..x. ...."], (104, 84, 74)),
        "snare": ([BACK], (84, 60, 44)),
        "hat": (["..x. ..x. ..x. ..x.", "..x. x.x. ..x. ..xx"], (44, 60, 36)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (46, 40, 30)),
        "rim": (["...x .... .... .x..", ".... ..x. ...x ...."], (56, 58, 54)),
        "high": ([".... .... .... ....", "..x. .... .x.. ..x."], (60, 64, 56)),
        "ride": ([".... .... .... ....", "x... .... x... ...."], (46, 42, 36))}),
    "ambient_pulse": ("Ambient Pulse", "AMBP", 80, 20, "k", {
        "kick": (["x... .... .... ....", "x... .... ..x. ...."], (84, 60, 52)),
        "hat": (["..x. .... ..x. ....", "..x. .... .... ..x."], (38, 46, 32)),
        "ride": ([".... .... x... ....", ".... x... .... ...."], (44, 38, 32)),
        "rim": ([".... .... .... ..x.", ".... ...x .... ...."], (42, 46, 38)),
        "shaker": ([".... x... .... x...", ".... x.x. .... x..."], (34, 30, 26)),
        "low": ([".... .... .... ....", ".... .... ...x ...."], (56, 54, 48))}),
    "ambient_drift": ("Ambient Drift (no beat)", "AMBD", 70, 45, "", {
        "ride": (["x... .... .... ..x.", ".... ..x. .... ....", "... ..x ... ..."], (42, 38, 34, 36)),
        "hat": ([".... ..x. ...x ....", "..x. .... .... .x..", "... x.x ... ..x"], (32, 38, 30, 32)),
        "high": ([".... .... .x.. ....", ".... ...x .... ....", "... ... ..x ..."], (46, 48, 42, 44)),
        "mid": (["...x .... .... ....", ".... .... .... x..."], (46, 46, 42)),
        "rim": ([".... .... .... ....", "..x. .... .... ...x"], (38, 40, 36)),
        "kick": ([".... .... .... ....", "x... .... .... ...."], (62, 50, 46))}),
    "ambient_tribal": ("Ambient Tribal", "TRBL", 90, 30, "k", {
        "kick": (["x... .... x... ....", "x... .... x... ..x."], (90, 66, 58)),
        "low": (["...x ..x. .... ..x.", "..x. ..x. ...x ...."], (70, 78, 72)),
        "high": ([".... x... ..x. .x..", ".x.. .... ..xx x..."], (60, 62, 56)),
        "shaker": ([EIGHTHS, "x.xx x.x. x.xx x.x."], (44, 34, 28)),
        "mid": ([".x.. .... .... x...", ".... ..x. .x.. ...."], (62, 62, 56)),
        "hat": ([OFFS], (34, 42, 30)),
        "tamb": ([".... .... .... ....", ".... .... .... x..."], (44, 40, 34))}),
    # ---- Minimal ----
    "phasing": ("Minimalist Phasing (3 and 5 over 4)", "PHAS", 110, 20, "", {
        "rim": (["x..x ..x. .x.. x..x"], (74, 70, 68)),
        "mid": (["x... .x.. ..x. ...x"], (78, 76, 74)),
        "hat": ([EIGHTHS, "x.x. ..x. x.x. ..x."], (46, 38, 32)),
        "high": (["..x. .... x... ..x.", "x... ..x. .... x..."], (64, 62, 58)),
        "kick": (["x... .... .... ....", "x... .... x... ...."], (86, 70, 62)),
        "wood": (["x.x. .x.x x.x. .x.x"], (50, 48, 46))}),
    "dub_techno": ("Dub Techno", "DUBT", 120, 20, "k", {
        "kick": ([FOUR], (106, 74, 66)),
        "open": ([OFFS, "..x. .... ..x. ..x."], (44, 60, 40)),
        "rim": ([".... ...x .... ..x.", "...x .... ...x ...."], (56, 58, 56)),
        "hat": (["...x ...x ...x ...x", "x..x ...x x..x ...x"], (38, 40, 36)),
        "clap": ([".... .... .... ....", BACK], (62, 48, 40)),
        "sub": (["..x. .... ..x. ....", ".... ..x. .... ..x."], (84, 92, 80)),
        "low": ([".... .... .... ....", ".... .... .... .x.."], (58, 58, 54))}),
    "microhouse": ("Microhouse", "MICR", 124, 30, "k", {
        "kick": ([FOUR], (108, 76, 68)),
        "hat": ([OFFS, "..x. ..xx ..x. .xx."], (44, 70, 42)),
        "rim": (["...x .... .x.. ..x.", ".x.. ...x .... .x.."], (70, 72, 68)),
        "clap": ([BACK], (74, 54, 46)),
        "bell": ([".... .... ...x ....", ".... .x.. .... ...x"], (46, 48, 44)),
        "high": (["..x. .... .... .x..", ".... ..x. .x.. ...."], (56, 60, 54)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (38, 34, 26)),
        "tamb": ([".... .... .... ....", "...x .... ...x ...."], (44, 46, 40))}),
    # ---- Alternative ----
    "uk_garage": ("UK Garage / 2-Step", "2STP", 132, 25, "kb", {
        "kick": (["x... .... ..x. ....", "x... ...x ..x. ...."], (112, 100, 88)),
        "snare": ([BACK], (106, 70, 50)),
        "hat": (["..x. x.x. ..x. x.xx", "..xx ..x. ..xx ..x."], (54, 76, 46)),
        "rim": (["...x .... .x.. ..x.", ".... ..xx .... .x.."], (68, 70, 66)),
        "open": ([".... .... .... ....", "..x. .... ..x. ...."], (70, 80, 60)),
        "shaker": ([SIXTEENTHS], (44, 52, 34)),
        "sub": (["x... ..x. .... ....", "x... .... ..x. ..x."], (108, 100, 90))}),
    "half_time": ("Indie / Dream Pop (half time)", "HALF", 130, 20, "k", {
        "kick": (["x..x .... .... ..x.", "x... ..x. .... ..x."], (112, 94, 88)),
        "snare": ([".... .... x... ....", ".... .... x... ...x"], (110, 80, 60)),
        "ride": ([EIGHTHS, "x... x... x... x..."], (72, 54, 44)),
        "hat": ([".... x... .... x..."], (58, 52, 42)),
        "low": ([".... .... .... ....", ".... .... .... x.x."], (90, 84, 74)),
        "tamb": ([".... .... x... ....", OFFS], (60, 52, 44)),
        "crash": ([".... .... .... ...."], (92, 84, 76))}),
    "motorik": ("Motorik / Krautrock", "MOTR", 145, 15, "kb", {
        "kick": (["x.x. ..x. x.x. ..x.", "x.x. ..x. x.x. ...."], (112, 96, 84)),
        "snare": ([BACK], (106, 72, 50)),
        "hat": ([EIGHTHS], (78, 62, 44)),
        "ride": ([".... .... .... ....", EIGHTHS], (66, 52, 40)),
        "open": ([".... .... .... ....", ".... .... .... ..x."], (76, 84, 64)),
        "tamb": ([".... .... .... ....", BACK], (62, 56, 44)),
        "crash": ([".... .... .... ...."], (98, 88, 78))}),
    # ---- Flamenco (v0.14). The twelve-beat palos are one bar of triplets: twelve counts, four to a bar line ----
    "tangos_flamencos": ("Tangos flamencos", "TNGF", 88, 25, "k", {
        "clap": ([".... x... x... x...", ".... x... x.x. x.x."], (106, 86, 72)),
        "kick": (["x... .... x... ..x.", "x... ..x. x... ...."], (108, 90, 80)),
        "snare": (["..x. x... ..x. x..x", "..xx x... ..x. x.xx"], (96, 78, 58)),
        "rim": ([OFFS, "..xx ..x. ..xx ..x."], (60, 74, 56)),
        "shaker": ([EIGHTHS, "x.xx x.xx x.xx x.xx"], (52, 46, 36)),
        "wood": ([".... .... .... ..xx", ".... ..xx .... xxxx"], (80, 74, 64)),
        "low": ([".... .... .... ....", "x... .... ..x. ...."], (84, 78, 66))}),
    "rumba_flamenca": ("Rumba flamenca", "RUMB", 112, 20, "k", {
        "kick": (["x... ..x. x... ..x.", "x..x ..x. x... ..x."], (112, 92, 88)),
        "snare": (["...x ..x. ...x ..x.", "...x ..x. ...x x.x."], (92, 102, 98)),
        "clap": (["..x. x.x. ..x. x.x.", ".xx. x.x. ..x. x.xx"], (98, 82, 64)),
        "shaker": ([SIXTEENTHS], (58, 64, 40)),
        "high": ([".... .... .... ..xx", "..x. .xx. ..x. ..xx"], (78, 84, 72)),
        "rim": (["x... x... x... x...", "x..x ..x. x..x ..x."], (66, 70, 62)),
        "low": ([".... ..x. .... ....", "...x .... ...x ..x."], (82, 88, 76))}),
    "bulerias": ("Bulería", "BULR", 75, 25, "kt", {
        "clap": (["x.. x.. x.x .x.", "x.. x.. xxx .x."], (112, 90, 90, 100)),
        "kick": (["x.. ... x.. .x.", "x.. x.. ... .x."], (108, 90, 84, 98)),
        "snare": (["... x.. ..x .x.", ".xx x.. ..x .x."], (94, 80, 76, 88)),
        "shaker": (["xxx xxx xxx xxx"], (56, 44, 40, 42)),
        "rim": ([".xx .xx .x. x.x", ".x. .xx .x. xxx"], (62, 60, 58, 66)),
        "wood": (["... ... ... ..x", "... .xx ... xxx"], (78, 72, 66, 74)),
        "low": (["... ... ... ...", "x.. ... x.. ..."], (84, 78, 70, 78))}),
    "solea_alegrias": ("Soleá / Alegrías", "SOLE", 50, 20, "t", {
        "clap": (["..x ..x .x. x.x", "..x ..x xx. x.x"], (96, 90, 90, 108)),
        "kick": (["..x ... .x. ..x", "..x ..x ... ..x"], (90, 88, 84, 106)),
        "snare": (["... ..x ... x..", "x.. ..x .x. x.."], (80, 74, 70, 88)),
        "shaker": (["xxx xxx xxx xxx"], (46, 40, 38, 42)),
        "rim": (["xx. xx. x.x .x.", "xx. x.. x.x .x."], (56, 54, 52, 58)),
        "wood": (["... ... ... ...", "... ... .xx xxx"], (74, 70, 64, 76))}),
    "seguiriya": ("Seguiriya", "SEGR", 55, 20, "kt", {
        "clap": (["x.x .x. .x. .x.", "x.x .x. .xx .x."], (108, 90, 90, 102)),
        "kick": (["x.. ... .x. ...", "x.x ... .x. ..."], (106, 88, 84, 100)),
        "snare": (["..x .x. ... .x.", "..x .x. ..x .x."], (84, 76, 72, 90)),
        "shaker": (["xxx xxx xxx xxx"], (46, 40, 38, 42)),
        "rim": ([".x. x.x x.x x.x", ".x. x.. x.x x.."], (56, 52, 50, 58)),
        "low": (["... ... ... ...", "x.. ... .x. ..."], (88, 80, 72, 84))}),
    "tanguillos": ("Tanguillos", "TNGL", 108, 20, "kt", {
        "kick": (["x.. x.. x.. x..", "x.. x.x x.. x.."], (106, 88, 84, 86)),
        "clap": (["x.x .x. x.x .x.", "x.x .x. x.x xx."], (100, 86, 84, 92)),
        "snare": (["..x x.. ..x x..", "..x x.. ..x x.x"], (90, 78, 74, 74)),
        "shaker": (["xxx xxx xxx xxx"], (58, 46, 42, 44)),
        "rim": ([".xx .xx .xx .xx", ".x. .xx .x. .xx"], (60, 58, 56, 62)),
        "high": (["... ... ... ..x", "... ..x ... xxx"], (78, 74, 70, 80))}),
    "flamenco_pop": ("Flamenco Pop (808 and palmas)", "FLPP", 100, 25, "k", {
        "sub": (["x... ..x. .... ..x.", "x..x .... ..x. ...."], (116, 102, 94)),
        "clap": ([".... x... x.x. x...", ".... x..x x.x. x.xx"], (106, 88, 74)),
        "kick": (["x... .... ..x. ....", "x... ..x. ..x. ...."], (114, 98, 90)),
        "hat": (["x.x. x.x. x.x. xxxx", "x.xx x.x. xxxx x.x."], (60, 50, 40)),
        "rim": (["..x. ..x. ...x ..x.", "..xx ..x. ..x. ..xx"], (64, 78, 66)),
        "snare": ([".... .... .... x...", ".... .... x... x..x"], (100, 80, 64)),
        "wood": ([".... .... .... ....", ".... .... .... xxxx"], (78, 72, 64))}),
    "flamenco_trap": ("Flamenco Trap (bulería and 808)", "FLTR", 70, 25, "kt", {
        "sub": (["x.. ... x.. .x.", "x.. ..x ... .x."], (116, 100, 94, 104)),
        "clap": (["x.. x.. x.x .x.", "x.. x.. x.x xx."], (104, 86, 84, 98)),
        "snare": (["... ... x.. ...", "... ... x.. ..x"], (108, 84, 78, 80)),
        "hat": (["xxx xxx xxx xxx", "x.x x.x xxx x.x"], (64, 50, 46, 46)),
        "kick": (["x.. ... ... .x.", "x.. ..x ... .x."], (112, 96, 90, 98)),
        "rim": ([".x. .xx ... ..x", ".xx .x. .x. ..x"], (62, 60, 58, 68)),
        "high": (["... ... ... ...", "... ... ... xxx"], (78, 74, 70, 80))}),
    # ---- More Latin (v0.14) ----
    "salsa": ("Salsa (2-3 clave)", "SLSA", 96, 20, "", {
        "rim": (["..x. x... x..x ..x."], (104, 100, 96)),
        "wood": (["x.x. xx.x x.xx .x.x", "x.x. xx.x x.xx xx.x"], (86, 76, 72)),
        "high": (["..x. ..xx ..x. ..xx", "..x. .xxx ..x. ..xx"], (74, 92, 82)),
        "sub": (["...x ..x. ...x ..x.", "...x ..x. ...x x..."], (100, 104, 92)),
        "bell": (["x.x. x.xx x.x. x.xx", "x.xx x.xx x.x. x.xx"], (92, 66, 58)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (64, 48, 38)),
        "low": (["...x .... ...x ..x.", ".... .... ...x ..xx"], (80, 88, 84)),
        "kick": ([".... ..x. .... ..x.", "...x ..x. ...x ..x."], (88, 98, 84))}),
    "merengue": ("Merengue", "MERE", 140, 20, "k", {
        "kick": ([FOUR], (112, 86, 80)),
        "shaker": (["x.xx x.xx x.xx x.xx", "x.xx x.xx xxxx x.xx"], (76, 56, 48)),
        "low": ([".... ..x. .... x.xx", ".... ..xx ..x. x.xx"], (96, 92, 86)),
        "rim": (["x.x. x.x. x.xx x.x.", "x..x x.x. x..x x.x."], (74, 66, 58)),
        "high": (["..xx ..x. ..xx ..x.", "..x. ..xx ..x. ..xx"], (72, 82, 72)),
        "sub": (["x... .... x... ....", "x... ..x. x... ..x."], (108, 92, 86)),
        "bell": ([".... .... .... ....", FOUR], (78, 64, 56)),
        "snare": ([".... .... .... ....", ".... .... .... xxxx"], (88, 80, 74))}),
    "cha_cha_cha": ("Cha-cha-chá", "CHA", 122, 15, "", {
        "bell": ([FOUR, "x... x... x... x.x."], (94, 70, 60)),
        "shaker": (["x... x.x. x... x.x.", "x.x. x.x. x... x.x."], (74, 60, 48)),
        "high": ([".... x... .... x.x.", "..x. x... ..x. x.x."], (90, 86, 70)),
        "kick": (["x... ..x. x... ....", "x... ..x. x... ..x."], (100, 88, 80)),
        "low": ([".... .... .... x.x.", ".... ..x. .... x.x."], (86, 90, 74)),
        "sub": (["x... ..x. .... x...", "x... ..x. x... ...."], (104, 96, 86)),
        "rim": ([".... x... .... x...", ".... x... .... x.xx"], (66, 62, 54))}),
    "guaguanco": ("Rumba guaguancó", "GUAG", 100, 25, "", {
        "rim": (["x..x ...x ..x. x..."], (104, 98, 98)),
        "wood": (["x.xx .x.x x.x. xx.x"], (80, 72, 68)),
        "low": (["x... ...x x... ....", "x... .... x..x ...."], (94, 84, 84)),
        "mid": (["..x. ..xx ..x. ..xx", "..x. .x.x ..x. ..xx"], (80, 92, 82)),
        "high": ([".... .xx. ...x .x..", "..xx .x.. .x.x ..xx"], (84, 88, 82)),
        "shaker": (["x.xx x.xx x.xx x.xx"], (54, 44, 36)),
        "kick": ([".... ...x .... ....", "...x .... .... ..x."], (90, 88, 86))}),
    "samba": ("Samba", "SMBA", 102, 20, "k", {
        "kick": (["x..x x... x..x x...", "x..x x..x x... x..x"], (96, 80, 78)),
        "low": ([".... x... .... x...", ".... x... .... x.xx"], (112, 84, 76)),
        "shaker": ([SIXTEENTHS], (72, 56, 46)),
        "wood": (["x.x. xx.x .x.x .xx.", ".x.x .xx. x.x. xx.x"], (92, 86, 82)),
        "snare": (["x..x ..x. x..x ..x.", "x.xx x.xx x.xx x.xx"], (66, 72, 54)),
        "tamb": (["x..x x..x x..x x..x"], (66, 52, 48)),
        "bell": ([".... .... .... ....", "x.x. .xx. x.x. .xx."], (80, 74, 66))}),
}


def main():
    with open(os.path.join(ROOT, "data", "figures.json"), encoding="utf-8") as f:
        fig = json.load(f)["figures"]
    by_hits = {tuple(g["hits"]): fid for fid, g in fig.items()}
    by_hits[(0, 0, 0)] = "rest"
    by_hits[(1, 0, 0)] = "quarter"
    rest = {"T%d" % b: {"rest": 10} for b in range(1, 5)}
    for sid, (name, short, bpm, var, flags, pads) in STYLES.items():
        rules, vel = {p: dict(rest) for p in PAD.values()}, {}
        for pname, (grids, v) in pads.items():
            weights = [{} for _ in range(4)]
            for g, w in zip(grids, WEIGHTS):
                groups = g.split()
                assert len(groups) == 4, (sid, pname, g)
                for b, s in enumerate(groups):
                    assert len(s) in (3, 4) and set(s) <= {"x", "."}, (sid, pname, g)
                    fid = by_hits[tuple(int(c == "x") for c in s)]
                    weights[b][fid] = weights[b].get(fid, 0) + w
            rules[PAD[pname]] = {"T%d" % (b + 1): weights[b] for b in range(4)}
            vel[PAD[pname]] = dict(zip(("beat", "off", "sixteenth", "other"), v))
        used = [PAD[p] for p in pads]
        spare = [p for p in PAD.values() if p not in used]
        out = {"id": sid, "name": name, "short": short, "suggested_bpm": bpm, "kit": "any", "swing_default": 0.0,
               "defaults": {"density": 50, "variation": var, "triplet": 0, "layers": len(used)},
               "invariants": {"kick_downbeat": "k" in flags, "backbeat": "b" in flags, "accent_early": True, "max_kick": 6},
               **({"grid": "ternary"} if "t" in flags else {}),
               "layer_order": [[p] for p in used[:7]] + [used[7:] + spare],
               "accent_velocity": {"beat_downbeat": 90, "normal": 70, "ghost": 42},
               "pad_velocity": vel, "rules": rules}
        head = json.dumps({k: v for k, v in out.items() if k != "rules"}, ensure_ascii=False, indent=1)[:-2]
        body = ",\n".join('  "%s": %s' % (p, json.dumps(r)) for p, r in rules.items())
        with open(os.path.join(ROOT, "data", "presets", sid.replace("_", "-") + ".json"), "w", encoding="utf-8") as f:
            f.write(head + ',\n "rules": {\n' + body + "\n }\n}\n")


if __name__ == "__main__":
    main()
