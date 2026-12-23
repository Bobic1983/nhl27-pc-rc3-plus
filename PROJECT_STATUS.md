# Project Status

Links: [README.md](README.md) · [CHANGELOG.md](CHANGELOG.md) · [UPSTREAM.md](UPSTREAM.md) · [AGENTS.md](AGENTS.md) ·
[docs/BUILDING.md](docs/BUILDING.md) · [docs/TESTING.md](docs/TESTING.md)

Evidence levels used below: **play-tested** (a human played it on the test machine), **locally checked**
(build, hash, log or code review, no play test), **unverified**.

## Last Updated

2026-12-09

## Project Overview

`nhl27-pc-rc3-plus` is a personal, experimental fork of Matus Riedl's NHL 27 Enhanced build of the KytyPS5
PS5 emulator (now called Faceoff). It runs EA Sports NHL 27 (PPSA34063, v01.003.001) on Windows and adds
audio, DLSS frame generation, a file mod layer and a set of rendering and hang fixes on top of RC3. It is
independent of EA Sports, Sony and NVIDIA. No game data is part of the repository or the release.

## Development Status

Published / Experimental / In Development. One maintainer, one test machine. Work goes in small steps,
one change per test match, and changes that make matches worse are reverted (see CHANGELOG, "Removed").

## Current Version

- Release **v0.1.2**, tag `v0.1.2`, published 2026-12-23: same `kyty_emulator.exe` as v0.1.0, game patch ED7d
  instead of ED7c.
- Asset `nhl27-pc-rc3-plus-v0.1.2.zip`, 11,788,636 bytes, SHA-256
  `85d5837682146900164679d8d1bbc24274fcc1cf0e7e96057bd87e15e0667444` (locally checked). It differs from the v0.1.1 zip only in
  `patches/nhl27-no-login-message.json` and `README.md`.
- `kyty_emulator.exe` in the zip: SHA-256 starts with `7cdd54948933`; this exact file was play-tested on 2026-12-08.
  The patches were play-tested on the maintainer's own build with the same patch engine (CAP1 2026-12-16, ED1 2026-12-17,
  ED7d 2026-12-21).
- Previous: v0.1.1 (2026-12-20, commit `77d2841f`, zip SHA-256 `ce354dc0bbf6188c6766ca904c4f28fee65a7780532ac6e55518ee818e788691`),
  v0.1.0 (2026-12-08, commit `a846b8c1`, zip SHA-256 `d5444f1842a0d3ca7646a91e295340a30629f99e459a9a6ac9a5a2d89460e373`).

## Upstream Repository

