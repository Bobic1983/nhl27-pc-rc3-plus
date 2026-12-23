# Changelog

All notable changes of this fork. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Entries marked **[port]** were written by Matus Riedl (or other contributors named there) in the Faceoff history
and taken over here; the upstream commit is given. Everything else was written for this fork.
Base: Matus Riedl's NHL 27 Enhanced **RC3**, tag `nhl27-enhanced-rc3`, commit `56d4f8b3` (1 November 2026).
Commit hashes refer to this repository unless marked as upstream.

See also: [README.md](README.md), [PROJECT_STATUS.md](PROJECT_STATUS.md), [UPSTREAM.md](UPSTREAM.md).

## [Unreleased]

## [0.1.2] – 2026-12-23

Same `kyty_emulator.exe` as v0.1.0 and v0.1.1 (no code changes). The zip differs from v0.1.1 only in
`patches/nhl27-no-login-message.json` and `README.md`.

### Changed
- **Game patch ED7d** replaces ED7c: the in-game editor now sets the second hidden development bound (G2) to the new
  rating instead of shifting it. At the pre-season the game sets the shown rating to G2; drafted players that ship with the
  game kept their database value there, so edited ratings of such prospects fell back. Tested on PC 2026-12-21.

## [0.1.1] – 2026-12-20

Same `kyty_emulator.exe` as v0.1.0 (no code changes); new game patches and documentation. The zip differs from
v0.1.0 only in `patches/nhl27-no-login-message.json` and `README.md`.

### Added
- **Game patch CAP1:** no crash at the Franchise year end when the game finds no record for a junior player
  (`GetJuniorPlayersInRegion`, seen with a higher salary cap). Only that player's three updates are skipped. Tested on
  PC 2026-12-16 (season past the year end, league alive).
- **Game patch ED1:** in-game player and team editor unlocked in Franchise mode (developer switches
  `gFEGameModesCreationZone_ForceEnable`/`ForceUnlock` default on). Tested on PC 2026-12-17.
- **Game patch ED7c:** ratings changed in the in-game editor no longer fall back at the end of the season, skaters
  and goalies. The editor commit also shifts both hidden development bounds the season end clamps to. Tested on PC
  2026-12-19; several seasons not tested yet. CAP1, ED1 and ED7c are in `tools/nhl27/patches/nhl27-no-login-message.json`.
- Repository documentation: `PROJECT_STATUS.md`, `CHANGELOG.md`, `UPSTREAM.md`, `AGENTS.md`,
  `docs/BUILDING.md`, `docs/TESTING.md`. No code changes.

### Changed
- `README.md`: origin column per change, system requirements, configuration, supported features, bug reports,
  clearer independence notice.

## [0.1.0] – 2026-12-08

First public release of the fork (tag `v0.1.0`, commit `a846b8c1`). Release zip without NVIDIA DLLs and without PDB.

### Added
- **Audio:** own 7.1 to stereo downmix with master gain and soft limiter (`KYTY_AUDIO_DOWNMIX`,
  `KYTY_AUDIO_GAIN_DB`, `KYTY_AUDIO_CENTER_DB`, `KYTY_AUDIO_SURROUND_DB`, `KYTY_AUDIO_LFE_DB`) (`abdbc0a7`).
- **Frame generation:** DLSS Frame Generation through NVIDIA Streamline 2.14.16 (`KYTY_DLSSG`, `KYTY_DLSSG_FRAMES`),
  process exit that skips Streamline's DLL detach, unit tests `tests/FrameGenTests.cpp` (`8fe08035`). Experimental.
- **Mod layer:** files in a folder mirroring `/app0` are read before the game dump (`KYTY_MOD_DIR`), log of reads
  into mod-added data (`c6e262d1`); chunk substitution for mod-added data and a read trace
  (`KYTY_MOD_TRACE_CAS`) (`f17d20f4`). Experimental.
- **Online prompts:** optional local answers to NP/PSN queries (`KYTY_NP_MODE`, `KYTY_NP_NAME`) (`abdbc0a7`) and the game
  patch `tools/nhl27/patches/nhl27-no-login-message.json` (`a846b8c1`).
