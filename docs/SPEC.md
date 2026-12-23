# RithmGen - Technical Specification

RithmGen is a MIDI FX module for Ableton Move (Movy / Schwung runtime, written in C). It is a rhythm **generator**: it is clocked by Move's transport, emits MIDI notes by itself, and needs no MIDI input. It contains no instruments and no sampler; sound comes from whatever module sits after it in the chain. There is no step editing and no instrument selection.

The generator is a **rule engine, not random noise**. Every bar is built from musically defined figures, constrained by per-pad rules, per-style weights and hard invariants.

Status: specification. The module version is 0.1.0 (`module.json`). See section 12 for what exists in the repository today.

---

## 1. Concept and signal flow

```
Move clock (tempo, transport)
   -> bar of 4 beats: T1 (1/4), T2 (2/4), T3 (3/4), T4 (4/4)
   -> for each pad (P1..P16) and each beat:
        pick a figure (base figure or variation) from the style rule table
        (weights scaled by density, variation, triplet mix, fill)
   -> apply invariants (kick/snare/clap placement, accent rules, HH exclusion, hit caps)
   -> apply layer gating (layers 1..4 enable pad groups)
   -> assign velocities (downbeat accent, normal, ghost)
   -> emit MIDI note on/off on the pad's note number (channel per Movy channel settings)
```

Generation is deterministic for a given seed: `seed : bar : pad : beat` feeds the RNG used for weighted choices. "Regen" changes the seed; the rest of the parameters stay the same.

---

## 2. Timing grid

- 12 ticks per beat, 48 ticks per bar (4/4).
- Binary figures place their 4 slots at ticks **0, 3, 6, 9** of the beat (sixteenths).
- Ternary figures (triplets) place their 3 slots at ticks **0, 4, 8** of the beat.
- Swing (per preset `swing_default`, 0.08 for French Touch, 0.0 for Industrial) delays off-beat sixteenths. Triplet mix (param `triplet`) decides how often a motion pad uses a ternary figure instead of a binary one.

Tick positions per beat:

| Beat | Bar ticks | Binary slot ticks | Ternary slot ticks |
|------|-----------|-------------------|--------------------|
| T1 (1/4) | 0-11  | 0, 3, 6, 9   | 0, 4, 8 |
| T2 (2/4) | 12-23 | 12, 15, 18, 21 | 12, 16, 20 |
| T3 (3/4) | 24-35 | 24, 27, 30, 33 | 24, 28, 32 |
| T4 (4/4) | 36-47 | 36, 39, 42, 45 | 36, 40, 44 |

---

## 3. Figure catalog

Source: `data/figures.json`. `hits` is the slot pattern (1 = hit). Ticks are relative to the beat.

| id | Name (as in json) | Grid | Hits | Beat ticks |
|----|-------------------|------|------|-----------|
| `quarter` | Negra | binary | 1000 | 0 |
| `two_eighths` | Dos corcheas | binary | 1010 | 0, 6 |
| `offbeat` | Contratiempo | binary | 0010 | 6 |
| `four_sixteen` | 4 semicorcheas | binary | 1111 | 0, 3, 6, 9 |
| `eighth_2semi` | Corchea + 2 semi | binary | 1011 | 0, 6, 9 |
| `2semi_eighth` | 2 semi + corchea | binary | 1110 | 0, 3, 6 |
| `syncopa` | Sincopa | binary | 1101 | 0, 3, 9 |
| `dotted_semi` | Puntillo + semi | binary | 1001 | 0, 9 |
| `rest_3semi` | Silencio + 3 semi | binary | 0111 | 3, 6, 9 |
| `rest` | Silencio | binary | 0000 | - |
| `triplet` | Tresillo | ternary | 111 | 0, 4, 8 |
| `triplet_skip` | Tresillo saltado | ternary | 101 | 0, 8 |

Config: `ticks_per_beat` 12, `binary_slots` [0, 3, 6, 9], `ternary_slots` [0, 4, 8].

---

## 4. Pad map

Source: `data/figures.json`. Roles: **anchor** (fixes the bar), **backbeat** (2 and 4), **motion** (continuous movement), **accent** (only at tension points).