- [MatusRiedl/nhl27-pc-faceoff](https://github.com/MatusRiedl/nhl27-pc-faceoff) (formerly `KytyPS5-nhl27-enhanced`),
  default branch `nhl27-enhanced`, GPL-2.0. This repository is a GitHub fork of it.
- Upstream itself builds on [KytyPS5](https://github.com/KytyPS5/KytyPS5) and the NHL forks by duy64 and pengui07.

## Upstream Base Commit

- Tag `nhl27-enhanced-rc3` → commit **`56d4f8b380deb2cf51ba7a40d1dce59123dcd805`** (2026-11-01,
  "docs: list the Visual C++ runtime in the RC3 requirements"). `git merge-base HEAD nhl27-enhanced-rc3` returns it.
- Caveat: the official RC3 binary reports a build commit that does not exist in the public history. The tag is the
  closest public source state; small differences between the official RC3 binary and the tag are possible.
- Upstream has moved on a lot since then (Faceoff v0.10 to v0.55.1). Nothing has been merged back; individual
  commits were ported by hand (see [UPSTREAM.md](UPSTREAM.md)).

## Technical Architecture

Unchanged from upstream: a high-level emulator in C++ (guest PS5 libraries reimplemented, guest code runs natively
on x86-64), a GPU command processor that translates the guest's PM4 stream and shaders (shader recompiler to SPIR-V)
to Vulkan, and a presentation layer with the game's FSR 3 path. This fork adds:

- `src/graphics/presentation/fsr/frameGen*` – DLSS Frame Generation through Streamline, policy and math helpers.
- `src/graphics/presentation/fsr/dlssBridge*`, `xessBridge*` – upscaler bridges (ported, DLSS adapted).
- `src/libs/audio.cpp` – stereo downmix and gain stage.
- `src/kernel/fileSystem.*` – mod layer for `/app0`.
- `src/graphics/host_gpu/renderer/pipeline/pipelineStore.h` – pipeline store (ported).
- `src/common/hitchWhy.h`, `src/graphics/guest_gpu/d2i*`, `d2jDiag.h`, `nhl27Cnt.*` – diagnostics.
- `src/common/processExit.h` – process exit that does not run Streamline's DLL detach.

## Project Structure

| Path | Content |
|---|---|
| `src/` | emulator source (upstream layout) |
| `tests/` | unit tests (upstream, plus `FrameGenTests.cpp`) |
| `tools/nhl27/cfgGlobal.json` | tested configuration of this fork |
| `tools/nhl27/patches/` | game patch: no sign-in message box, no crash at the Franchise year end (CAP1), Franchise in-game editor unlocked (ED1), edited ratings kept at the season end and pre-season (ED7d) |
| `tools/pgo/` | PGO profiles and recipe (upstream) |
| `docs/` | upstream documentation, the previous README, `BUILDING.md`, `TESTING.md` |
| `.github/workflows/build.yml` | upstream workflow; does not run for this fork (see Build & Test Status) |

## Fork-Specific Changes

32 commits on top of the base (31 changes and 1 merge), 78 files, about 11,800 lines added. Full list with
origins in [CHANGELOG.md](CHANGELOG.md). Written for this fork: audio downmix, frame generation, mod layer,
NP answers and sign-in patch, mouse in menus, on-screen keyboard, window size, K6 depth clear workaround, PB1 hair,
stencil strict, D2n spin-lock fix, urgent wake, diagnostics. Ported from upstream: pipeline store, DLSS/XeSS
bridges, hitch reasons, K1, K2, M1, size hold, GR1, GR2 (and GR3–GR5, reverted).

## Implemented Improvements

| Improvement | Evidence |
|---|---|
| Commentary audible at full level on stereo output | play-tested |
| DLSS Super Resolution at render scale 0.6667, 4K output | play-tested |
| DLSS Frame Generation (1 generated frame) on RTX 5080 | play-tested |
| D2n: no more 1–2.6 s stalls from spinning threads in one region | play-tested (log-based finding, matches since) |
| K6 player card depth clear workaround | play-tested |
| Mod layer serving new player portraits | play-tested with private, unpublished mod data |
| Pipeline store (fewer first-use shader builds) | play-tested |

## Module Status

| Module | Status |
|---|---|
| Audio downmix | stable in use, default `1` (stereo devices only) |
| DLSS SR | stable in use |
| DLSS FG | experimental, in use |
| Mod layer | experimental; no mod data is published |
| NP answers | optional, default `0` (as RC3) |
| Urgent wake | in code, off in the shipped config (a test match was better without it) |
| Upscaler size hold | in code, off by default |
| Diagnostics | off by default |

## Graphics Status

Inherited from RC3: wrong jersey cloth, skin tones, beards and logos in places. Open in this fork: hair behind the
glass (several attempts, PB1 off), root cause of the stale depth clear value (K6 is a workaround). Upscaling via
DLSS; the game's own FSR 3 path remains available with `KYTY_DLSS=0`.

## Audio Status

Own stereo downmix and gain stage. Open: the volume seems to rise during a match (reported, not yet examined).
Controller speaker: set the in-game controller volume to 0 if the rink is too loud.

## Controller Support

Upstream SDL controller support, unchanged. Tested only with an Xbox Elite Series 2 controller. The shipped config
turns off SDL GameInput (`SDL_JOYSTICK_GAMEINPUT=0`). Connect the controller before the start.

## Performance & Stability

Test conditions for every statement: Ryzen 7 9800X3D, RTX 5080, 64 GB, Windows 11, 4K window, DLSS at scale
0.6667, frame generation on, the shipped config, game 01.003.001.

- The game runs at its own 60 fps in matches and 30 fps in cut scenes; frame generation doubles the output.
- **Main problem:** a match is either good or bad, decided while it loads. In bad matches the emulator reads GPU
  memory back 2.5–3.5 times as often and waits each time (seen in 5 measured bad matches). Ruled out by separate
  tests: background load, the emulator's shader cache, the NVIDIA driver and its cache, the builds since 2026-12-02.
- Measured numbers (e.g. 1% low) are used only to compare builds on this machine; the player's judgement decides.
  Example of why: a match with a 1% low of 50.4 fps still felt bad.
- A build without the recipe (other compiler, no PGO/AVX2) measured a 1% low of 38.6 vs 53–56 fps for the official
  RC3 on 2026-11-09 and had audio errors and a GPU crash: always use the recipe.
- Occasional stops of about 2.4 s after a Streamline timeout.

## Recent Changes

- 2026-12-23: release v0.1.2 (same exe as v0.1.0): game patch ED7d.
- 2026-12-21: game patch ED7d replaces ED7c (G2 set to the new rating; drafted prospects keep edits).
- 2026-12-20: release v0.1.1 (same exe as v0.1.0): game patches CAP1, ED1, ED7c.
- 2026-12-09: repository documentation (this file, CHANGELOG, UPSTREAM, AGENTS, BUILDING, TESTING).
- 2026-12-08: release v0.1.0; release build without local paths in the binary; README for the public fork.
- 2026-12-06/07: mod layer MOD1 and MOD3.
- 2026-12-05: GR5 reverted; earlier GR3 and GR4 reverted.

## Known Issues

1. Good or bad match, decided at load (see Performance & Stability). Cause unknown, suspected wrong sharing of a
   memory page.
2. Hair behind the glass looks wrong.
3. Stutter in some screen-by-screen cut scenes.
4. Stale depth clear value (worked around by K6).
5. Stops of about 2.4 s after a Streamline timeout.
6. Volume seems to rise during a match (unverified).
7. On-screen keyboard is German / QWERTZ only.
8. Inherited RC3 issues: cloth, skin, beards, logos; rare GPU device loss; a restart right after closing can fail
   with "could not reserve 13824 MB" (wait a moment).
9. Online modes do not work.

## Open Tasks

- Find the cause of bad matches (GPU memory read-backs).
- Check ideas from Faceoff v0.55 (display thread priority, less work in the draw thread) and port as code where useful.
- Hair behind the glass, cut-scene stutter, Streamline timeout stops.
- Root cause of the depth clear value.

## Paused Tasks

- Unlocking the limited player editor in Franchise mode (memory patch) – not started in code.
- Removing in-match cut scenes, importing music from older NHL titles – ideas only.
- Input-lag investigation – closed on 2026-12-05 without a change.

## Dependencies

| Dependency | Version | Where |
|---|---|---|
| clang-cl / lld-link | 19.1.5 (required for the PGO profile) | build |
| CMake, Ninja | as shipped with Visual Studio 2022 Build Tools or newer | build |
| Vulkan SDK | 1.4.x (1.4.363.0 used) | build |
| NVIDIA DLSS SDK | 310.9.16 | build (`DLSS_SDK_DIR`) and runtime DLL, not distributed |
| NVIDIA Streamline | 2.14.16 | build (`STREAMLINE_SDK_DIR`) and runtime DLLs, not distributed |
| 3rd-party libraries | unchanged from upstream | `3rdparty/` |
| Runtime | Windows 10/11 x64, AVX2 CPU, VC++ Redistributable x64, WebView2 | user machine |

## Build & Test Status

- **Build:** release build of `a846b8c1` with the recipe in [docs/BUILDING.md](docs/BUILDING.md) succeeded on
  2026-12-08 (locally checked). The binary contains no local paths of the build machine (locally checked).
- **CI:** none. The inherited workflow only runs on pushes to `opt/nhl27-fixes` or by hand; it has never run here.
- **Unit tests:** the `tests/` suite (including `FrameGenTests.cpp`) has no recorded run for this fork. Status: unverified.
- **Play tests:** every build used is played by a human on the test machine; v0.1.0 (exe `7cdd54948933…`) was
  play-tested on 2026-12-08. Procedure in [docs/TESTING.md](docs/TESTING.md).

## Development Decisions

- RC3 stays the base because it gave the best pacing on the test machine. Upstream changes are ported one by one,
  never merged or rebased wholesale.
- One change per test match, a table of expected outcomes before the test, revert what makes matches worse.
- The game keeps its own 60/30 fps; more output frames come only from frame generation.
- The player's judgement counts over measured numbers.
- No NVIDIA binaries, no game data, no keys in the repository or the release.
- Released binaries are built without local paths (`-ffile-prefix-map`, `/PDBALTPATH`).

## Next Steps

1. Port the Faceoff v0.55 ideas on thread priority and draw-thread work as separate, switchable changes and test
   them one at a time.
2. Continue the bad-match investigation (memory page sharing).
3. Bug reports: GitHub issues are enabled since 2026-12-09.
