# Splinter (repo: fault)
A circuit-bent buffer effect, AU + VST3, Lvrs/Splt, com.leverstudios.splinter. Public on GitHub (AGPLv3), v1.0.0 released 21 Nov 2026; parameter IDs are fixed. Internal names stay "fault" (namespace, FaultState XML, FAULT_ options, fault-presets / fault-render tools).

- Clone with `--recursive` (third_party/lever-design is a submodule, the shared Lever look). Build: `/opt/homebrew/bin/cmake --build build` (all targets). Tests: `build/tests/fault_tests`. Test audio: `~/claude/refract/.venv/bin/python tools/make_fixtures.py [voice.wav]` (numpy/scipy; voice.wav needs a voice recording passed in).
- Checks: scripts/checkpoint1-7.sh (6 = every preset through the plug-in + editor snapshots + `fault-presets --editor-check`; 7 = state, fuzz, CPU, pluginval, auval). checks/target.sh = the Graphite match (target.html at 2x vs the build at 2x, per region, checks/regions.json).
- Design: design/splinter_build.py makes design/target.html (`python3 design/splinter_build.py design/local.json design/target.html [--v0]`; --v0 = George's knob angles); design/render.sh renders a page at 2x with headless Chrome.
- Architecture and earlier decisions: docs/DECISIONS.md (D1-D28) and docs/SPEC_NOTES.md. /dsp stays JUCE-free.
- Current work: the Graphite redesign of the whole window: build brief wiki/redesign-brief.md (ready), design in design/ (PDF local only; its 3x images tracked). Board George ticks and annotates: https://claude.ai/artifact/S3fgXoYodjNXbgPsqCC4B9 (source wiki/plan-board.html, db collection `items`, one doc per item id). Read it at the start of a session. [[plan]] mirrors it.
Pages: [[redesign-brief]], [[decisions]], [[plan]], [[log]].
