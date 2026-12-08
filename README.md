# nhl27-pc-rc3-plus

A personal fork of **Matus Riedl's NHL 27 Enhanced** build of the KytyPS5 emulator, based on his release
**RC3** (tag `nhl27-enhanced-rc3`, 1 November 2026). It runs **EA Sports NHL 27** (PPSA34063, v01.003.001)
on Windows PCs.

> [!IMPORTANT]
> **All the heavy lifting was done by [Matus Riedl](https://github.com/MatusRiedl).** His project, now called
> **Faceoff** ([MatusRiedl/nhl27-pc-faceoff](https://github.com/MatusRiedl/nhl27-pc-faceoff)), is what got
> NHL 27 playable on PC: pacing, GPU synchronization, FSR 3 / DLSS integration, the PGO build recipe and much
> more. This fork only adds a few things on top of his RC3, and several of them are ports of his later work.
> If you just want to play, **use his current Faceoff release first.** Please support his work.

> [!NOTE]
> Not affiliated with Sony Interactive Entertainment, PlayStation, Electronic Arts or NVIDIA.
> No game files, firmware or keys are included. Use only a game dump you made yourself from a game you own.

## Why RC3?

On the test machine below RC3 gave the most even frame pacing of all builds tried, so it became the base for
personal experiments (audio, DLSS frame generation, a file mod layer). Later Faceoff releases have many
improvements this fork does not have. Everything here is shared in case it is useful to Matus or anyone else.

Tested only on: Ryzen 7 9800X3D, RTX 5080, 64 GB RAM, Windows 11, 4K output, Xbox controller.
Nothing else has been tested.

## What is different from RC3

Features (switches go into `cfgGlobal.json` under `emu.env`; the shipped `tools/nhl27/cfgGlobal.json` has the
tested values):

| Area | Change | Switches |
|---|---|---|
| Audio | Own 7.1 to stereo downmix (commentary at full level on both sides instead of -16.5 dB), master gain with a soft limiter | `KYTY_AUDIO_DOWNMIX` (0 = as RC3, 1 = stereo devices only, 2 = always), `KYTY_AUDIO_GAIN_DB`, `KYTY_AUDIO_CENTER_DB`, `KYTY_AUDIO_SURROUND_DB`, `KYTY_AUDIO_LFE_DB` |
| Upscaling | NVIDIA DLSS Super Resolution in place of the game's FSR 3 (bridge taken from Faceoff) | `KYTY_DLSS=1`, `KYTY_DLSS_QUALITY`, `KYTY_DLSS_KEEP`, `KYTY_NHL_RES_SCALE` |
| Frame generation | DLSS Frame Generation through NVIDIA Streamline 2.14.16. The game itself stays at 60/30 fps | `KYTY_DLSSG=1`, `KYTY_DLSSG_FRAMES` (1 to 3 generated frames) |
| Mod layer | Files in a folder that mirrors `/app0` are read before the game dump. The dump stays untouched | `KYTY_MOD_DIR` (empty = off) |
| Pipeline cache | Pipeline store from Faceoff | – |
| Rendering fixes | Reverse-Z depth clear fix for the player card (`KYTY_NHL_K6`), CP copies and fills reach every overlapping image (port of Faceoff `44be19d5`), formatted reads cover the whole GPU-written image (port of `a62c9659`), stricter stencil plane matching (`KYTY_NHL27_STENCIL_STRICT`), hair composite change (`KYTY_NHL_PB1`, off in the shipped config) | see left |
| Threads | GPU stage threads may use both logical CPUs of their core (port of Faceoff v0.50) | `KYTY_GPU_THREAD_PIN` (`core` default, `hard` = as RC3) |
| Labels | Labels on pages without GPU-written bytes count as CPU writes (port of Faceoff v0.50) | `KYTY_NHL_GR1` |
| Hangs | The idle execution thread is woken directly for urgent commands | `KYTY_URGENT_WAKE` |
| Window | Leaving fullscreen opens a centered window at 2/3 size | – |
| On-screen keyboard | Larger keyboard with scaled text. **Labels are German and the layout is QWERTZ** | – |
| Online prompts | Optional local answers to PSN status queries; nothing is sent anywhere | `KYTY_NP_MODE`, `KYTY_NP_NAME` |
| Mouse | Optional mouse use in menus | `KYTY_MOUSE_MENU=1` |

Diagnostics (off unless switched on, no change in behaviour): per-frame draw counts (`KYTY_NHL_CNT`), a
sampling profile of the execution thread (`KYTY_NHL_P60`), GPU timing of hitches (`KYTY_PERF_GPU_TIMING=4`),
latency lines from Reflex (`NHL27LAT`), texture cache counters, frame dump limits raised.

Tried and reverted (still in the history): `GR3` late flip, `GR4` free thread, `GR5` skip cleared depth upload.
On this machine they made matches worse.

A game patch file `tools/nhl27/patches/nhl27-no-login-message.json` removes the "sign-in required" message box
that appears because the emulator has no PSN connection. Online play does not work and is not a goal.

## Known problems

- **Some matches are good, some are bad, and it is decided while the match loads.** In bad matches the
  emulator reads GPU memory back 2.5 to 3.5 times as often and waits each time. Cause unknown (suspected:
  wrong sharing of a memory page).
- Hair can look wrong behind the glass, some screen-by-screen cut scenes stutter, short stops of about
  2.4 s can happen after a Streamline timeout.
- All known problems of RC3 (jersey cloth, skin tones, logos) are still there.

## Using the release build

1. Get Matus' RC3 or a Faceoff release and read his instructions first (requirements, controller, folders).
2. Unpack this release into a new folder (not under "Program Files").
3. **DLSS and frame generation need NVIDIA's DLLs, which are not included** (NVIDIA license). Copy
   `nvngx_dlss.dll` from the [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS) (v310.9.16 was used) and
   `sl.interposer.dll`, `sl.common.dll`, `sl.dlss_g.dll`, `sl.pcl.dll`, `sl.reflex.dll`, `nvngx_dlssg.dll` from the
   [NVIDIA Streamline](https://github.com/NVIDIA-RTX/Streamline) 2.14.16 release (production `bin/x64`) next to
   `kyty_emulator.exe`. Without them set `KYTY_DLSS` and `KYTY_DLSSG` to `0`. Frame generation needs an RTX 40
   or newer card.
4. Start `Play-NHL27.cmd`. The first start asks for the game folder (the one with `eboot.bin`).

## Building

Same recipe as Matus' release (see `tools/pgo/README.md`): clang-cl **19.1.5**, Ninja, Release, IPO, AVX2 and
PGO with `tools/pgo/nhl27-clang19.profdata`. Builds with another compiler or without PGO/AVX2 ran clearly worse
here.

```
cmake -S . -B _Build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON ^
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_LINKER=lld-link -DKYTY_BUILD_LAUNCHER=OFF ^
  -DKYTY_ARCH_AVX2=ON -DKYTY_PGO=use -DKYTY_PGO_PROFILE=tools/pgo/nhl27-clang19.profdata -DKYTY_PGO_PROFILE_COMPILER=19.1.5 ^
  -DKYTY_ENABLE_DLSS=ON -DDLSS_SDK_DIR=<DLSS SDK> -DKYTY_ENABLE_DLSSG=ON -DSTREAMLINE_SDK_DIR=<Streamline SDK>
cmake --build _Build/release --target kyty_emulator
```

The DLSS and Streamline SDKs are not part of this repository; download them from NVIDIA.

## Credits

- **[Matus Riedl](https://github.com/MatusRiedl)**: NHL 27 Enhanced / Faceoff, the base of this fork and the
  source of the ported fixes.
- [duy64/KytyPS5-nhl](https://github.com/duy64/KytyPS5-nhl) and
  [pengui07/KytyPS5-nhl](https://github.com/pengui07/KytyPS5-nhl): the NHL forks before it (lighting fix by Cryan,
  commentary audio, shader recompiler work). Their README is kept in `docs/README-kytyps5-nhl.md`.
- [KytyPS5](https://github.com/KytyPS5/KytyPS5) and the original Kyty by InoriRus.
- Changes in this fork: [Bobic1983](https://github.com/Bobic1983), written with Claude (Anthropic).

## License

GPL-2.0, like the projects it is based on (see `LICENSE`). Third-party licenses are in `3rdparty/` and in the
release under `licenses/`. NVIDIA DLSS and Streamline are under NVIDIA's own licenses and are not distributed here.
