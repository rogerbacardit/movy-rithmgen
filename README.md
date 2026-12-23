# RithmGen

A musical **rhythm generator MIDI FX** for Ableton Move (Movy / Schwung). It is clocked by Move's transport and emits drum notes on its own: no input needed, no sounds inside. The instrument that follows it in the chain (Drum Rack, TR-8S kit, sampler...) makes the sound.

It is **not random noise**. Each bar is split into four beat circles (T1 = 1/4 ... T4 = 4/4). Every drum pad gets one rhythmic figure per beat (quarter, two eighths, offbeat, syncopation, triplet...) chosen by a per-style rule engine, and hard musical invariants are enforced afterwards (kick on the one, snare/clap backbeat on 2 and 4, ghost notes only on the last 16th of beat 4, secondary percussion only near the end of the bar).

## Controls

**Page 1 (8 knobs):** Density, Variation, Style, Layers, Repeat, Rate, Gate, Position. **Page 2:** Regen, Swap, Decay, Triplet mix, Play, Follow.

| Control | Function |
|---|---|
| Density | real thinning below 50 and filling above 50 (about 16 to 68 hits per bar in French Touch) |
| Variation | 0 = the fixed base groove; higher = other figures appear and every 4th bar gets a tom fill |
| Style | 32 styles, each with its own defaults |
| Layers | 1-16: how many instruments play, added one by one in the style's priority order (kick first) |
| Repeat | Beat Repeat, stepped, 3 positions (Off, 50%, 100%): chance that a bar gets a repeat zone. With Position Live, any step above Off turns the live repeat on |
| Rate | size of the repeated slice: 1/4, 1/8, 1/8T, 1/16, 1/16T |
| Gate | length of the repeat zone: 1/2, 1, 2 or 4 beats |
| Position | where the zone sits in the bar: Start, Mid, End or Random (changes every bar), or **Live**: the moment Repeat goes above 0 it loops what just played, right now, until Repeat goes back to 0 (Gate is ignored) |
| Decay | each repeat is this percent softer than the previous one |
| Regen | trigger icon: new seed = new groove (needs Variation above 0 to differ); the seed shows in the status text |
| Swap | Off/On: same pattern with other sounds of the kit (pads trade places in pairs, kick and sub stay) |
| Play | generator On/Off. Capturing the beat in Movy turns it Off, so the clip does not double it; turn it On to generate again. While Off, pads light as their sound plays and the step buttons show the clip |
| Follow | On: **you write the kick (36) and snare (38)**, in the clip steps or on the pads, and RithmGen generates everything else around them. See below |
| Triplet mix | tresillos on the motion pads (hats, shaker, tambourine) |
| Pad + step LEDs | Pattern view, one distinct colour per instrument. Both pad banks always show every instrument: bright = plays this bar, dim = reference. The 16 steps show the main instrument hitting each step |

## Styles

32 styles on the Style knob. Each brings its own Density, Variation, Triplet and Layers (you can still move them by hand).

| Style | BPM | Character |
|---|---|---|
| French Touch / House | 120 | four on the floor, open hat on every offbeat, clap on 2 and 4, soft 16th hats and shaker, sub pumping the offbeats |
| Industrial / Alt-Rock | 90 | heavy and mechanical: syncopated kick (1, & of 2, 3), cracking snare, flat 8th hats with a 16th burst at the end, sparse metal hits |
| Pop-Rock Alternativo | 100 | kick on 1, the & of 2 and 3; snare 2 and 4; steady accented eighth hats; crash on phrase openings |
| Minimal | 118 | very sparse, lots of space |
| Full / Big Beat | 128 | busy: 16th hats, shaker, toms, triplets |
| Jazz Fusion | 112 | swung ride, foot hat, comping kick, ghost snares |
| Bossa Nova | 120 | rim clave, surdo-like kick, no backbeat |
| Experimental | 100 | odd syncopation, active toms and cowbell |
| Reggaeton | 92 | dembow snare over a four-beat kick, sub on 1 and 3 |
| Dembow Dominicano | 118 | faster and choppier dembow, 16th hats |
| Dancehall | 100 | 3-3-2 kick, clean backbeat, answering rim |
| Reggae One Drop | 75 | kick and rim together on beat 3 only, accented offbeat hats |
| Dub Steppers | 140 | four on the floor, snare on 3, lots of air |
| Nyabinghi (heartbeat drums) | 70 | heartbeat drum with a loose hand drum on top |
| Cumbia | 92 | guacharaca pattern, bell on the beat, offbeat congas |
| Son / Salsa (3-2 clave) | 95 | 3-2 clave on the rim, tumbao kick, conga and bell |
| Bachata | 128 | steady bongo eighths, low bongo on 4, guira |
| Afrobeats | 104 | clave-like rim, syncopated kick, rolling shaker |
| Amapiano | 112 | soft kick, log-drum line on the low tom, constant shaker |
| Organic House | 116 | soft four on the floor, congas and shaker |
| Lo-Fi Hip Hop (swung) | 78 | swung hats on a triplet grid, late lazy kick |
| Trip Hop | 84 | slow broken kick, heavy snare |
| Downtempo / Chillout | 95 | simple soft beat, offbeat hats |
| Ambient Pulse | 80 | one soft kick per bar, a few distant hits |
| Ambient Drift (no beat) | 70 | no beat: scattered quiet hits that keep changing |
| Ambient Tribal | 90 | low hand drums, no snare |
| Minimalist Phasing (3 and 5 over 4) | 110 | interlocking lines of 3 and 5 sixteenths, minimalist-music style |
| Dub Techno | 120 | soft kick, offbeat open hat, echo-like rims |
| Microhouse | 124 | four on the floor with tiny clicks between the beats |
| UK Garage / 2-Step | 132 | 2-step: skipping kick, shuffled hats |
| Indie / Dream Pop (half time) | 130 | snare on 3, ride eighths |
| Motorik / Krautrock | 145 | straight driving beat, eighth-note hats |

