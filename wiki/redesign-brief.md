# Build brief: Splinter in Graphite (UI only)

*Written 12 Dec 2026 from George's design (Splinter_Graphite_redesign.pdf, second version: clock step 1/4 throughout)
and the buffer view plan (decisions B1-B10). It follows Scatter's brief (~/claude/scatter/wiki/redesign-brief.md) and
what Scatter's build taught us. George had no source files, states sheet or answers to the open points; he said
"You go for it" to Claude's defaults, recorded as B11-B19 in [[decisions]]. Read all of it before writing code.*

**Status: built 12 Dec 2026 (part 1 the frame, part 2 the buffer view and the states sheet); waiting on George's look in Live.**

## 1. Scope
UI only. No change under `source/dsp/` (it stays JUCE-free), to parameter IDs, ranges, defaults, latency or the
parameter order (v1.0.0 is public). A state saved by v1.0.0 and by today's build loads with identical values. New
state only as non-automatable properties (`uiScale`, `bayTab`, `modTab`). Preset files are not touched.

## 2. Sources of truth, in order
1. `design/target.html`, which this build makes first (section 4): every element in px inside 1280 x 820, rebuilt
   from George's design by `design/splinter_build.py`, in the same form as Scatter's.
2. `design/splinter-graphite-concept@3x.jpg` (3840 x 2460, the image inside the PDF) and its 2x render
   `wiki/mockups/splinter-graphite-concept@2x.png`: what George drew. The PDF is a flat JPEG with an OCR text layer,
   not vector art, so geometry is measured from pixels (at 3x: 3 image px = 1 window px).
3. `design/splinter-graphite-notes@3x.jpg` (page 2): what each area holds.
4. Decisions B1-B19, then this brief, for behaviour.

Where the target and this brief disagree, the target wins for looks and the brief for behaviour. Report either way.

## 3. The frame (same as Scatter, so the two read as one family)
1280 x 820 at 100 %, scaling 100/125/150/200 % from the menu at the right of the help line (state `uiScale`);
graphite plate (`plate-graphite@2x.png`, 1224 x 800 at x 28, y 10), rails, help line. The window grows from
900 x 600; the old free resize goes (fixed sizes, as Scatter). Areas, measured from the image (1x px, to be refined in
section 4): header strip y 18-62; buffer well 52,74 796 x 316; Damage panel 860,74 364 x 316; seam y ~402; Buffer
plate x 52-560, Break this bar x 582-850, Dice x 868-1228, y ~400-560; seam y ~584; lower bay y ~590-752; help line
52,766 1176 x 26. Page 2's sizes (well 796 x 316, Damage 364 x 316) win over measurement.

## 4. First step: rebuild the target as HTML (B11)
There is no target.html, and a JPEG can't be corrected, so:
1. Write `design/splinter_build.py` (from scatter_build.py: same materials, fonts, keys, segments, wells, knobs;
   `local.json` points at ../../lever-design/assets) and generate `design/target.html` in the design's state:
   Short circuit shown, Macro, Host, Time 1/4, Repeats 8, Mix 50 %, Windowing 2 %, Width 50 %, Output 0.0 dB, Bend 62 %
   with On, Break 48 % with On, Corrupt 35 % Decimate, Break this bar 1 bar / Every 4 bars / Amount 60 % / Chance 50 %,
   Unique, Seed 0, Corrupt set All, Modulation tab on Mod 1 (triangle, 1/8 sync, phase 0, Bi), the four routes shown.
2. Render it with headless Chrome at 2x and compare with the concept render (lever-design/tools/compare.py,
   `checks/regions.json`). Iterate until every region's best shift is 0,0. The residual is JPEG noise and the
   waveforms (which the design draws by hand); list what remains.
