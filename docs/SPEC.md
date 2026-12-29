# RithmGen: technical specification

How the engine works, for anyone changing it. To use the module, read the [README](../README.md).

`tools/engine.py` is the reference. `src/rithmgen.c` must give identical events for identical inputs; `test/golden.txt` and `tools/check.sh` verify it.

## 1. Signal flow

```
transport position -> new bar -> generate the bar (figures, density, fills, rules)
                                                       \
notes coming in (clip, pads) -> learned by Follow ------> Beat Repeat -> note on/off, tick by tick
```

- MIDI FX, API version 1. Notes go out on channel 10. Incoming MIDI passes through, except the notes a Beat Repeat loop covers.
- The position comes from `get_beat_position()`; a negative value means stopped, and pending notes are released.
- A bar is fixed when it starts, so parameter changes apply from the next one. Beat Repeat and Play act at once.

## 2. Timing and figures

12 ticks per beat, 48 per bar. Binary figures use ticks 0, 3, 6, 9 of the beat; ternary ones use 0, 4, 8. There is no swing stage: `swing_default` in the presets is not read by the engine, and swung styles are written with ternary figures.

The figures are in [data/figures.json](../data/figures.json). A figure is a list of hits on one of the two grids. `rest` has none.

## 3. Sounds

| Pad | Note | Sound | Role |
|---|---|---|---|
| P1 | 36 | Kick | anchor |
| P2 | 38 | Snare | backbeat |
| P3 | 39 | Clap | backbeat |
| P4 | 37 | Rim | accent |
| P5 | 42 | Closed HH | motion |
| P6 | 46 | Open HH | motion |
| P7 | 44 | Shaker | motion |
| P8 | 43 | Low Tom | accent |
| P9 | 45 | Mid Tom | accent |
| P10 | 47 | Hi Tom | accent |
| P11 | 49 | Crash | accent |
| P12 | 51 | Ride | accent |
| P13 | 48 | Cowbell | accent |
| P14 | 40 | Woodblock | accent |
| P15 | 50 | Tambourine | motion |
| P16 | 41 | Sub 808 | anchor |

Roles: `anchor` and `backbeat` hold the bar, `motion` pads take triplets and fill up with Density, `accent` pads are secondary percussion.

Notes stay in 36 to 51 because Move's stock kits have only those 16 pads. Swap exchanges notes through `SWAP_PAIRS`; ticks and velocities do not change.

## 4. Presets

One JSON file per style in `data/presets/`.

| Key | Meaning |
|---|---|
| `rules[pad][T1..T4]` | figure id to weight, for each beat |
| `rules[pad].probability` | optional: chance, decided once per bar, that the pad plays at all |
| `layer_order` | groups of pads; read in order, they give the priority list that Layers cuts |
| `defaults` | Density, Variation, Triplet (percent) and Layers (1 to 16), loaded with the style |
| `invariants` | see section 6; missing keys use the defaults there |
| `accent_velocity` | `beat_downbeat`, `normal` and `ghost` |
| `pad_velocity[pad]` | optional velocity by position: `beat`, `off` (tick 6), `sixteenth` |
| `suggested_bpm` | shown only |

The order of the styles is the `params_spec.style.values` list in `module.json`. Saved sets store the index, so add new styles at the end.

## 5. Generating a bar

`generate_bar()` runs these steps in order:

1. **Layers.** Keep the first N pads of the priority list.
2. **Figures.** For each pad and beat, take the heaviest figure with probability `1 - variation`. Otherwise draw one, weighted by `sqrt(w) * ((1 - density) * (1 - fill) + density * fill + 0.1)`, where `fill` is the share of slots the figure hits.
3. **Triplets.** On motion pads, replace the figure by `triplet` or `triplet_skip` with probability `triplet`.
4. **Follow**, first part (section 7).
5. **Density.** Below 0.5, drop hits, weak positions first; kick and sub on the beat and snare and clap on 2 and 4 are protected. Above 0.5, add sixteenths on motion pads, offbeat kicks, late snare ghosts and toms in the last beat.
6. **Phrase.** With Variation above 0, bar 4 of every 4 can get a tom fill and bar 1 a crash.
7. **Rules** (section 6), then the second part of Follow.
8. **Hats.** The closed hat never shares a tick with the open hat.
9. **Velocity.**

Random numbers come from splitmix64 seeded with FNV-1a of a text key such as `seed:bar:pad:beat`, so a result depends only on its inputs. Regen adds one to the seed. The C build uses `-ffp-contract=off` to keep the arithmetic equal to Python's.