Suggested BPM is only displayed; Move's tempo is never changed. The later 24 styles are written as drum grids in [tools/build_presets_v10.py](tools/build_presets_v10.py): edit a grid, run it, then `tools/check.sh`. New styles go at the end of the list, because saved sets remember the style by number. Presets are plain JSON in [data/presets/](data/presets/). Jazz, Bossa and Experimental turn off the backbeat/kick-on-one rules through per-preset `invariants` flags.

## Follow: your kick and snare, RithmGen does the rest

1. Put a kick and a snare in the clip.
2. Turn **Follow** On (page 2) and press Play.
3. The first bar only listens (just your groove). With an empty clip RithmGen stays silent. From bar 2 the kit adapts to it.

- Your kick and snare are never added to, removed or moved, even at full Density.
- The sub 808 plays on your kicks, claps back your main snare hits, the open hat avoids the kick, and toms and percussion move to the gaps.
- The snare is note 38; if you do not use it, whatever you play on 37, 39 or 40 counts as the snare (many kits keep it there).
- Any sound you play yourself is yours: RithmGen stays off that pad.
- Phrases of 1, 2 or 4 bars are recognised. Edits are followed on the next bar in a 1-bar clip. Pressing Play again starts already adapted.
- With no snare, claps keep the style's own backbeat. In a longer phrase, a bar with neither kick nor snare gets only the hat.
- Style, Density, Variation, Layers and Repeat act on the generated part. The 16 steps show your clip.

## Swap (page 2)

Same pattern, other sounds: pads trade places in pairs inside the kit, kick and sub stay. Snare 38 <-> 40, rim 37 <-> clap 39, closed hat 42 <-> shaker 44, low tom 43 <-> hi tom 47, mid tom 45 <-> cowbell 48, open hat 46 <-> ride 51, crash 49 <-> tambourine 50. Pad colours follow.

## Drum map

All 16 sounds sit on notes 36-51, the 16 pads of Move's stock kits, each where most of those kits keep the closest sound: P1 Kick 36, P2 Snare 38, P3 Clap 39, P4 Rim 37, P5 Closed HH 42, P6 Open HH 46, P7 Shaker 44, P8-P10 Toms 43/45/47, P11 Crash 49, P12 Ride 51, P13 Cowbell 48, P14 Woodblock 40, P15 Tambourine 50, P16 Sub 808 41. See [data/figures.json](data/figures.json).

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

Spec, data, presets, the Python reference engine and the C DSP are done. The C port reproduces the Python engine exactly (every style, over the full parameter grid) and passes a host smoke test (`make test`, or `tools/check.sh` for the full check in parallel, about 30 seconds). Not yet tested by ear on a real Move.

## Install

```bash
make arm      # needs aarch64-linux-gnu-gcc; builds build/stage/rithmgen/
scp -r build/stage/rithmgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
```

Restart the Move, then add RithmGen as a MIDI FX on a drum track. It follows Move's transport and plays on MIDI channel 10 (notes 36-51).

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

## Record it with Move

Set the slot's MIDI FX mode to **Schw+Move** (Pre mode): the host then injects everything RithmGen generates into Move's own track, so Move plays it and can record it into a clip with its normal Rec button.