| Pad | MIDI note | Sound | Role |
|-----|-----------|-------|------|
| P1 | 36 (C1) | Kick | anchor |
| P2 | 38 (D1) | Snare | backbeat |
| P3 | 39 (D#1) | Clap | backbeat |
| P4 | 37 (C#1) | Rim | accent |
| P5 | 42 (F#1) | Closed HH | motion |
| P6 | 46 (A#1) | Open HH | motion |
| P7 | 70 | Shaker | motion |
| P8 | 41 | Low Tom | accent |
| P9 | 45 | Mid Tom | accent |
| P10 | 48 | Hi Tom | accent |
| P11 | 49 | Crash | accent |
| P12 | 51 | Ride | accent |
| P13 | 56 (G#1) | Cowbell | accent, 36% probability |
| P14 | 76 | Woodblock | accent |
| P15 | 54 | Tambourine | motion |
| P16 | 35 (B0) | Sub 808 | anchor |

---

## 5. Rule engine

### 5.1 Rule table

Each preset (`data/presets/*.json`) has `rules[pad][beat]`: a map from figure id to weight. Weights in one pad-beat sum to **10** in both presets (for example `"T2": {"quarter": 8, "rest": 2}`). A figure is picked by weighted choice, so `10` means "always", `0` means "never", and intermediate values give a probability of weight/10.

A pad entry can also contain `probability`: a gate evaluated once per beat before picking the figure (used by Cowbell, P13, at `0.36`).

### 5.1b Preset schema keys

Every preset also carries:

```
"defaults":   {"density": 50, "variation": 30, "triplet": 0, "layers": 4},
"invariants": {"kick_downbeat": true, "backbeat": true, "accent_early": false, "max_kick": 6}
```

- `defaults` (integers, percent; `layers` 1..4) are applied to K1/K2/K3 and layers when the style is selected.
- `invariants` are the per-style flags described in section 6. A missing key falls back to the value above.
- All 16 pads must have a T1..T4 rule row in every preset (use `{"rest": 10}` for silent pads).

### 5.2 Density and variation

Base weights come from the preset. Density adjusts each weight with:

```
w' = w * ((1 - density) * (1 - fill) + density * fill + 0.1)
```

- `density` (0..1, Move encoder K1) pushes weights toward dense figures or sparse ones.
- `fill` (0..1) is the fill amount used for pre-remate and end-of-bar fills. **Its source is not yet defined** in `module.json` (see section 13).
- The `+ 0.1` term keeps a minimum weight so no figure is ever fully removed by the formula alone.

`variation` (0..1, K2) controls how often a beat uses a variation instead of the base figure. A variation is a figure different from the preset's dominant figure for that pad and beat, chosen from the same rule row.

`triplet` (0..1, K3) is the probability that a motion pad (P5, P6, P7, P15) swaps a binary figure for a ternary one (`triplet`, `triplet_skip`) on that beat.

### 5.3 Velocity

Per preset `accent_velocity`:

| Preset | Downbeat (tick 0 of each beat) | Normal | Ghost |
|--------|--------------------------------|--------|-------|
| French Touch | 115 | 90 | 55 |
| Industrial | 120 | 95 | 50 |

Motion pads put their highest velocity on the first step (tick 0) of each beat; the rest of the figure uses "normal" velocity. Ghost velocity applies only to the ghost positions allowed in section 6.

---

## 5.4 Density, Variation and phrase fills (v0.4)

- **Variation** flattens the figure weights (sqrt of each weight) so alternatives really appear; 0 keeps the groove fixed for any seed.
- **Density** is a real thinning/filling stage after the figures are chosen: below 50 it drops weak hits (beat-strength weighted, up to 97%), keeping kick on the beat and the snare/clap backbeat; above 50 it adds hats/shaker 16ths, off-beat kicks, a snare ghost at tick 45 and T4 tom hits. Measured on French Touch: 22.7 hits/bar at 0, 33 at 50, 56 at 100.
- **Phrase fills:** every 4th bar (bar_index % 4 == 3) can add a tom fill on ticks 30, 33, 39, 42, 45; every 1st bar can open with a crash. Probability = Variation. The seed (Regen) decides which bars get them.

## 6. Musical hierarchy and hard invariants

These are the constraints the engine must enforce after picking figures. Status column: whether the current preset data already satisfies the rule (see section 13 for conflicts).

| # | Invariant | Status |
|---|-----------|--------|
| I1 | Kick (P1) always has a hit at tick 0 of T1 and T3 (anchor beats). | Met by French Touch; **not met by Industrial** on T2/T4 (see 13.1). |
| I2 | Snare (P2) always has a hit at tick 12 and tick 36 (T2 and T4). | Met by both presets as the base figure. |
| I3 | Snare ghost notes only at tick 45 (last sixteenth of T4), velocity "ghost". | **Violated** by `syncopa` and `2semi_eighth` on P2 T4 (13.3). |
| I4 | Clap (P3) only on tick 12 and tick 36, plus ghost at tick 45. | Met. |
| I5 | Accent pads (P4, P8-P14) only on T3 and T4, except Crash (P11) on tick 0 of T1. | **Violated** by Industrial P4 T1 (13.2). |
| I6 | At most 6 kick hits per bar. | Not checkable from weights alone; enforce at runtime. |
| I7 | Closed HH (P5) never coincides with Open HH (P6) on the same tick. | Enforce at runtime (P5 and P6 both have offbeat weights). |
| I8 | Every beat's tick 0 gets the downbeat velocity accent. | Enforced at velocity stage. |

Ghost-note rule in plain words: the backbeat stays clear. Snare and clap do not add extra hits between the backbeats, except the one ghost at the last sixteenth of T4.

### 6.1 Per-style invariant flags

The engine applies the invariants through the preset's `invariants` flags (French Touch and Industrial use the defaults, so their output is unchanged):

| Flag | true | false |
|------|------|-------|
| `kick_downbeat` | P1 (else P16) forced at tick 0 (I1). | Kick is not forced. |
| `backbeat` | P2 forced at ticks 12 and 36 and restricted to {12, 36, 45}; P3 restricted as in I4 (I2-I4). | P2 and P3 keep whatever their figures generate. |
| `accent_early` | Accent pads (P4, P8-P14) may play in T1/T2. | Accent pads only from tick 24, except Crash at tick 0 (I5). |
| `max_kick` | Cap on P1 hits per bar (I6); tick 0 is kept if `kick_downbeat`. | n/a (integer) |

I7 (closed HH never on the same tick as open HH) always applies. Pads with a `probability` gate are skipped for the whole bar when the gate fails, so they are the only part of a bar that changes with the seed when variation is 0.

---

## 7. Layers (v0.5: 1-16 instruments, one by one in the style's priority order; the four groups only define the order)

### 7.0 Original group description (complexity 1-4)

Parameter `layers` (1..4, default 4) enables the first N groups of the preset's `layer_order`. Groups are cumulative: layer 2 enables groups 1 and 2, and so on. Pads in disabled groups emit nothing.

French Touch `layer_order`:

| Layer | Pads |
|-------|------|
| 1 | P1 Kick, P16 Sub 808 |
| 2 | P2 Snare, P3 Clap |
| 3 | P5 Closed HH, P6 Open HH, P7 Shaker |
| 4 | P4 Rim, P15 Tambourine, P8, P9, P10, P11, P12, P13, P14 |

Industrial `layer_order`:

| Layer | Pads |
|-------|------|
| 1 | P1 Kick, P16 Sub 808 |
| 2 | P2 Snare, P3 Clap |
| 3 | P4 Rim, P8, P9, P10, P11 |
| 4 | P5, P6, P7, P12, P13, P14, P15 |

New presets `layer_order` (layer 1 / 2 / 3 / 4):

| Preset | Layer 1 | Layer 2 | Layer 3 | Layer 4 |
|--------|---------|---------|---------|---------|
| pop_rock_alt | P1 P16 | P2 P3 | P5 P6 P7 | P4 P15 P8-P14 |
| minimal | P1 P16 | P3 | P5 | P4 P7 |
| full_bigbeat | P1 P16 | P2 P3 | P5 P6 P7 P15 | P4 P8-P14 |
| jazz_fusion | P12 P5 | P1 P16 | P2 P4 | P8 P9 P10 P11 P13 P14 P3 P6 P7 P15 |
| bossa_nova | P1 P4 P5 | P16 P7 | P13 P14 P15 P12 | P2 P3 P6 P8-P11 |
| experimental | P1 P16 | P5 P6 P2 | P8 P9 P10 P13 P14 | P3 P4 P7 P11 P12 P15 |

Note: the groups are cumulative, so Industrial layer 3 brings the tom and crash group in before the hi-hats and shaker.

---

## 8. Presets

Suggested BPM is only shown on screen. The module does **not** change Move's tempo.

### 8.1 French Touch / House (TR-909 Detroit style)

- Suggested tempo: 120 BPM. Kit intent: TR-8S 909 (`kit` field). Swing 0.08.
- Character: four-on-the-floor kick on T1-T4 (weights 10 on T1, 8 on T2 and T4, plus dotted snare variations), backbeat snare and clap on T2 and T4, hi-hats in offbeat and sixteenth patterns on every beat, sub 808 on T1 and T3 offbeats, shaker in sixteenths. Accents on T4 only (rim, toms, woodblock sparse).
- Layer order: see section 7.

### 8.2 Industrial / Alt-Rock (FM, NIN style, TR-8S)

- Suggested tempo: 90 BPM. Kit intent: TR-8S FM (`kit` field). Swing 0.0.
- Character: heavier, more syncopated kick (syncopa on T3, offbeat fills on T2 and T4), snare on T2 and T4 with 2-semi and syncopa variations on T4, straight eighths and sixteenths on closed hats, open hat only on the offbeats of T4, tom and crash accents on T4 only, cowbell at 36%.
- Layer order: see section 7.

### 8.3 New styles

| id | Name | BPM | Swing | defaults (dens/var/trip/layers) | Invariants (kick/backbeat/early/max) |
|----|------|-----|-------|------|------|
| pop_rock_alt | Pop-Rock Alternativo | 100 | 0.0 | 55/35/0/3 | T/T/F/6 |
| minimal | Minimal | 118 | 0.0 | 25/20/0/2 | T/T/F/6 |
| full_bigbeat | Full / Big Beat | 128 | 0.0 | 80/50/15/4 | T/T/F/6 |
| jazz_fusion | Jazz Fusion | 112 | 0.2 | 45/55/60/3 | F/F/T/5 |
| bossa_nova | Bossa Nova | 120 | 0.0 | 45/25/0/3 | T/F/T/5 |
| experimental | Experimental | 100 | 0.0 | 60/75/30/4 | F/F/T/6 |

- **pop_rock_alt**: kick on 1 and 3 with syncopated pushes on T3/T4, snare backbeat plus ghost at tick 45, straight-eighth closed hats with occasional sixteenths, open hat offbeat on T4, crash on 1 (low), tom fills on T4.
- **minimal**: very sparse. Kick (+sub), clap on 2 and 4 only, one soft offbeat closed hat, a single rim/shaker accent. Lower velocities (100/72/45).
- **full_bigbeat**: four-on-the-floor kick, snare+clap backbeat, sixteenth closed hats with open-hat offbeats, shaker, tambourine, tom fills on T4, crash on 1, occasional ride, cowbell at 36%.
- **jazz_fusion**: swung. Ride (P12) carries time with `quarter`/`triplet_skip`/`triplet` (ding, ding-a, ding), foot hat (P5) on 2 and 4, sparse syncopated kick comping, ghost-snare comping, occasional toms. Note: `triplet` (K3) only touches motion pads (P5, P6, P7, P15), so at 60% it also adds triplet hits to the foot hat.
- **bossa_nova**: no backbeat. Rim plays the clave-like line (`1 . . a | . . & . | 3 . . . | . . & .`: T1 dotted_semi, T2 offbeat, T3 quarter, T4 offbeat), kick plays the surdo (quarter on T1/T3, offbeat on T2/T4), straight-eighth hats, shaker sixteenths, light cowbell (30%) and woodblock.
- **experimental**: odd syncopation (rest_3semi, 2semi_eighth, dotted_semi, syncopa, triplets), active toms, cowbell at 60%, ride, tambourine, irregular hats, nothing forced.

### 8.4 Swap

`generate_bar(..., swap=False)`. With `swap=True` every event's `note` moves to the second pad bank: `note + SWAP_OFFSET` (`SWAP_OFFSET = 16`) for all pads except P1 and P16 (kick and sub never swap). Ticks, pads, velocities and RNG usage are unchanged, so Swap changes the sound but never the pattern. Intended as a Move parameter that lets the snare (and every other pad) be played from another pad while the kick stays put.

---

## 9. Move hardware mapping

### 9.1 Encoders

Four physical encoders K1-K4 (per the design brief):

| Encoder | Parameter | Range | Notes |
|---------|-----------|-------|-------|
| K1 | Density | 0..1 (default 0.5) | Section 5.2 |
| K2 | Variation | 0..1 (default 0.3) | Section 5.2 |
| K3 | Triplet mix | 0..1 (default 0.0) | Probability of ternary figures on motion pads |
| K4 | Style | french_touch / industrial | Switches preset |

`module.json` also lists `layers` (1..4, default 4) and `regen` (trigger, new seed) among the root knobs. They are not assigned to the four encoders here; they go on a second page / parameter view (section 13.4).

### 9.2 Pads

Pads are not intercepted by RithmGen. They play and record normally through Move, so the generated notes can be played over, recorded or overdubbed like any other MIDI source. Regen is a parameter trigger, not a pad.

### 9.3 Step LEDs (read-only display)

The 16 step buttons show the generated bar of the **anchor pad group** as a read-only display. They do not edit anything. The 16 steps are split into 4 blocks of 4, one per beat:

- Steps 1-4 = T1 (1/4), steps 5-8 = T2 (2/4), steps 9-12 = T3 (3/4), steps 13-16 = T4 (4/4).
- A step lights when a binary slot of that beat has a hit (ticks 0, 3, 6, 9 map to the block's steps 1-4).
- On triplet beats only 3 steps are used (ticks 0, 4, 8 map to steps 1, 2, 3); step 4 of that block stays dark. This is a display approximation: the step grid cannot show exact triplet timing.

---

## 10. Quick reference: circles to step buttons

| Circle (beat) | Steps (binary) | Ticks | Triplet variant (steps) |
|---------------|----------------|-------|--------------------------|
| T1 = 1/4 | 1, 2, 3, 4 | 0, 3, 6, 9 | 1, 2, 3 (4 dark) |
| T2 = 2/4 | 5, 6, 7, 8 | 12, 15, 18, 21 | 5, 6, 7 (8 dark) |
| T3 = 3/4 | 9, 10, 11, 12 | 24, 27, 30, 33 | 9, 10, 11 (12 dark) |
| T4 = 4/4 | 13, 14, 15, 16 | 36, 39, 42, 45 | 13, 14, 15 (16 dark) |

Backbeat check: snare on T2 and T4 lights step 5 and step 13 (tick 12 and tick 36). Ghost on tick 45 lights step 16.

---

## 11. Rules of thumb: what to combine in T1-T4

1. Keep the bar anchored: kick and sub 808 on T1 always. Add T3 syncopa for lift, not a second kick on every beat.
2. Snare and clap on T2 and T4 only. Use one of them as a sparse ghost at tick 45 of T4, not both.
3. Hi-hats carry the motion: closed hat in eighths or sixteenths on every beat, open hat only on offbeats (tick 6) of T2 or T4, never on the same tick as closed hat.
4. Shaker in sixteenths is the safe filler for every beat; it adds groove without touching the backbeat.
5. Keep T1 quiet apart from kick and sub. Put fills and accents on T3 and T4.
6. Use a triplet figure on at most one motion pad per bar; if the triplet mix is high, pick one pad (usually hats or shaker) and keep the others binary.
7. Pair `rest` with a dense figure on the same pad in the next beat to create a breath, not two dense beats in a row on the kick.
8. Toms and crash: only T4 (fill into the next bar). Crash on tick 0 of T1 at the start of a section only.
9. Cowbell at 36% belongs on T3 or T4; it works best as a single accent per bar.
10. Use `layers` to add density by groups, not by pads: enabling a whole group keeps the mix balanced.

---

## 12. Roadmap and repository status

1. DONE: Python reference engine (`tools/engine.py`) with unit tests (`test/test_engine.py`): data validation, determinism, hard invariants over 200 seeds x both presets x all layer/density/variation/triplet settings.
2. DONE: C DSP port (`src/`, `dsp.so`, `api_version` 1) implementing the same rule engine on the Move clock. The Python engine is the reference: the C port must produce identical events for the same seed.
3. NEXT: listening tests on the Move and UI polish: 4 encoders on page 1 (Density, Variation, Triplet mix, Style); Layers and Regen on page 2; step LEDs read-only.

---

## 13. Design decisions (resolved)

1. **Invariants win over weights.** Preset weights are *preferences*; the hard invariants of section 6 are enforced after generation. Example: if a weighted figure puts an extra snare hit at tick 39 or 42, the engine removes it (snare only plays ticks 12, 36 and the ghost at 45). Kick always plays tick 0 even if a beat's figure is `offbeat` or `rest`.
2. **Accent pads in T1/T2.** Hits of accent-role pads in T1/T2 (e.g. Industrial Rim T1 `offbeat`) are removed by the engine; only the crash at tick 0 is allowed. Preset weights there are inert and may be cleaned up later.
3. **`fill`** is defined per figure: `hits_in_figure / len(hits)` (4 slots binary, 3 slots ternary). It is not a module parameter.
4. **Probability** (e.g. Cowbell 0.36) is evaluated **per bar**: the pad plays in a bar or stays silent for the whole bar, using the seeded RNG.
5. **Page 2 parameters.** Layers and Regen live on a second encoder page (exact layout to be fixed during the UI port).
6. **Triplet LED display** is an approximation: 3 of the 4 steps of a beat are lit on a ternary beat, the 4th stays dark.
