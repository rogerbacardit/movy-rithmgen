# RithmGen

A musical **rhythm generator MIDI FX** for Ableton Move (Movy / Schwung). It is clocked by Move's transport and emits drum notes on its own: no input needed, no sounds inside. The instrument that follows it in the chain (Drum Rack, TR-8S kit, sampler...) makes the sound.

It is **not random noise**. Each bar is split into four beat circles (T1 = 1/4 ... T4 = 4/4). Every drum pad gets one rhythmic figure per beat (quarter, two eighths, offbeat, syncopation, triplet...) chosen by a per-style rule engine, and hard musical invariants are enforced afterwards (kick on the one, snare/clap backbeat on 2 and 4, ghost notes only on the last 16th of beat 4, secondary percussion only near the end of the bar).

## Controls

| Control | Function |
|---|---|
| K1 | Density |
| K2 | Variation (0 = fixed base groove) |
| K3 | Triplet mix (binary to ternary) |
| K4 | Style (French Touch / Industrial) |
| Page 2 | Layers (1-4 complexity), Regen (new seed) |
| Pad + step LEDs | Pattern view, one colour per instrument: kick red, snare blue, clap light blue, rim violet, closed hat yellow, open hat amber, shaker lime, tambourine green, toms orange, crash/ride white, cowbell/woodblock magenta, sub 808 dark red. Pads (rack notes 36-67): bright colour = plays in this bar, dim same colour = in the kit but silent. The 16 steps show the main instrument hitting each step; white = playhead on an empty step |

Pads play and record normally. Nothing is selected or edited per instrument.

## Styles

- **French Touch / House**, 120 BPM, TR-909 Detroit style kit.
- **Industrial / Alt-Rock**, 90 BPM, TR-8S FM style kit.

Suggested BPM is only displayed; Move's tempo is never changed. Presets are plain JSON in [data/presets/](data/presets/).

## Drum map

P1 Kick 36, P2 Snare 38, P3 Clap 39, P4 Rim 37, P5 Closed HH 42, P6 Open HH 46, P7 Shaker 70, P8-P10 Toms 41/45/48, P11 Crash 49, P12 Ride 51, P13 Cowbell 56 (36% per bar), P14 Woodblock 76, P15 Tambourine 54, P16 Sub 808 35. See [data/figures.json](data/figures.json).

## Repository layout

```
data/figures.json        figure catalog, 12 ticks/beat grid, pad map
data/presets/*.json      style rules (weights per pad per beat, layer order)
docs/SPEC.md             full technical spec, rules of thumb, step reference table
tools/engine.py          Python reference engine (source of truth for the C port)
test/test_engine.py      unit tests (invariants over many seeds)
module.json              Move module manifest
src/                     C DSP (rithmgen.c + generated rithmgen_data.h)
tools/gen_*.py           regenerate the C data header and golden test vectors
```

## Status

Spec, data, presets, the Python reference engine and the C DSP are done. The C port reproduces the Python engine exactly (3456 golden cases) and passes a host smoke test (`make test`). Not yet tested by ear on a real Move.

## Install

```bash
make arm      # needs aarch64-linux-gnu-gcc; builds build/stage/rithmgen/
scp -r build/stage/rithmgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
```

Restart the Move, then add RithmGen as a MIDI FX on a drum track. It follows Move's transport and plays on MIDI channel 10 (notes 35-76).

## Try the engine

```bash
python3 -m unittest discover -s test -v
python3 - <<'PY'
import sys; sys.path.insert(0, 'tools')
import engine
figures, presets = engine.load_data('.')
for e in engine.generate_bar(presets['french_touch'], figures, seed=3):
    print(e['tick'], e['pad'], e['velocity'])
PY
```