## 6. Rules per style

| Flag | Default | Effect |
|---|---|---|
| `kick_downbeat` | true | a kick (or the sub if there is no kick) on tick 0 |
| `backbeat` | true | snare on ticks 12 and 36, plus an optional ghost on 45; clap on 12, 36 and 45 only |
| `accent_early` | false | when false, accent pads play only from tick 24, except the crash on tick 0 |
| `max_kick` | 6 | most kicks in a bar; stronger positions are kept |

Rules win over weights: a figure that breaks one loses those hits.

## 7. Follow

**Learning.** Each incoming note is snapped to the nearest sixteenth or triplet and stored by bar: the kick (36), the snare (38), the alternative snare pads (37, 39, 40) and the set of notes used. The alternative pads count as the snare only if the phrase has no note 38.

**Prediction.** Before each bar, the phrase length (1, 2 or 4) is the one that best explains the last four bars, shortest on a tie. The bar that many bars back is what the user is expected to play. On Stop the phrase is laid out before bar 0, so the next Play starts adapted; it is forgotten as soon as a bar differs.

**Adapting.**

- Kick, snare and every pad the user plays are not generated.
- The sub takes the user's kicks. The clap takes the snare hits on the beat, or all of them if none is on a beat. Density can only thin them.
- The open hat moves off the kick; rim, toms, cowbell and woodblock move off kick and snare, to a free slot of the same beat, or drop out.
- A bar with neither kick nor snare inside a longer phrase gets eighth-note closed hats.
- Nothing plays from Play until the first kick or snare, or while the phrase has none.

## 8. Beat Repeat

`src/beat_repeat.h`, in C only and with no reference in Python, because it works in real time on any note, not on a generated bar. It knows nothing about the host, MIDI or the screen. Its clock runs at 96 ticks per beat: 1/64 is 6 ticks, and the engine's 12 per beat could not place it.

- **Trigger.** Once per Interval (192, 384, 768 or 1536 ticks), on the beat Offset names in its last bar. In the half-bar Interval beats 3 and 4 fold onto 1 and 2. A repeat always ends inside its cycle, so a two-beat one on beat 4 starts on beat 3.
- **Capture.** The first pass is the groove itself, one Grid long. Everything played up to a 1/4 after the trigger is kept, also what the loop covers, so a pass longer than the first has its notes.
- **Loop.** The slice repeats at its own velocity until one beat after the trigger, or two with Grid 1/4. The notes it takes are covered meanwhile; a covered note-on takes its note-off with it.
- **Selection.** Read at the start of each looping pass from the held pads. None held at any pass means every sound.
- **Empty slice.** A held pad with no hit in it repeats on the first tick of each pass, at the velocity it last had. With no selection, the last tick that sounded in the previous two beats stands in.
- **Variation.** Each pass leaves the Grid with probability Variation / 10: to the next length either side up to 5, up to two lengths away and through triplets from 6. No pass is longer than half the repeat. The draw is seeded with the seed and the number of the cycle.
- **Off** ends the loop on the same tick. Notes already sounding keep their normal note-off.

## 9. Host integration

- **Capture (Movy).** Each generated message is reported with `midi_send_internal()`. When Movy writes the take it sets `captured` to `bar` or `now`, and Play and Interval turn Off at the next bar or at once. Beat Repeat notes are reported only while Play is On; with it Off, what sounds is already in the clip. On hosts that offer `midi_inject_to_move` (plain Schwung) nothing is reported, because the note would sound twice.
- **LEDs.** `pad_leds` is 32 palette indices and `step_leds` 16, both in hex. An empty `step_leds` hands the steps back to Movy; that happens with Play Off or Follow On. `pad_layout: drums` needs the 32 levels `v01` to `v32` in `module.json`.
- **Held pads (Movy).** A pad's note and the clip's arrive as the same three bytes. `held_pads_param` in `module.json` asks Movy to write the notes of the pads held to `held_pads` (`36,42`, or `-`). Without it nothing counts as held.
- **State.** Saved as JSON with every parameter and the seed. A state from before 0.13 has `repeat` and no `interval`: it loads with Interval Off.

## 10. Tests

- `tools/check.sh`: C against Python over the full grid for every style, the Python rules, Beat Repeat on its own (`test/beat_repeat_test.c`), and a host test of the built module (clock, stop, Capture, Follow, Beat Repeat, LEDs). Also fails if a note leaves 36 to 51.
- `test/snapshot_legacy.json` pins the output of the first styles. Regenerate it only when a change of sound is intended.
