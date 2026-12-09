# AGENTS.md

Hand-over notes for developers and coding agents working on this fork. Read [PROJECT_STATUS.md](PROJECT_STATUS.md)
first, then [UPSTREAM.md](UPSTREAM.md).

## Repository

- Default branch `main`. Base: Matus Riedl's RC3 (`nhl27-enhanced-rc3`, `56d4f8b3`). Remotes in a typical clone:
  `fork` = this repository, `origin` = upstream (`MatusRiedl/nhl27-pc-faceoff`).
- Upstream is never merged or rebased into `main`. Upstream commits are ported one at a time (UPSTREAM.md).
- Releases are tagged `vX.Y.Z` and built locally with the recipe in [docs/BUILDING.md](docs/BUILDING.md).

## Rules for changes

1. One change per commit and per test match. New behaviour goes behind an environment switch read with
   `std::getenv` where possible; document the switch in a code comment and in README / CHANGELOG.
2. Before a play test, write down what each possible outcome means. Only a human play test confirms a change;
   builds, logs and measurements are local checks.
3. Changes that make matches worse are reverted with `git revert`, not removed from the history.
4. Mark ported code with a comment naming the upstream version and commit, and mark the CHANGELOG entry **[port]**.
   Never present upstream work as this fork's own, and never claim upstream took over a change without proof.
5. Keep `LICENSE`, the credits in README and the third-party licenses intact.
6. Public text (code comments, commit messages, docs) is English.

## Privacy and legal

- Never commit or release game files, extracted EA assets, firmware, keys, save games or mod data.
- Never commit or release NVIDIA DLSS / Streamline binaries or SDK files.
- No local paths, user names or host names in code, commit messages, docs or binaries. Release binaries are built
  with `-ffile-prefix-map` and `/PDBALTPATH:%_PDB%`; check the finished exe (`strings` / search for drive letters)
  before uploading.
- Commit author: the maintainer's GitHub noreply address.

## Build and test

- Build: [docs/BUILDING.md](docs/BUILDING.md). Only the clang-cl 19.1.5 + PGO + AVX2 + IPO recipe is supported;
  other builds measured clearly worse.
- Test: [docs/TESTING.md](docs/TESTING.md).
- The inherited CI workflow does not run for this fork; there is no automated test gate.

## Where things are

| Topic | Files |
|---|---|
| Frame generation | `src/graphics/presentation/fsr/frameGen*`, `src/common/processExit.h`, `tests/FrameGenTests.cpp` |
| DLSS / XeSS | `src/graphics/presentation/fsr/dlssBridge*`, `xessBridge*`, `nhl27Fsr3*` |
| Audio downmix | `src/libs/audio.cpp` |
| Mod layer | `src/kernel/fileSystem.*` |
| NP answers | `src/libs/network.cpp`, `src/libs/libNet.cpp` |
| Hang fixes | `src/graphics/host_gpu/regionManager.h` (D2n), `src/graphics/guest_gpu/graphicsRun.cpp` (urgent wake) |
| Texture / buffer cache fixes | `src/graphics/host_gpu/renderer/cache/*`, `renderDraw.cpp` (K6), `renderCompute.cpp` (M1) |
| Diagnostics | `src/common/hitchWhy.h`, `src/graphics/guest_gpu/d2i*`, `d2jDiag.h`, `nhl27Cnt.*` |
| Tested config | `tools/nhl27/cfgGlobal.json` |

## Documentation duties

When a change lands: update CHANGELOG (Unreleased), and PROJECT_STATUS where the state changes (known issues,
module status, Last Updated). Do not invent version numbers or dates; a version exists only once it is tagged.
