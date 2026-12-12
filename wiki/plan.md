# Plan: the buffer view (George's page, 12 Dec 2026: Splinter_buffer_view_plan.html)
## Phase 0 · Groundwork (delegated) - 3 / 3 done
- Done 12 Dec: the overview covers the full 65 s already (sized to buf_.capacity(), one bucket per 32 samples); nothing to extend. Check: stage9 "The overview holds the whole 65 s recording".
- Done 12 Dec: TickEvents reach the editor: dsp/TickTap.h (lock-free single reader of the engine's 1024-slot ring, skips ahead and counts what it missed if it falls behind, discards a copy lapped mid-read); the editor's timer drains it into recentTicks() (last 64). Check: stage9 "The UI reads 1,000 ticks from the audio side, all of them, in order, with no locks" and "A reader far behind skips ahead".
- Done 12 Dec: order written in lever-design/wiki/plan.md: Splinter is the second Graphite plug-in, after Scatter (built 12 Dec, waiting on George's Live check). Check: that page.
## Phase 1 · Target design (George's eye) - 1 / 7
- Done 12 Dec: the public repo gets lever-design as a git submodule (B10). Check: fresh recursive clone.
- Waiting on George: design/target.html for the buffer view in Graphite; the states sheet; the stamp fade and stacking; colours and the ten symbols; the readout wording. Check: George approves one target image at 2x.
## Phase 2 · Build (after the target) - 0 / 6
## Phase 3 · Checks - 0 / 4
