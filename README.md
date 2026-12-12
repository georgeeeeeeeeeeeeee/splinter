# Splinter

A circuit-bent digital buffer effect (AU + VST3). It records audio into a long stereo buffer and, on every clock tick, plays a window of it back broken: stutters, reverse, varispeed, tape stops, skips, dropouts, then bitcrush, saturation, filter and vinyl. An original product.

**Version 1.0.0.** Free and open source (AGPLv3). Download it from [Releases](https://github.com/georgeeeeeeeeeeeeee/splinter/releases): AU and VST3 for macOS (Apple silicon and Intel), VST3 for 64-bit Windows. Each zip has an install guide. The builds aren't notarised by Apple, so macOS needs one extra step the first time; the guide explains it.

Every build passes pluginval at strictness 10 and auval. State loads from any earlier version, and a 10-minute random-automation fuzz finds no NaN/Inf, overs, stuck gates or audio-thread allocations.

## Building and checking

```
build/tests/fault_tests                       # unit tests
python3 tools/make_fixtures.py [voice.wav]    # test material (needs numpy, scipy)
scripts/checkpoint1.sh … checkpoint5.sh   (or .ps1)   # renders: build/renders/stage1..5
scripts/checkpoint6.sh                    (or .ps1)   # every preset through the real plug-in + editor snapshots
scripts/checkpoint7.sh [minutes]          (or .ps1)   # state, fuzz, CPU, pluginval 8, auval
scripts/release.sh                        (or .ps1)   # release candidate zip into dist/
python3 tools/check_pitch.py build/renders/stage2/tone-chromatic.wav tools/render/stage2/tone-chromatic.json
```

## Tuning Macro mode

Every chance, zone boundary and range Macro mode uses is in `tuning/macro_tables.json` (each key is explained in its `_notes`).

- **By render:** edit the file, run `scripts/checkpoint3.sh` (or `.\scripts\checkpoint3.ps1`), and listen to `build/renders/stage3`. The whole grid takes about 4 s. A filter re-renders part of it, e.g. `scripts/checkpoint3.sh break-4`. Each PNG labels what the dice did on every tick (Bend in amber, Break in violet, silence in red), and the `.csv` beside it lists every decision.
- **Live:** dev builds of the plug-in (the default, `FAULT_DEV_TABLES=ON`) watch the file and reload it within half a second of a save. The debug panel shows when it was loaded, or what's wrong with it.
- **Compile it in** when it's right: `fault-render --bake-tables tuning/macro_tables.json` writes `source/dsp/MacroTablesBaked.inc`. Release builds use only that.

The grid's knob positions are given as zone + position, so moving a zone boundary moves the renders with it. Set Seed to anything but 0 for repeatable dice: with the host clock, a given bar then always glitches the same way.

## Corrupt

One effect at a time, picked by Corrupt Type; the Corrupt knob at 0 is off. DJ Filter is the exception: its centre is off, left is low-pass and right is high-pass.

| Type | Knob |
|---|---|
| Decimate | 12 bitcrush / sample-rate presets, one per twelfth of the knob, in a shuffled order from a faint hiss to blown out |
| Dropout | random mutes: few and long on the left (up to a second), many and short on the right (12 ms) |
| Destroy | soft saturation to halfway, then hard clipping and wavefolding; level-matched and limited to −1 dBFS |
| DJ Filter | centre off; left: low-pass 20 kHz → 50 Hz; right: high-pass 20 Hz → 8 kHz |
| Vinyl | crackle, pops, hiss, a narrowing EQ and wow, rising to a hundred-year-old turntable |

Corrupt Set "Original 3" limits it to Decimate, Dropout and Destroy; DJ Filter and Vinyl then play Decimate. Switching type, a Decimate preset step, and turning it on or off are all 30 ms crossfades.

`scripts/checkpoint4.sh` (or `.ps1`) renders the A/B grid into `build/renders/stage4`: `<source>-A-off` is the reference, then every effect at 25/50/75/100% (`drums-vinyl-075`), knob sweeps on drums and on a tone (`tone-destroy-sweep`), a render that switches type every bar, and two with Macro mode on as well.

## Modulation and MIDI

- **Sources:** Mod 1–4 (sine, triangle, saw, square, S&H, smooth random; free 0.01–40 Hz, or synced from 1/32 to 8 bars with dotted and triplet lengths; phase; unipolar or bipolar), Env (an envelope follower on the input), and CC 1–4.
- **Routes:** 8 slots, each a source, a destination (Time, Repeats, Mix, Bend, Break, Corrupt) and a depth from −100% to +100%. Modulation is added to the knob and clamped; it never moves the knob itself, so host automation and modulation stack.
- **Attenuators:** Bend Atten, Break Atten and Corrupt Atten scale all modulation into those three. Bend Atten doesn't apply in Micro mode.
- **CC lanes:** default CC 1 (mod wheel), 16, 17, 18. To learn one, click its lane in the MIDI tab and move a controller.
- **Gate notes:** Freeze C1, Bend C#1, Break D1, Corrupt D#1, Reset E1, Note clock F1 (Live's numbering, C3 = 60). Each is learnable with its button.
  - Gate Mode Latching: each note-on flips the toggle.
  - Gate Mode Momentary: the toggle is flipped while the note is held.
  - The Bend and Break gates act on the current mode's toggle. The Corrupt gate steps to the next type (Corrupt As Reset makes it a Reset instead).
  - To learn a gate note, click it in the MIDI tab and play a note.
- **Clock = Note:** each F1 note-on is a pulse, and Time picks the div/mult. If the pulses stop, the clock carries on at the last rate after four intervals.
- **Restore defaults** (Settings tab) resets the settings the brief lists and clears the routes.

In Live: put Splinter on an audio track, make a MIDI track, and set its MIDI To to the Splinter track. Drop `tools/live/fault-stage5-gates.mid` onto that MIDI track; it's the same 4 bars as the `drums-gates-clip` render. The MIDI tab's "MIDI in" lines show the last few events.

`scripts/checkpoint5.sh` (or `.ps1`) renders the Stage 5 set into `build/renders/stage5`. `tools/make_stage5_settings.py` regenerates the settings and the MIDI clip.

## The editor

The Lever look in Graphite (black anodised, the same family as Lever's other plug-ins), 1280 × 820, at 100, 125, 150 or 200 % from the menu at the right of the help line.

- **Header:** preset (with Save, Next, Previous in its menu), Mode (Macro / Micro), Clock (Internal / Host / Note) and its step as a note value, Freeze (its lamp lights while frozen, from the button or a gate), Reset.
- **The buffer:** the active window, left channel above right, with its slices, playheads, silence hatched, and the older audio as a ghost when Time shrinks.
  - The readout at the top right names what each tick did ("REVERSE · 2 OCT · JUMP 4/8"), each reading held long enough to read; its lamp flashes on every tick. In Micro it stays empty.
  - The tape strip shows the whole 65 s recording as a loop: the write head going round (it stops on Freeze) and the window as a bracket.
  - Each tick stamps the slice it acted on, violet for Bend and green for Break, fading over about four bars, so bright is now and faint is a while ago. A jump draws a dashed arc; the playing slice is lit up to the head.
  - Break this bar waits at the right edge while armed and flashes across the slice it hits while it plays.
- **Damage:** Bend, Break and Corrupt, each with a line saying what it's doing (the zone and its options in Macro, the speed or slice in Micro, Corrupt's type and step), On keys (Reverse and Silence in Micro), and the five Corrupt types.
- **Buffer:** Time, Repeats, Mix; Windowing, Width, Output. **Break this bar:** the key, Length, Every, Amount, Chance. **Dice:** Stereo, Note→speed, Seed (0 = new each run), Corrupt set.
  - A thin ring on a knob shows where modulation has taken it.
- **Lower bay:** Modulation (Mod 1–4 and Env: shape, polarity, rate (click its value to sync it), phase; the routes, source → destination and a depth bar), MIDI (gate notes, Gate Mode, CC lanes, MIDI in) and Settings (Freeze button, attenuators, Corrupt gate resets, Output clip, Restore defaults).
- **Help line:** hover over any control and it says what it does.
- **Break this bar:** press it and the next bar line is glitched: the whole bar, two bars, or just its last beat or two leading into the downbeat. Then it snaps back clean on the downbeat. Amount sets how hard it breaks. **Every** 2/4/8/16 bars breaks the end of every Nth bar by itself, each with Chance. It also works as a host parameter (map it to a key in Live) and on a gate note you learn. Its lamp blinks while armed and lights while it plays. Details: SPEC_NOTES N46.

## Presets

60 factory presets in ten categories, gentlest first: Repeat (clean echoes and beat repeats), Stutter, Skip, Gate, Tape, Pitch, Lo-Fi (colour at almost no delay), Texture (best under the dry), Ruin, and Perform (mod wheel, gate notes, played pitch or playing harder; each is dry or near it until you play). They're level-matched, so switching presets doesn't just get louder or quieter. From the header's browser (< > to step). Save writes your own to the user folder (`~/Library/Application Support/Splinter/Presets` on Mac, `%APPDATA%\Splinter\Presets` on Windows); they appear under User. A preset lists parameters by ID in their own units, and anything it leaves out goes back to its default. Presets don't touch the CC numbers or gate notes (those belong to the session).

The factory set is generated by `tools/make_presets.py` (Macro knob positions are given as zone and position and read from `tuning/macro_tables.json`, so re-run it after moving zone boundaries). `fault-presets --check` loads each one strictly through the real processor and renders it.

Designing and checking presets (numpy and scipy; build first, then `tools/make_suite_fixtures.py` once):

- `tools/check_presets.py` renders every preset on the material its category is for (drums, a full mix, bass, a pad, plucked keys, a voice), over three seeds and at 90, 120 and 150 BPM, Perform presets also with a scripted mod-wheel sweep, held gate notes or a melody. It fails a preset that's non-finite, over 0 dBFS, more than 2 dB off the dry level, barely audible, mostly silent, or not near dry untouched (Perform), and warns on a dud seed or two presets in a category that measure alike. Report: `build/presets-report.md`. `--calibrate` sets each preset's Output trim (`tuning/preset_trims.json`; never into the clipper), then re-run `make_presets.py`. `--audition` writes listening renders to `build/renders/suite/`.
- `tools/survey.py` sweeps every feature from gentle to extreme on four kinds of material and flags anything odd (`build/survey/survey.csv`).
- `tools/preset_lab.py` is the library both use: `render()` a preset dict through the plug-in (`fault-presets --render`) and `measure()` the result.

## Hardening and releases

- `fault-harden --state` round-trips every parameter, the CC numbers, the gate notes and the preset name. It loads older, newer and damaged state, and the fixtures in `tests/state/`. When the state format changes, add `tests/state/v<N>.xml` with `--write-fixture`. Never rename a parameter ID.
- `fault-harden --fuzz --minutes 10 [--seed N]` throws random automation, MIDI, transport, block sizes and sample rates at the real processor. It fails on NaN/Inf, a peak over +24 dBFS, a stuck momentary gate, or a heap allocation on the audio thread. It's seeded, so a failure reproduces.
- `fault-harden --cpu` reports processing time against real time for the heaviest settings. `--gain` lists the loudest full-scale cases.
- `scripts/release.sh` builds the release with the tables compiled in and no hot-reload. It checks the tuning file is baked, checks both bundles are universal, ad-hoc signs them, runs pluginval and writes `dist/Splinter-<version>-mac.zip`. `scripts/release.ps1` does the same for the Windows VST3. The zip's README is `docs/RELEASE_README.txt`.

## Install (unsigned build)

Splinter isn't signed with an Apple Developer ID, so macOS needs one extra step.

**Mac**
1. Copy `Splinter.component` to `~/Library/Audio/Plug-Ins/Components/` and `Splinter.vst3` to `~/Library/Audio/Plug-Ins/VST3/` (in Finder: Go → Go to Folder…).
2. In Terminal, clear the download quarantine:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Splinter.component
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Splinter.vst3
   ```
3. In Live: Settings → Plug-Ins → turn on the AU and VST3 system folders → Rescan.

**Windows**
1. Copy `Splinter.vst3` to `C:\Program Files\Common Files\VST3\`.
2. In Live: Options → Preferences → Plug-Ins → VST3 system folder on → Rescan.

## Build

Mac (universal binary; CMake, Ninja optional, JUCE 8 at `~/JUCE` or `-DFAULT_JUCE_PATH=`):
```
scripts/build.sh            # AU + VST3 + Standalone
scripts/install.sh          # copy to ~/Library/Audio/Plug-Ins, ad-hoc sign, clear quarantine
auval -v aumf Splt Lvrs
```

Windows (PowerShell; Visual Studio 2022, CMake, JUCE 8 at `C:\JUCE` or `-Juce`):
```
.\scripts\build.ps1               # VST3 + Standalone
.\scripts\install.ps1             # as Administrator: copy to Common Files\VST3
.\scripts\build-pluginhost.ps1    # JUCE's AudioPluginHost, for testing without Live
```

Docs: [DECISIONS.md](docs/DECISIONS.md) (architecture choices), [SPEC_NOTES.md](docs/SPEC_NOTES.md) (behaviour inferred beyond the reference manual).
