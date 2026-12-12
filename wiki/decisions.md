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
Open (George's page): the colours (proposal: Bend violet, Break patina green, ochre only for Freeze and the tick lamp), Corrupt drawn in the waveform, the rest of the redesign (finish, drawers or tabs, the wordmark, building without lever-design for the public repo).
- B10 (12 Dec 2026) The public repo takes the shared look as a git submodule: third_party/lever-design, pinned to a version of github.com/georgeeeeeeeeeeeeee/lever-design (public). George: "go for the git fix you picked - full send". Clone with --recursive; CI checks out submodules. Check: a fresh `git clone --recursive` has third_party/lever-design/LeverLook.h.
