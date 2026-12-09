# Testing nhl27-pc-rc3-plus

Back to [README](../README.md) · [Project status](../PROJECT_STATUS.md)

There is no automated test gate for this fork. A change counts as confirmed only after a human play test.

## Unit tests

The upstream test suite is in `tests/` (plus `tests/FrameGenTests.cpp` from this fork). Build the test target of
the same build directory and run it with `ctest`. No run of the suite is recorded for this fork yet; record the
result in PROJECT_STATUS when it is run.

## Play test (the procedure used for every build)

Conditions to write down with every result: CPU, GPU, driver version, Windows version, output resolution,
`cfgGlobal.json` (or its hash), exe hash, game version (01.003.001).

1. **One change per test.** Compare against the last confirmed build with the same config.
2. **Before the test**, write a short table of outcomes: "if A happens, it means …; if B, …".
3. Start through `Play-NHL27.cmd` (not `kyty_emulator.exe` directly, or the NHL settings are missing). Controller
   connected before the start. Do not start a second emulator at the same time.
4. Play at least one full match (Play Now or Franchise). Note: smoothness by feel, hitches, freezes, visual errors,
   audio. A match can be bad from the moment it loads for reasons not related to the change; play a second match
   before judging.
5. After a crash or freeze, save `play_log.txt` at once (the next start renames it and later overwrites it).
6. After a hard kill, rename the `_PipelineCache` folder before the next test: a damaged cache causes smears and
   worse frame times.
7. Franchise checks: simulate a few days, save, reload; the league should stay active (trades, messages, contracts).

## Measurements

The emulator can log frame timing (`NHL27FPS` lines) and, when switched on, hitch reasons, GPU timing and
counters (see README, Diagnostics). Use numbers only to compare builds under the same conditions on the same
machine; always report them with those conditions. The player's judgement decides whether a build is better.
