# RithmGen

A drum pattern generator **MIDI FX** for Movy on the Ableton Move. Press Play and it writes a groove in one of 45 styles, or give it your own kick and snare and it builds the rest of the kit around them.

It makes notes, not sound: put a drum kit after it on the track. The patterns are not random hits. Each sound picks a rhythmic figure for each beat from rules written for the style.

**Illustrated page: https://rogerbacardit.github.io/movy-rithmgen/** How the engine works: [docs/SPEC.md](docs/SPEC.md).

<img src="docs/img/device.png" alt="RithmGen running on the Ableton Move">

| Page 1 | Page 2 |
|---|---|
| <img src="docs/img/page1.png" width="380"> | <img src="docs/img/page2.png" width="380"> |

## Quick start

1. Load a drum kit on a Movy track and choose RithmGen as its MIDI FX.
2. Press Play. The beat starts on its own.
3. Choose a **Style**, then turn **Layers** (how many sounds) and **Density** (how many hits).
4. After at least one full bar, press **Capture**. The last 1, 2 or 4 bars go into the clip and RithmGen turns itself off, so nothing sounds twice. Turn **Play** On (page 2) to generate again.

## Follow: your kick and snare

1. Write a kick and a snare in the clip, with the steps or the pads.
2. Turn **Follow** On (page 2) and press Play.
3. The first bar is only yours. The rest of the kit joins on the second. If you stop and press Play again, it joins from your first hit.

- Your kick and snare are never added to, moved or removed, even at full Density.
- The sub 808 plays with your kick, the clap backs your main snare hits, the open hat stays off the kick, and toms and percussion move to the gaps.
- The snare is note 38. If you do not use it, what you play on 37, 39 or 40 counts as the snare, because some kits keep it there.
- Any other sound you play is yours too: RithmGen stays off that pad.
- An empty clip stays silent. If you jump to one without stopping, the previous groove can last one more bar.
- Clips of 1, 2 or 4 bars are recognised. In a 1-bar clip an edit is followed on the next bar; in longer clips, when that bar comes round again.
- With a kick but no snare, no snare is added.
- The 16 steps show your clip. Style, Density, Variation and Layers act only on what RithmGen adds. Beat Repeat takes your notes too.

## Beat Repeat

1. Set **Interval** to 1 Bar. On the last beat of each bar, the first 1/16 of that beat plays and then loops until the bar ends.
2. Move **Offset** to change the beat it falls on and **Grid** to change how fast it rolls.
3. **Hold one or more pads** and only those sounds repeat. The rest of the beat goes on.

- It repeats what RithmGen generates and what the clip plays, so it also works after a Capture.
- Each repeat lasts one beat, or two with Grid on 1/4. It never runs into the next bar: with 1/4, Offset 4 starts on beat 3.
- Pads count from the moment the loop starts. Hold another one and it joins on the next pass; let go and the repeat still finishes.
- A held pad always rolls, even if it had no hit in the slice.
- Turning Interval Off stops it at once. The last hit rings out and the beat is back in its place.

## Controls

### Page 1

| Knob | Name | What it does |
|---|---|---|
| DENS | Density | Below 50 removes hits, weakest first; above 50 adds them |
| VAR | Variation | 0 repeats the same bar. Higher brings other figures, tom fills every fourth bar and crashes |
| STYL | Style | 45 styles. Each brings its own Density, Variation, Triplet and Layers, which you can then move |
| LAYR | Layers | 1 to 16: how many sounds play, added in the style's order |
| INTV | Interval | Beat Repeat: how often it fires. **Off**, or every 1/2, 1, 2 or 4 bars |
| OFFS | Offset | The beat it falls on, 1 to 4, in the last bar of the Interval. 4 is always right at the end. With Interval on 1/2, 1 is the same as 3 and 2 the same as 4 |
| GRID | Grid | Length of the slice that is captured and looped: 1/4, 1/8, 1/16, 1/32, 1/64 |
| GVAR | Grid variation | 0 keeps to the Grid. Up to 10, each pass is more likely to take another length; from 6, triplets too |

### Page 2

| Control | Name | What it does |
|---|---|---|
| NEW | Regen | A new groove in the same style. Needs Variation above 0 |
| SWAP | Swap | Same pattern, other sounds of the kit. Kick and sub stay |
| TRIP | Triplet mix | Triplets on hats, shaker and tambourine |
| PLAY | Play | Generator on or off. Capture turns it Off, and Interval with it |
| FLLW | Follow | Build the kit around your kick and snare |
| USB | USB Out | Off, or 1 to 16: copy every note of the track to your computer over USB-C on that MIDI channel. In Ableton Live it arrives at `Ableton Move (Standalone Port)` |

Changes are heard from the next bar, except Play and Beat Repeat, which act at once.

## Styles

45 styles on the Style knob. Each brings its own Density, Variation, Triplet and Layers (you can still move them by hand).

