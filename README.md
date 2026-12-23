# nhl27-pc-rc3-plus

**Status: published, experimental, in development.** Latest release: [v0.1.2](https://github.com/Bobic1983/nhl27-pc-rc3-plus/releases/tag/v0.1.2) (23 December 2026).
See [PROJECT_STATUS.md](PROJECT_STATUS.md) for the detailed state and [CHANGELOG.md](CHANGELOG.md) for the history.

A personal fork of **Matus Riedl's NHL 27 Enhanced** build of the KytyPS5 emulator, based on his release
**RC3** (tag `nhl27-enhanced-rc3`, commit `56d4f8b3`, 1 November 2026). It runs **EA Sports NHL 27**
(PPSA34063, v01.003.001) on Windows PCs.

> [!IMPORTANT]
> **All the heavy lifting was done by [Matus Riedl](https://github.com/MatusRiedl).** His project, now called
> **Faceoff** ([MatusRiedl/nhl27-pc-faceoff](https://github.com/MatusRiedl/nhl27-pc-faceoff)), is what got
> NHL 27 playable on PC: pacing, GPU synchronization, FSR 3 / DLSS integration, the PGO build recipe and much
> more. This fork only adds a few things on top of his RC3, and several of them are ports of his later work.
> If you just want to play, **use his current Faceoff release first.** Please support his work.

> [!NOTE]
> This is an independent, unofficial project. It is not affiliated with, endorsed by or sponsored by
> Electronic Arts / EA Sports, the NHL, Sony Interactive Entertainment / PlayStation or NVIDIA. All trademarks
> belong to their owners. No game files, extracted game assets, firmware or keys are included. Use only a game
> dump you made yourself from a game you own.

## Purpose of this fork

On the test machine below RC3 gave the most even frame pacing of all builds tried, so it became the base for
personal experiments: audio, DLSS frame generation and a file mod layer. Later Faceoff releases have many
improvements this fork does not have. Everything here is shared in case it is useful to Matus or anyone else.

**Tested only on:** Ryzen 7 9800X3D, RTX 5080, 64 GB RAM, Windows 11, 4K output, Xbox controller, game version
01.003.001. Nothing else has been tested. Full game compatibility and stability are **not** claimed.

## What is different from RC3

Switches go into `cfgGlobal.json` under `emu.env`. The shipped `tools/nhl27/cfgGlobal.json` has the tested
values. "Port" means the change was taken over from Matus Riedl's later Faceoff work; the commit is named in
[CHANGELOG.md](CHANGELOG.md) and [UPSTREAM.md](UPSTREAM.md).

| Area | Change | Origin | Switches | Status |
|---|---|---|---|---|
| Audio | Own 7.1 to stereo downmix (commentary at full level on both sides instead of -16.5 dB), master gain with a soft limiter | this fork | `KYTY_AUDIO_DOWNMIX` (0 = as RC3, 1 = stereo devices only, 2 = always), `KYTY_AUDIO_GAIN_DB`, `KYTY_AUDIO_CENTER_DB`, `KYTY_AUDIO_SURROUND_DB`, `KYTY_AUDIO_LFE_DB` | in daily use |
| Upscaling | NVIDIA DLSS Super Resolution in place of the game's FSR 3 | DLSS bridge from the Faceoff history (duy64, Matus Riedl), adapted | `KYTY_DLSS=1`, `KYTY_DLSS_QUALITY`, `KYTY_DLSS_KEEP`, `KYTY_NHL_RES_SCALE` | in daily use |
| Frame generation | DLSS Frame Generation through NVIDIA Streamline 2.14.16. The game itself stays at 60/30 fps | this fork | `KYTY_DLSSG=1`, `KYTY_DLSSG_FRAMES` (1 to 3 generated frames) | **experimental**, in daily use |
| Mod layer | Files in a folder that mirrors `/app0` are read before the game dump. The dump stays untouched | this fork | `KYTY_MOD_DIR` (empty = off) | **experimental** |
| Pipeline cache | Pipeline store: last session's pipelines are built at start-up | port | – | in daily use |
| Rendering fixes | CP copies and fills reach every overlapping image; formatted reads cover the whole GPU-written image; metadata clears only for proven whole-surface fills | ports | `KYTY_FORMATTED_READ_WHOLE` | in daily use |
| Rendering fixes | Reverse-Z depth clear fix for the player card; stricter stencil plane matching; hair composite change (off in the shipped config) | this fork | `KYTY_NHL_K6`, `KYTY_NHL27_STENCIL_STRICT`, `KYTY_NHL_PB1` | K6 / stencil in use, PB1 **experimental** |
| Threads | GPU stage threads may use both logical CPUs of their core | port | `KYTY_GPU_THREAD_PIN` (`core` default, `hard` = as RC3) | in daily use |
| Labels | Labels on pages without GPU-written bytes count as CPU writes | port | `KYTY_NHL_GR1` | in daily use |
| Hangs | A spin lock yields the core after a short spin (fixed 1–2.6 s stalls with many faulting guest threads); the idle execution thread can be woken directly for urgent commands | this fork | `KYTY_URGENT_WAKE` (off in the shipped config) | spin-lock change in use |
| Window | Leaving fullscreen opens a centered window at 2/3 size | this fork | – | in use |
| On-screen keyboard | Larger keyboard with scaled text. **Labels are German and the layout is QWERTZ** | this fork | – | in use |
| Online prompts | Optional local answers to PSN status queries; nothing is sent anywhere | this fork | `KYTY_NP_MODE`, `KYTY_NP_NAME` | optional |
| Mouse | Optional mouse use in menus | this fork | `KYTY_MOUSE_MENU=1` | optional |

Diagnostics (off unless switched on, no change in behaviour): per-frame draw counts (`KYTY_NHL_CNT`), a
sampling profile of the execution thread (`KYTY_NHL_P60`), GPU timing of hitches (`KYTY_PERF_GPU_TIMING=4`),
hitch reasons (`NHL27HITCHWHY`, from Faceoff v0.20.1), latency lines from Reflex (`NHL27LAT`), texture cache
counters, raised frame dump limits.

Tried and reverted (still in the history): `GR3` late flip, `GR4` free thread, `GR5` skip cleared depth upload
(all ports of Faceoff v0.50). On this machine they made matches worse; this says nothing about Faceoff itself.

A game patch file `tools/nhl27/patches/nhl27-no-login-message.json` removes the "sign-in required" message box
that appears because the emulator has no PSN connection. Online play does not work and is not a goal.
The same file also unlocks the in-game player and team editor in Franchise mode (ED1) and keeps ratings changed there
from falling back at the end of the season, for skaters and goalies, also for drafted prospects at the pre-season (ED7d), and it prevents a crash at the Franchise
year end when the game misses a junior player record (CAP1). All three were tested on PC; long franchises
over several seasons are not tested yet. Switch a patch off with `"enabled": false`.

## Supported features

What has been played on the test machine with this fork's builds (v0.1.0 confirmed by a play test on
8 December 2026): boot, menus, Play Now matches, Franchise mode
(create, simulate, save, load), saves in the same format as on the console, DLSS Super Resolution and DLSS
frame generation, Xbox controller. Everything else is untested. Online modes do not work.

## Known problems

- **Some matches are good, some are bad, and it is decided while the match loads.** In bad matches the
  emulator reads GPU memory back 2.5 to 3.5 times as often and waits each time. Cause unknown (suspected:
  wrong sharing of a memory page). Not caused by background load, the shader cache, the driver or the
  changes in this fork since 2 December 2026 (each checked separately).
- Hair can look wrong behind the glass, some screen-by-screen cut scenes stutter, short stops of about
  2.4 s can happen after a Streamline timeout.
- The depth clear value problem behind the broken player card is worked around (`KYTY_NHL_K6`), its root cause
  is open.
- All known problems of RC3 (jersey cloth, skin tones, beards, logos) are still there.
- More in [PROJECT_STATUS.md](PROJECT_STATUS.md#known-issues).

## System requirements

As for Matus' RC3: Windows 10/11 x64, a CPU with **AVX2**, about 14 GB of free RAM, about 10 GB of VRAM at
1440p, the Visual C++ Redistributable x64 and WebView2. DLSS needs an NVIDIA RTX card, frame generation an
RTX 40 or newer. Only the configuration under "Tested only on" above has been tried.

## Download and installation

1. Get Matus' RC3 or a Faceoff release and read his instructions first (requirements, controller, folders).
2. Download `nhl27-pc-rc3-plus-v0.1.2.zip` from the [release page](https://github.com/Bobic1983/nhl27-pc-rc3-plus/releases/tag/v0.1.2)
   and unpack it into a new folder (not under "Program Files").
3. **DLSS and frame generation need NVIDIA's DLLs, which are not included** (NVIDIA license). Copy
   `nvngx_dlss.dll` from the [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS) (v310.9.16 was used) and
   `sl.interposer.dll`, `sl.common.dll`, `sl.dlss_g.dll`, `sl.pcl.dll`, `sl.reflex.dll`, `nvngx_dlssg.dll` from the
   [NVIDIA Streamline](https://github.com/NVIDIA-RTX/Streamline) 2.14.16 release (production `bin/x64`) next to
   `kyty_emulator.exe`. Without them set `KYTY_DLSS` and `KYTY_DLSSG` to `0`.
4. Connect the controller, then start `Play-NHL27.cmd`. The first start asks for the game folder (the one with
   `eboot.bin`).

## Configuration

`cfgGlobal.json` next to the emulator. The release ships the tested file (same as `tools/nhl27/cfgGlobal.json`).
Change one switch at a time and keep a copy of the working file. The switches of this fork are in the table above;
all other `KYTY_*` switches are Matus' and are described in his documentation (`docs/nhl27-enhanced.md`,
`docs/claude-nhl27.md`).

## Building

Same recipe as Matus' release: clang-cl **19.1.5**, Ninja, Release, IPO, AVX2 and PGO with
`tools/pgo/nhl27-clang19.profdata`. Builds with another compiler or without PGO/AVX2 ran clearly worse here.
Full instructions: [docs/BUILDING.md](docs/BUILDING.md). Test procedure: [docs/TESTING.md](docs/TESTING.md).

## Bug reports and support

This is a personal project with no support promise. Report problems of this fork in the
[issues](https://github.com/Bobic1983/nhl27-pc-rc3-plus/issues) with your hardware, driver, `cfgGlobal.json` changes
and the `play_log.txt` of the session. Problems that also happen with Faceoff belong to [Matus' project](https://github.com/MatusRiedl/nhl27-pc-faceoff);
please do not report problems of this fork there.

## Credits

- **[Matus Riedl](https://github.com/MatusRiedl)**: NHL 27 Enhanced / Faceoff, the base of this fork and the
  source of the ported fixes.
- [duy64](https://github.com/duy64): DLSS and XeSS upscaler bridges in the Faceoff history (commit `bf818159`).
- [duy64/KytyPS5-nhl](https://github.com/duy64/KytyPS5-nhl) and
  [pengui07/KytyPS5-nhl](https://github.com/pengui07/KytyPS5-nhl): the NHL forks before it (lighting fix by Cryan,
  commentary audio, shader recompiler work). Their README is kept in `docs/README-kytyps5-nhl.md`.
- [KytyPS5](https://github.com/KytyPS5/KytyPS5) and the original Kyty by InoriRus.
- Changes in this fork: [Bobic1983](https://github.com/Bobic1983), written with Claude (Anthropic).

## License

GPL-2.0, like the projects it is based on (see `LICENSE`, unchanged from upstream). Third-party licenses are in
`3rdparty/` and in the release under `licenses/`. NVIDIA DLSS and Streamline are under NVIDIA's own licenses and
are not distributed here.
