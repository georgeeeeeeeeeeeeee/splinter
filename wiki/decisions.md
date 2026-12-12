# Locked decisions
Earlier ones (architecture, behaviour, D1-D28) live in docs/DECISIONS.md; this page holds the redesign's.

## Buffer view (George's plan, 12 Dec 2026)
- B1 The buffer view's job is clear feedback on the changes Splinter is making. (George)
- B2 Both words and symbols: a readout names each tick in a few words (Plex Mono, fixed width, each held at least about 250 ms); symbols mark the changes in the well. (George)
- B3 In Micro mode the readout switches off. (George)
- B4 The readout keeps its place in Micro, dimmed and empty, so the layout never moves when you switch modes. (Claude proposed, George approved)
- B5 A thin tape strip (about 14 px) above the well shows the whole 65 s recording, the write head, and the window as a bracket. On Freeze the write head stops. (Claude proposed, George approved) Check: stage9 test "The overview holds the whole 65 s recording".
- ~~B6 A separate history lane under the well, 4 bars or 32 ticks.~~ Superseded by B8.
- ~~B7 Break this bar waiting at the history lane's right edge.~~ Superseded by B9.
- B8 The colour lives in the well, with no lane underneath. Each tick stamps the slice it acted on (violet Bend, green Break, its symbol at the slice's edge) and the stamp fades over about 4 bars, so history reads as decay: bright is now, faint is a while ago. Left in the top half, right in the bottom. The well takes the lane's height. (George) Check: stage9 test "The UI reads 1,000 ticks ..." (the ticks reach the editor).
- B9 Break this bar waits at the well's right edge while armed, then flashes across the slice it hits when it plays. (Claude proposed, George approved)
- Parameter IDs are fixed (v1.0.0 is public): the redesign changes the look only.
~~Open (George's page): the colours, Corrupt drawn in the waveform, the rest of the redesign.~~ Settled by George's whole-window design and B11-B19.
- B10 (12 Dec 2026) The public repo takes the shared look as a git submodule: third_party/lever-design, pinned to a version of github.com/georgeeeeeeeeeeeeee/lever-design (public). George: "go for the git fix you picked - full send". Clone with --recursive; CI checks out submodules. Check: a fresh `git clone --recursive` has third_party/lever-design/LeverLook.h.

## The whole window (George's design PDF, 12 Dec 2026; "You go for it" to Claude's defaults)
- B11 George's design is the look: Graphite, 1280 x 820 (100/125/150/200 %), header, buffer well, Damage panel, Buffer / Break this bar / Dice plates, a fixed lower bay with Modulation / MIDI / Settings tabs, help line. The PDF is a flat JPEG, so the build first rebuilds it as design/target.html (design/splinter_build.py) from measurements, then corrects knob angles from the real ranges. Check: compare.py of the target render against wiki/mockups/splinter-graphite-concept@2x.png, every region at shift 0,0.
- B12 The states sheet (Micro, Freeze, Break this bar armed/playing, fast ticks, stacked stamps, Shared stereo, menus, MIDI and Settings tabs) is Claude's draft in the design's style, for George to look at. Check: design/states.html exists with each state.
- B13 Gate Mode sits in the MIDI tab beside the gate notes. Check: the MIDI tab shows Gate Mode.
- B14 Seed shows "0  new each run" at 0 (George's wording), else the number; the parameter's host text stays "Random". Check: editor test on the Seed field's text.
- B15 Colours as drawn: Bend violet #9d8fe0, Break patina green #84c7a8, Corrupt white; ochre for state only (Freeze, lamps, the tick lamp, selection). Check: the target and the states sheet.
- B16 Damage's meaning lines put the zone tables into words (zone name and its options; Corrupt's type and step). Check: editor test on the lines for a few knob positions.
- B17 Value text as the design writes it, display only (Bend as % in Macro, octaves in Micro). Host-facing parameter text unchanged. Check: no change in PluginProcessor.cpp's layout().
- B18 Clock steps show as note values (4 bars, 2 bars, 1 bar, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/32 for /16 .. x8), because the design's "1/4" would otherwise mean a whole bar. Flagged to George 12 Dec. Check: editor test on the step text.
- B19 Buffer view details from the board's proposals: stamps fade over about 4 bars, a fresh stamp over an old one; Corrupt not drawn in the waveform yet (later layer); the readout wording is Claude's draft in wiki/redesign-brief.md section 6, for George to edit. Check: the states sheet.
