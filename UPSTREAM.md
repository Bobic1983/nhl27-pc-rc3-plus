# Upstream

Links: [README.md](README.md) · [CHANGELOG.md](CHANGELOG.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## Relationship

| | |
|---|---|
| Upstream | [MatusRiedl/nhl27-pc-faceoff](https://github.com/MatusRiedl/nhl27-pc-faceoff), branch `nhl27-enhanced` |
| Base | tag `nhl27-enhanced-rc3`, commit `56d4f8b380deb2cf51ba7a40d1dce59123dcd805` (2026-11-01) |
| Strategy | no merges or rebases of upstream; single upstream commits are ported by hand |
| License | GPL-2.0 on both sides; `LICENSE` is unchanged |

Nothing from this fork has been taken over by upstream as far as the public history shows. Upstream fixed the broken
player card with its own change (Faceoff v0.50, `984f7455`); this fork uses its own workaround (K6).

## Ported upstream commits

| Fork commit | Upstream commit | Upstream version | Content | State |
|---|---|---|---|---|
| `a63cb3d0` | `cf086c08`, `d3159525` | v0.20.0 | pipeline store, first-use pipeline log | kept |
| `abdbc0a7` | `bf818159` (duy64), `14a66864`, `3ca649e7` | v0.20.0 / v0.20.1 | DLSS and XeSS bridges, guest region 0 reserved before CUDA warm-up; DLSS bridge adapted | kept |
| `abdbc0a7` | Faceoff v0.20.1 | v0.20.1 | `NHL27HITCHWHY` hitch reasons | kept |
| `abdbc0a7` | `4fa0efd7` | v0.40.0 | metadata clears only for proven whole-surface fills (M1) | kept |
| `abdbc0a7` | Faceoff v0.40.0 | v0.40.0 | upscaler size hold (off by default here) | kept |
| `feec46a2` | `44be19d5` | v0.20.0 | CP copies and fills reach every overlapping image (K1) | kept |
| `38100792` | `a62c9659` | v0.20.0 | formatted reads cover the whole GPU-written image (K2) | kept |
| `179bf3f1` | `ff51e03d` | v0.50.0 | labels without GPU-written bytes count as CPU writes (GR1) | kept |
| `7a5c0b1d` | `984f7455`, `aabe6b05` | v0.50.0 | stage threads on both logical CPUs of a core (GR2) | kept |
| `37b90098` | `984f7455` | v0.50.0 | late flip at once (GR3) | reverted in `1cad1710` |
| `4144d6f6` | `984f7455` | v0.50.0 | free on helper thread (GR4) | reverted in `6b015e85` |
| `9086a323` | `ff51e03d` | v0.50.0 | skip cleared depth upload (GR5) | reverted in `2b703125` |

"Upstream version" is the oldest upstream tag that contains the commit (`git tag --contains`).

## Porting a change (guide)

1. `git fetch origin --tags` (remote `origin` = upstream, `fork` = this repository).
2. Read the upstream commit; take over the idea and the code needed for it, not unrelated changes.
3. Port it as **one commit** on `main`, behind an environment switch where possible (`KYTY_…=0` = old behaviour).
4. Commit message: short tag, what it does, the switch, and `port of <upstream version> <commit>`. Name the upstream
   author in the commit message when it is not Matus Riedl.
5. Mark the source in a code comment at the changed place (`// <TAG> (port of Faceoff vX.Y <commit>)`).
6. Build with the recipe, test in a match (one change per match), then add a CHANGELOG entry marked **[port]**.
   If it makes matches worse, `git revert` it and keep both commits in the history.
7. Never copy binaries or files from upstream releases into this repository.

## Rebasing onto a newer upstream (not planned)

A move to a newer Faceoff base would be a new line of development, not a merge: start a branch from the upstream
tag, re-apply this fork's own changes one by one in the order of CHANGELOG, skip ports that upstream already
contains, and play-test each step. Keep `main` on RC3 until the new line is play-tested.
