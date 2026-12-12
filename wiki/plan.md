# Plan: the buffer view (George's page, 12 Dec 2026: Splinter_buffer_view_plan.html)
## Phase 0 · Groundwork (delegated) - 3 / 3 done
- Done 12 Dec: the overview covers the full 65 s already (sized to buf_.capacity(), one bucket per 32 samples); nothing to extend. Check: stage9 "The overview holds the whole 65 s recording".
- Done 12 Dec: TickEvents reach the editor: dsp/TickTap.h (lock-free single reader of the engine's 1024-slot ring, skips ahead and counts what it missed if it falls behind, discards a copy lapped mid-read); the editor's timer drains it into recentTicks() (last 64). Check: stage9 "The UI reads 1,000 ticks from the audio side, all of them, in order, with no locks" and "A reader far behind skips ahead".
- Done 12 Dec: order written in lever-design/wiki/plan.md: Splinter is the second Graphite plug-in, after Scatter (built 12 Dec, waiting on George's Live check). Check: that page.
## Phase 1 · Target design - 6 / 7
- Done 12 Dec: the public repo gets lever-design as a git submodule (B10). Check: fresh recursive clone.
- Done 12 Dec: George's whole-window design (PDF); build brief written (wiki/redesign-brief.md), defaults B11-B19 (colours, fade, Corrupt later, wording drafted by Claude).
- Done 12 Dec: George's design rebuilt as design/target.html (design/splinter_build.py); every region within half a pixel of his picture except the knobs and plate (his render lacked the materials). Check: compare.py of the --v0 render against splinter-graphite-concept@2x.png.
- Done 12 Dec: the states sheet, rendered from the plug-in (checks/states.sh -> wiki/mockups/splinter-states@2x.png). Waiting on George: look at it.
## Phase 2 · Build (brief section 7: part 1 the frame, part 2 the buffer view) - 7 / 7
- Done 12 Dec: part 1, the frame (header, Damage, plates, bay with Modulation / MIDI / Settings, help line, 100-200 %, Spotlight). Check: checks/target.sh, every region at shift 0,0 except the well's part-2 content (readout, tape strip) and half-pixel residuals; fault-presets --editor-check (every parameter has a control, no overlaps on any tab, B14/B16/B17/B18 texts).
- Done 12 Dec: part 2, the buffer view: tape strip (B5), readout held 250 ms (B2), fading stamps (B8, B19), lit slice and trail, jump arc, Break this bar armed / playing (B9), Micro empty and stampless (B3, B4). Check: checks/target.sh (tape strip at 0,0), checks/states.sh (each state shows), fault-presets --editor-check.
## Phase 3 · Checks - 2 / 4
- Done: compare (checks/target.sh); checkpoints 6 and 7 (voice renders skipped: no voice.wav). To do: UI cost at 60 Hz with fast ticks (not measured yet); George in Live.