| Style | BPM | Character |
|---|---|---|
| French Touch / House | 120 | four on the floor, open hat on every offbeat, clap on 2 and 4, soft 16th hats and shaker, sub pumping the offbeats |
| Industrial / Alt-Rock | 90 | heavy and mechanical: syncopated kick (1, & of 2, 3), cracking snare, flat 8th hats with a 16th burst at the end, sparse metal hits |
| Alternative Pop-Rock | 100 | kick on 1, the & of 2 and 3; snare 2 and 4; steady accented eighth hats; crash on phrase openings |
| Minimal | 118 | very sparse, lots of space |
| Full / Big Beat | 128 | busy: 16th hats, shaker, toms, triplets |
| Jazz Fusion | 112 | swung ride, foot hat, comping kick, ghost snares |
| Bossa Nova | 120 | rim clave, surdo-like kick, no backbeat |
| Experimental | 100 | odd syncopation, active toms and cowbell |
| Reggaeton | 92 | dembow snare over a four-beat kick, sub on 1 and 3 |
| Dominican Dembow | 118 | faster and choppier dembow, 16th hats |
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
| Tangos flamencos | 88 | palmas on 2, 3 and 4 with the one left empty, cajón underneath, offbeat rim |
| Rumba flamenca | 112 | 3-3-2 cajón, palmas on and off the beat, a strummed 16th shaker |
| Bulería | 75 | twelve counts in one bar of triplets, palmas on 12, 3, 6, 8 and 10 |
| Soleá / Alegrías | 50 | twelve counts, palmas on 3, 6, 8, 10 and 12, lots of air |
| Seguiriya | 55 | twelve counts as short-short-long-long-short, low and dark |
| Tanguillos | 108 | triplet feel, palmas in three over a kick in two |
| Flamenco Pop (808 and palmas) | 100 | tangos palmas over a syncopated 808 and a half-time snare |
| Flamenco Trap (bulería and 808) | 70 | bulería palmas over a half-time 808, triplet hats |
| Salsa (2-3 clave) | 96 | 2-3 clave, timbale shell pattern, conga and bass tumbao, bell |
| Merengue | 140 | four on the floor, güira, tambora rolling into every one |
| Cha-cha-chá | 122 | bell on the beat, güiro, conga slap on 2 and two open tones on 4 |
| Rumba guaguancó | 100 | 3-2 rumba clave, palitos, low tumba and a talking quinto |
| Samba | 102 | low surdo on 2 and 4, tamborim pattern, rolling 16ths |

In the twelve-count flamenco styles (Bulería, Soleá / Alegrías, Seguiriya, Flamenco Trap) **one bar of the Move is the whole cycle**, three counts to each beat, so their tempo reads slow.

The tempo is a suggestion shown on screen; RithmGen never changes the Move's.

## Pads

All 16 sounds sit on notes 36 to 51, the 16 pads of the Move's stock kits, each where most of those kits keep something similar. Your kit may hold another sound on a pad.

| | | | |
|---|---|---|---|
| 48 Cowbell | 49 Crash | 50 Tambourine | 51 Ride |
| 44 Shaker | 45 Mid tom | 46 Open hat | 47 High tom |
| 40 Woodblock | 41 Sub 808 | 42 Closed hat | 43 Low tom |
| 36 Kick | 37 Rim | 38 Snare | 39 Clap |

Each sound has its own color. A bright pad plays in this bar and a dim one is resting. The 16 steps show the pattern, colored by the main sound on each step. With Play Off or Follow On, the steps show your clip and pads light as they sound.

**Swap** trades these pairs: 38 and 40, 37 and 39, 42 and 44, 43 and 47, 45 and 48, 46 and 51, 49 and 50.

## Install

With the Move on the same network and SSH access set up, run this on your computer. It also updates an older version:

```bash
curl -L https://github.com/rogerbacardit/movy-rithmgen/releases/latest/download/rithmgen-module.tar.gz | \
  ssh ableton@move.local 'cd /data/UserData/schwung/modules/midi_fx && rm -rf rithmgen && tar -xzf -'
```

Then power the Move fully off and on.

To build it yourself you need `aarch64-linux-gnu-gcc`: `make arm` leaves the module in `build/stage/rithmgen/`.

**Capture** needs a Movy build that records notes generated by a MIDI FX. Movy's Rec does not record them.

## If something is wrong

| What happens | Why |
|---|---|
| No sound at all | Play is Off (Capture turns it off), or Follow is On and the clip has no kick or snare |
| A new clip already plays a beat | RithmGen is generating it live. Turn Play Off, or Follow On |
| Everything sounds doubled | The clip already holds the captured beat and Play is On |
| Regen changes nothing | Variation is 0 |
| Beat Repeat does nothing | Interval is Off (Capture turns it off), or its turn has not come yet: with 4 Bars it fires once every four |
| Holding a pad repeats the whole kit | Your Movy build does not tell modules which pads are held |
| Capture finds nothing | It needs at least one full bar |
| An update is not heard | Power the Move fully off and on |

## Development

`tools/engine.py` is the reference engine; `src/rithmgen.c` reproduces it note for note, checked against golden files.

```bash
tools/check.sh              # every check, in parallel (about 30 s)
python3 tools/gen_docs.py   # rebuild docs/index.html from the engine and this README
```

The last 37 styles are written as drum grids in [tools/build_presets_v10.py](tools/build_presets_v10.py): edit a grid, run it, then `tools/check.sh`. Add new styles at the end of the list, because saved sets remember a style by its number.

## License

[MIT](LICENSE). The headers in `include/host/` come from [Schwung](https://github.com/charlesvestal/schwung), also [MIT](include/host/LICENSE).
