# Splinter (repo: fault)
A circuit-bent buffer effect, AU + VST3, Lvrs/Splt, com.leverstudios.splinter. Public on GitHub (AGPLv3), v1.0.0 released 21 Nov 2026; parameter IDs are fixed. Internal names stay "fault" (namespace, FaultState XML, FAULT_ options, fault-presets / fault-render tools).

- Build: `/opt/homebrew/bin/cmake --build build` (all targets). Tests: `build/tests/fault_tests`. Test audio: `~/claude/refract/.venv/bin/python tools/make_fixtures.py [voice.wav]` (numpy/scipy; voice.wav needs a voice recording passed in).
- Checks: scripts/checkpoint1-7.sh (6 = every preset through the plug-in + editor snapshots; 7 = state, fuzz, CPU, pluginval, auval).
- Architecture and earlier decisions: docs/DECISIONS.md (D1-D28) and docs/SPEC_NOTES.md. /dsp stays JUCE-free.
- Current work: the Graphite redesign, starting with the buffer view (George's plan, 12 Dec 2026: [[plan]]).
Pages: [[decisions]], [[plan]], [[log]].