3. Then correct the knob angles from the real ranges (`at(v, lo, hi, skew)`, Repeats' log curve, Windowing's 0.5
   skew, Time's 9 steps), regenerate, and keep `wiki/mockups/splinter-graphite@2x.png` (corrected) next to the
   concept render (George's original).
4. The wordmark: trace the broken-letter SPLINTER from the 3x image into `design/wordmark.svg` (Splinter's own;
   not in lever-design). Drawn from the SVG in both the HTML and the plug-in. A designer can redraw it later.
5. The states sheet (`design/states.html`, `wiki/mockups/splinter-states@2x.png`), drawn in the same style (B12):
   Micro (keys read Reverse and Silence; readout dimmed and empty; no stamps); Freeze (write head still, Freeze lit);
   Break this bar armed (lamp blinking, mark waiting at the well's right edge) and playing (flash across the slice);
   fast ticks; several stamps on one slice; Shared stereo (one stamp spans both halves); knob hover/drag/Spotlight;
   the preset and size menus; MIDI and Settings tabs (rough, like Scatter's bays); the help line with a warning.
   These are Claude's drafts for George to look at, not his design. Built as renders of the plug-in itself in each
   state (checks/states.sh, design/splinter_states.py) rather than drawings, so the sheet is what Splinter does.

## 5. Controls and behaviour
- **Header**: wordmark; Preset menu (the existing preset system, unchanged); Mode Macro/Micro segments; Clock
  Internal/Host/Note segments and the step as text (display only; it comes from Time); Freeze key with lamp (ochre
  when frozen); Reset key; the Aperture mark at the right.
- **Damage**: Bend, Break, Corrupt as 56 px knobs, each with its dot (Bend violet #9d8fe0, Break green #84c7a8,
  Corrupt white; B15), name and value, and a meaning line in words (B16): in Macro the zone and its options, from
  the zone table ("Tape stop zone: reverse, octaves, slew, stops"; "Subdivide zone: halve, jump, subdivide"); for
  Corrupt the type and step ("Decimate · step 5 of 12. At 0 it is off."; Decimate's 12 presets, the others' own
  counts). In Micro the lines say what the knob does directly (Bend: playback speed in octaves, reversed with Reverse on; Break: how much of each slice is silenced, with Silence on). On keys for
  Bend and Break (in Micro they read Reverse and Silence, the existing Micro toggles). Corrupt type as five keys:
  Decim. Dropout Destroy DJ filt. Vinyl.
- **Buffer plate**: Time, Repeats, Mix 56 px; Windowing, Width, Output 36 px.
- **Break this bar plate**: the big key with lamp (blinking armed, lit playing); Length and Every menus ("4 bars"
  for "Every 4 bars"; "By hand" as is); Amount and Chance 36 px.
- **Dice plate**: Stereo Unique/Shared; Seed as a number field ("0  new each run" at 0, else the number; B14; drag
  or type, as today); Corrupt set All/Original 3; Note→speed toggle with lamp.
- **Lower bay** (fixed height, state `bayTab`): Modulation (sub-tabs Mod 1-4 and Env: scope, six shape keys,
  polarity, Rate with sync, Phase; Env: Attack, Release, Gain; Routes "n of 8": source → destination, a centred
  depth bar, value; routes in use first, then one empty row to add; scrolls past four, no JUCE scrollbar). MIDI:
  gate notes for the seven gates with learn, Gate Mode Latching/Momentary beside them (B13), CC lanes 1-4 with
  number, learn and polarity, MIDI in. Settings: Freeze button mode, the three attenuators, Corrupt as reset,
  Output clip. MIDI and Settings follow the states sheet (rough layouts, not matched pixel for pixel).
- **Help line**: hovered control's name in ochre and its help (existing help texts; George's wording where the design
  gives it), then "clock · step", then the size menu.
- **Value text** as the design writes it, display only (B17): Bend in Macro as a percentage ("62%"; in Micro its
  octaves), Corrupt "Off" at 0, true minus, "1/8 sync". **Clock steps in note values** (B18): the host steps
  /16 /8 /4 /2 x1 x2 x3 x4 x8 (ticks per beat) show as 4 bars, 2 bars, 1 bar, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/32, in the
  header, on Time, in the buffer caption and the help line. The parameter's own text for hosts is unchanged.
- **Spotlight**: replaced by Lilt's newer copy (style hook), styled as Scatter's; drawers no longer exist, so its
  reveal switches the bay tab instead.
- **The buffer view** follows B1-B9 and the target (tape strip, readout with its tick lamp, L above R, fading
  stamps, lit slice, jump arc, speed trail, silence hatching, Break this bar waiting). Stamps fade over about 4 bars
  (internal clock: 4 x the bar of the current tempo setting, or 16 ticks), a fresh stamp drawn over an old one
  (B19). Corrupt is not drawn in the waveform yet (later layer, B19). The readout's wording is Claude's draft
  (section 6), for George to edit.

## 6. Readout wording (Claude's draft, B19)
Plex Mono capitals, words joined by " · ", each event held at least 250 ms, longest fits the slot (about 34
characters at the design's size). Bend: REVERSE, +1 OCT / −1 OCT, +2 OCT / −2 OCT, SLEW UP / SLEW DOWN, TAPE STOP,
TAPE START. Break: HALVE, JUMP n/N (slice of slices), SUBDIVIDE ×n, AUDIO RATE, SILENCE. Break this bar: BREAK THIS
BAR. Nothing this tick: the last event stays, dimmed. Micro: empty and dimmed (B3, B4).

## 7. Build order (two parts, each committed and checked)
1. **Part 1, the frame**: target rebuild (section 4, steps 1-4); lever-design changes if any (none expected: the
   plate, rails, gknobs and Graphite tokens exist); header, Damage, three plates, bay, help line, scaling,
   Spotlight; the existing BufferView restyled into the well (its drawing unchanged otherwise).
2. **Part 2, the buffer view** (the board's Phase 2): tape strip, readout, stamps, well marks, Break this bar's
   mark, Micro; then the states sheet (section 4, step 5) and the snapshot states.

## 8. Acceptance loop
1. Before changing anything: snapshot today's editor to `wiki/mockups/splinter-before@2x.png`.
2. A snapshot test renders the target state at 2x to `wiki/mockups/splinter-build@2x.png` (test material from
   tools/make_fixtures.py, played through so the well has audio and stamps; preset label fixed in test mode), plus
   the states.
3. Compare with `design/target.html`'s render, per region. Excluded: waveform shapes and stamp positions (they
   depend on the audio and the dice). Up to three rounds; list what remains in the log.

## 9. Other checks
- `build/tests/fault_tests` passes; the editor tests updated for the new layout (no overlaps, every parameter has a
  control).
- checkpoint 6 (presets through the plug-in, editor snapshots) and checkpoint 7 (state, fuzz, CPU, pluginval 10,
  auval). A v1.0.0 state loads identically.
- `git diff --stat` shows nothing under source/dsp/ and no parameter change.
- Lilt and Scatter snapshots unchanged if LeverLook.h changes; lever-design/checks/drift.sh passes.
- CI (macOS and Windows) passes once pushed; pushing needs George's go.
- ⛳ George opens Splinter in Live at 100 % and 200 %.

## 10. Out of scope
DSP of any kind, presets, Corrupt drawn in the waveform, the wordmark's final drawing, the powder-coat finish.
