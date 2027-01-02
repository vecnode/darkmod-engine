# Local tests

This repository has no hosted CI. Tests are run locally, on purpose, with CTest.

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
ctest --test-dir build/windows -C Release --output-on-failure
```

With CMake 3.21 or newer the same run is available through the Windows presets:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-release --parallel
ctest --preset windows-release-tests
```

A single test:

```powershell
ctest --test-dir build/windows -C Release -R darkmod.unit --output-on-failure
ctest --test-dir build/windows -C Release -R darkmod.runTests --output-on-failure
```

On a single-config generator the `-C Release` argument is simply omitted.
CTest registration is enabled by the standard `BUILD_TESTING` option, which
defaults to ON. Set `-DBUILD_TESTING=OFF` to build without the test targets.

## The test entries

| Test | What runs | Needs |
|---|---|---|
| `darkmod.unit` | `build/.../darkmod_tests`, a standalone doctest executable built from `tests/standalone/`. | Nothing but the build. No window, GPU, audio, or game assets. |
| `darkmod.runTests` | The engine's in-game doctest suite, launched from `GAME_DIR` with `+runTestsAndExit`. | The normal runtime in `GAME_DIR`, `COPY_EXE=ON` (the default), a display and OpenGL. |
| `darkmod.smoke.map` | A scripted launch: load one map, render 60 frames, reload GLSL programs and declarations, take a screenshot, render 20 more, quit. | A local runtime with the `newjob` FM; registered only when that FM is present. |
| `darkmod.smoke.taa` | The same scripted launch with `r_taa 1`, exercising the experimental TAA pass. | Same as `darkmod.smoke.map`. |
| `darkmod.golden.map` | The same smoke run, then a tolerant pixel comparison against a baseline JPEG with `darkmod_image_diff`. | Same runtime, plus `DARKMOD_GOLDEN_BASELINE` pointing at a local baseline image. |

`darkmod.runTests` launches `darkmod.x64` exactly as a player would, then runs
the existing doctest cases and exits. The `runTestsAndExit` console command
is the same runner as the long-standing `runTests`, but it sets the process
exit status to 1 when a test fails, which is what CTest reads. `runTests`
itself still returns to the game.

The engine test uses the executable that the build copies into `GAME_DIR`
because, on Windows, the engine resolves its base path from the executable's
directory. Run `ctest` after the build so that the copy exists.

## Scripted smoke run

`tests/engine_smoke.cmake` launches the engine with:

```text
+set r_fullscreen 0 +map <map> +wait 60 +reloadGLSLprograms +wait 5
+reloadDecls all +wait 5 +screenshot 1280 720 +wait 20 +quit
```

It requires exit status 0 and a new file in `screenshots/`. This proves the
runtime path from map load through a shader and material reload to a rendered
frame works. The default map is
`prologue9`, the starting map of the local `newjob` FM; change it with
`-DDARKMOD_SMOKE_MAP=<map>` or by editing the cache entry. The screenshot
has the game's usual date/view-position name; this is a smoke check, not a
pixel comparison. The optional golden entry adds the pixel comparison.
Screenshots request a fixed 1280x720 size: without it the window-manager
client area can change between runs (the framebuffer size differs), which
would make a golden comparison fail on dimensions alone.

The reload commands themselves are documented in [HOT_RELOAD.md](HOT_RELOAD.md).
TAA's first cut and its limits are described in [TAA_PLAN.md](TAA_PLAN.md).

The output of the in-engine suite goes through the game console and therefore
into `Darkmod.log` in the runtime directory, not to the CTest console. Use the
log for assertion details when the test fails.

## Golden-image comparison

`darkmod_image_diff` (source in `tests/golden/image_diff.cpp`, built only for
tests) decodes two JPEGs and reports the mean absolute channel difference,
the percentage of pixels whose worst channel differs by more than 16, and the
largest channel difference. It accepts the pair when both thresholds hold.

The baseline is deliberately **not committed**: it is a rendered frame using
official game assets, so each machine keeps its own under `GAME_DIR`. To make
one:

1. Run `ctest --preset windows-release-tests -R darkmod.smoke.map` and copy the
   newest file from `runtime/screenshots/` to, say,
   `runtime/tests/golden/smoke_map.jpg`.
2. Configure once with the absolute baseline path:
   `cmake --preset windows-x64 -DDARKMOD_GOLDEN_BASELINE=C:/.../smoke_map.jpg`.
3. Run `ctest --preset windows-release-tests -R darkmod.golden.map
   --output-on-failure`.

The defaults are `DARKMOD_GOLDEN_MAX_MAE=2.0` and
`DARKMOD_GOLDEN_MAX_BAD_FRACTION=0.01` (one percent of pixels over the
per-channel threshold 16). Tune those two cache variables for the machine's
GPU/driver if a legitimate render differs slightly. A dimension mismatch, an
unreadable JPEG or a missing baseline is an error (not a silently skipped
comparison).

The check runs only when `DARKMOD_GOLDEN_BASELINE` exists at configure time;
otherwise the entry is not registered. The `darkmod.smoke.taa` entry is not
golden-compared because its temporal accumulation depends on timing.

## Standalone tests for pure logic

Pure code can be tested without initialising the engine. The first example is
`tests/standalone/CampaignPlan_tests.cpp`, which covers `CampaignPlan` from
`game/Missions/CampaignPlan.h`. `TaaJitter_tests.cpp` pins the Halton(2,3)
subpixel sequence used by the TAA projection jitter. `CampaignPlan` owns the campaign progression rules
(current mission index, next mission available, multi-map missions) and has no
idTech headers. `CMissionManager` keeps the file parsing, logging, and the save
field, and delegates those rules to the plan.

To add a case:

1. Put the code under test in a file that includes no engine headers (a plain
   C++ type in `game/...` is fine; the test target only compiles what it names).
2. Add a `TEST_CASE` in `tests/standalone/`.
3. Add the source file to the `darkmod_tests` target in `CMakeLists.txt`.

`tests/standalone/` is removed from the engine source list in
`CMakeLists.txt`, so its `main` never collides with the game entry point.

To add an engine-dependent test (renderer helpers, image compression, shader
program handling, ...), add a doctest `TEST_CASE` next to the existing ones.
It is picked up by `darkmod.runTests` and the interactive `runTests` command
without any registration. Engine-dependent tests need the launched engine;
they do not belong in the standalone executable.

## What this is not

- It is not a hosted workflow. No GitHub Actions, AppVeyor, or scheduled job
  is added; the no-CI policy in `AGENTS.md` stands.
- It is not a golden-image regression suite yet. `darkmod.smoke.map` records
  and exercises a session, but it does not compare pixels against a baseline.

## Where to look

- `tests/TestRun.cpp` — the in-game `runTests` / `runTestsAndExit` commands.
- `tests/standalone/` — the standalone doctest executable.
- `CMakeLists.txt` — CTest registration (`BUILD_TESTING`, `darkmod.unit`,
  `darkmod.runTests`).