- **Input:** mouse in menus (`KYTY_MOUSE_MENU`) (`abdbc0a7`); larger on-screen keyboard with scaled text, German
  labels, QWERTZ layout (`e229a7f6`).
- **Window:** leaving fullscreen opens a centered window at 2/3 size (`bd95fb4d`).
- **Rendering:** reverse-Z depth clear workaround for the player card (`KYTY_NHL_K6`, `cb67748a`); hair drawn in the
  early composite (`KYTY_NHL_PB1`, off in the shipped config) (`cb89e56f`); stricter stencil plane matching
  (`KYTY_NHL27_STENCIL_STRICT`) (`abdbc0a7`).
- **Hangs:** direct wake of the idle execution thread for urgent commands (`KYTY_URGENT_WAKE`, off in the shipped
  config) (`abdbc0a7`).
- **Diagnostics** (off unless switched on, no behaviour change): stall watch and hitch diagnostics (`abdbc0a7`),
  texture cache diagnostics (`939f5be8`, `8872b4a8`, `4378f4c6`), HTile clear counters (`ed4a4e59`), depth clear
  counters (`9794682f`), execution-thread sampling profile `KYTY_NHL_P60` (`2015555e`), draw/dispatch counts
  `KYTY_NHL_CNT` (`a1481480`), Reflex latency lines `NHL27LAT` (`61a04014`).
- **[port]** Pipeline store: build last session's pipelines at start-up, log of first-use pipeline builds
  (upstream `cf086c08`, `d3159525`) (`a63cb3d0`).
- **[port]** DLSS Super Resolution and XeSS bridges (upstream `bf818159` by duy64, `14a66864` and later by Matus Riedl),
  DLSS bridge adapted here; early reservation of guest region 0 before the CUDA warm-up (upstream `3ca649e7`) (`abdbc0a7`).
- **[port]** Hitch reason report `NHL27HITCHWHY` (Faceoff v0.20.1) (`abdbc0a7`).
- **[port]** Upscaler size hold `KYTY_UPSCALER_SIZE_HOLD` (Faceoff v0.40.0), default off here (`abdbc0a7`).

### Changed
- **[port]** Metadata clears only for proven whole-surface fills (upstream `4fa0efd7`) (`abdbc0a7`).
- **[port]** GPU stage threads may use both logical CPUs of their core, `KYTY_GPU_THREAD_PIN` (upstream `984f7455`,
  `aabe6b05`) (`7a5c0b1d`).
- **[port]** Labels on pages without GPU-written bytes count as CPU writes, `KYTY_NHL_GR1` (upstream `ff51e03d`) (`179bf3f1`).
- Frame dump limits raised to 2000 images and 12 GB (`ed1cca89`).
- `README.md` rewritten for the fork; the previous README moved to `docs/README-kytyps5-nhl.md`; tested
  `tools/nhl27/cfgGlobal.json` without private values (`a846b8c1`).

### Fixed
- Stalls of 1–2.6 s when many guest threads faulted into one region: the tracking spin lock yields the core after
  a short spin (D2n) (`abdbc0a7`).
- **[port]** CP copies and fills reach every image they overlap (upstream `44be19d5`) (`feec46a2`).
- **[port]** Formatted reads cover the whole GPU-written image, `KYTY_FORMATTED_READ_WHOLE` (upstream `a62c9659`) (`38100792`).

### Removed (tried and reverted)
- Savedata trace S1 (`2b7e2a99`, reverted in `5a138454`): measurement only.
- **[port]** GR3 late flip at once (upstream `984f7455`) (`37b90098`, reverted in `1cad1710`).
- **[port]** GR4 freeing on a helper thread (upstream `984f7455`) (`4144d6f6`, reverted in `6b015e85`).
- **[port]** GR5 skip the depth upload when the pass clears depth (upstream `ff51e03d`) (`9086a323`, reverted in `2b703125`).
  These three made matches worse on the test machine.
