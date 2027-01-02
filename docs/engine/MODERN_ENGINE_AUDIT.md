# Modern-engine gap audit

Status: **audit only**. Nothing in engine source, build files, or configuration was changed.
Baseline: `main` at `57953e9af`, 2027-01-02. This is a static audit of the tree; it is not
a profile or a benchmark.

Companion documents: [MODERNIZATION_PROPOSAL.md](MODERNIZATION_PROPOSAL.md) looks at
refactoring seams inside the current design, and [CROSS_PLATFORM.md](CROSS_PLATFORM.md)
covers OS expansion. This audit asks a different question: relative to engines built in
the last few years, what looks old in darkmod, what would a player or developer actually
notice, and what is worth doing about it?

"Old" here is not the same as "wrong". The filter is this game: first-person stealth,
many dynamic lights, hand-built missions, a large existing mod/FM surface, and one
primary platform.

## Bottom line

Three things stand out:

1. **The feedback loop.** (Addressed on `modernization/roadmap`.) The original snapshot
   had 23 `TEST_CASE`s run from inside a launched game and no CTest wiring. A CTest
   harness, standalone tests, CMake presets and smoke runs now exist — see
   [TESTING.md](TESTING.md). Golden-image comparison and broader coverage remain.
2. **The shading model.** Materials are classic diffuse/bump/specular; there is no PBR
   material model and no temporal anti-aliasing. Those are the two most visible gaps
   versus recent engines.
3. **Reach.** The in-tree editor stack is a legacy Windows/MSVC-only tool set, and only
   Windows x64 is verified. (An earlier draft called shader/material reload missing; see
   the correction in item 2 below — the commands exist under different names.)

Most of what a 2025-era engine advertises — ECS, GPU-driven rendering, global
illumination, virtual texturing — is not worth its cost at this game's scale. Keep the
idTech 4 core; modernise the developer loop first, then a small number of renderer
features behind a seam.

## What is already modern enough

The engine is not a 2004 time capsule. Before listing gaps, the things that are already
in place and should be left alone:

| Already present | Evidence |
|---|---|
| C++17, CMake build, standard containers used at newer boundaries | [CMakeLists.txt:38](../../CMakeLists.txt#L38) |
| OpenGL 3.3 with GLSL 330 (not fixed-function-only) | [qgl.h:71](../../renderer/backend/qgl/qgl.h#L71), [GLSLProgram.cpp:422](../../renderer/backend/GLSLProgram.cpp#L422) |
| Real FBO pass pipeline: SSAO, bloom, tonemap, volumetric, shadow maps, stencil shadow volumes | `renderer/backend/stages/` (12 stages), `glprogs/` |
| Backend/frontend split with a GL loader; raw GL calls are concentrated in `renderer/backend` | `renderer/backend/qgl/` |
| GPU instancing (shadow-map pass), DDS and compressed textures | [ShadowMapStage.cpp:258](../../renderer/backend/stages/ShadowMapStage.cpp#L258), `renderer/resources/Image_*` |
| A job system | `idlib/ParallelJobList.*`; used by the renderer for light queries and image/program loading |
| Instrumentation | Tracy (`ENABLE_TRACY`, [CMakeLists.txt:46](../../CMakeLists.txt#L46)), RenderDoc helpers, GL debug callbacks |
| Unit-test framework | doctest, wired into the game as the `runTests` command ([tests/TestRun.cpp](../../tests/TestRun.cpp)) |
| Dynamic map reload from DarkRadiant | `reloadmap-diff` automation path, [Automation.cpp:448](../../game/gamesys/Automation.cpp#L448) |

So: "modern enough" means present and working, not equal to state of the art. The gaps
below are the next tier, not a rewrite list.

## Scorecard

| Area | Recent engines | darkmod today | Verdict |
|---|---|---|---|
| Shading model | Physically based BRDF, metalness/roughness | Classic `diffusemap` / `bumpmap` / `specularmap` stages ([Material.cpp:910-918](../../renderer/resources/Material.cpp#L910-L918)); no roughness/metalness PBR terms in renderer, game code, or shipped shaders | **Biggest visual gap.** Medium-large. Content migration is the expensive part. |
| Light transport | Baked or real-time GI, virtual shadow maps, clustered lights | Per-light interaction passes, stencil shadow volumes plus shadow maps, SSAO, volumetric stage; no GI, no ray tracing | GI/RT: skip. Clustered light culling could help the heaviest missions, later. |
| Temporal AA / upscaling | TAA/TSR, DLSS/FSR/XeSS | No temporal AA, no upscaler (only an unrelated comment containing "temporal") | **Best next renderer feature.** Shadow edges and SSAO are exactly what TAA stabilises. Upscaling is optional and needs GL 4.3+ compute. |
| GPU-driven rendering | Compute culling, indirect draws, bindless, mesh shaders | Zero compute dispatches, zero indirect draws, zero occlusion queries outside the GL loader; instancing has one consumer (shadow maps) | Not the bottleneck for interior-scale levels. Do not chase Nanite. |
| Parallelism | Jobs for simulation, animation, visibility | `idParallelJobList` exists and is used by the renderer (light query, image init, program load); **zero uses under `game/`**. Simulation runs on one thread. | Room to parallelise pure work; not an argument for ECS. |
| Code structure | Small systems, data-oriented data | idTech 4 class/event model and globals; very large files — AI.cpp ~11.9k lines, Entity.cpp ~11.1k, Player.cpp ~11.0k, Game_local.cpp ~7.1k; the `idEntity` header alone is ~1,650 lines | Extract seams as the proposal says. An ECS rewrite would break the mod surface and is not justified. |
| Scripting / modding | Lua/C#, hot reload, proper debuggers | Doom 3 script VM (`game/script/`); a script debugger exists as a legacy tool; [`reloadScript`](../../game/gamesys/SysCmds.cpp#L607) restarts the map; DarkRadiant can hot-reload map diffs | Keep the VM and its API. Improve iteration ergonomics, not the language. |
| Testing | Unit + integration + golden images, run automatically | CTest entries `darkmod.unit`, `darkmod.runTests`, `darkmod.smoke.map`, `darkmod.smoke.taa`; Windows presets; TAA jitter unit tests; no golden-image comparison; no CI by policy | First harness landed; golden images and broader coverage remain. |
| Dev iteration | Live shader/material editing, play-in-editor | `reloadGLSLprograms`, `reloadDecls`, `reloadImages` and `reloadGuis` exist; no automatic file watcher; tools are MFC-era, enabled only on MSVC ([CMakeLists.txt:43](../../CMakeLists.txt#L43)) | Existing reload loop is real; document and smoke-test it, do not rebuild it. |
| Asset pipeline | Import, cook, stream, virtual textures | Runtime text parsers (.mtr, .def, model formats), DDS support, offline compilers in `tools/compilers` (dmap, aas, particle, renderbump, ...); no streaming except cinematic video | Fine for mission-sized levels. Add validation, skip virtual texturing. |
| Physics | Jolt/PhysX | In-house `idPhysics_*` (10 files) | Leave it. |
| Audio | Middleware, spatial occlusion | OpenAL + EFX | Adequate; optional. |
| Platform / input | Windows, Linux, macOS; ARM64; raw input | Windows x64 verified; Linux next; macOS target only ([CROSS_PLATFORM.md:12-14](CROSS_PLATFORM.md#L12-L14)); x86 SIMD fast paths (SSE/AVX + large inline asm) with a generic fallback; DirectInput still linked; pointer state in booleans | **Largest reach gap.** OS, CPU architecture, and graphics API are three separate projects. |
| Observability | Profilers, capture, crash handling | Tracy, RenderDoc helpers, script debugger, GL debug callbacks | Good; keep. |

## Top opportunities, in order

### 1. A local regression harness (cheapest, highest leverage)

When this audit was written the only automated tests were doctest cases executed
through the in-game `runTests` command, on a tree of roughly 4 MB of renderer C++ and
9 MB of game C++. This branch added CTest wiring, presets, standalone tests and smoke
runs (see [TESTING.md](TESTING.md)); the following is the original plan, kept for
context. Golden-image comparison is still not implemented.

A modern engine treats tests as infrastructure: unit tests for pure logic, scripted
smoke runs, golden screenshots for the renderer. For darkmod:

- wire CTest to a scripted local run of the existing `runTests` cases;
- extract pure units (the menu resolver and campaign plan already proposed in
  [MODERNIZATION_PROPOSAL.md](MODERNIZATION_PROPOSAL.md)) into tests that do not need a
  window, GPU, or game assets;
- add a small script that launches with a fixed start map, runs a recorded input or
  console script, captures frames, and compares against a reference;
- use the existing Linux ASan option for memory checks where possible.

This stays local only; the repository deliberately has no hosted CI. The point is a
repeatable command, not a service. Every later item in this audit is a large change to
old code, and this is how you tell whether it got better.

### 2. Shader and material hot reload — a correction

The original draft looked for `reloadShaders` / `reloadMaterials` and found neither; that
was a search error, not a missing feature. The commands exist under other names:
[`reloadGLSLprograms [name]`](../../renderer/backend/GLSLProgramManager.cpp#L140)
(registered at [RenderSystem_init.cpp:439](../../renderer/RenderSystem_init.cpp#L439))
regenerates a GLSL program or all of them, and
[`reloadDecls [all]`](../../framework/DeclManager.cpp#L1738) reparses changed material
and declaration files (`all` forces every loaded file; it never discovers new files).
`reloadImages` and `reloadGuis` cover their resources. The reload loop is edit → console
command → look; there is no file watcher. It is documented in
[HOT_RELOAD.md](HOT_RELOAD.md), and `darkmod.smoke.map` now runs both the shader and the
declaration reload on a live map before its screenshot. What remains is ergonomic
(automatic save-triggered reload, and asset validation with line numbers), not a new
reload implementation.

### 3. Temporal anti-aliasing, then optional upscaling

There is no TAA and no upscaler. TDM's look leans on hard shadow edges (stencil volumes
and shadow maps) and screen-space AO — precisely the signals that shimmer without
temporal accumulation. A minimal TAA needs the previous frame's depth and camera-only
motion vectors; the FBO-based pipeline is the right shape for that. Per-object motion
for animated geometry is a second step.

An upscaler (FSR-family) is a later, optional win and needs compute shaders, so it would
raise the minimum from GL 3.3 to GL 4.3 (or gate on the extension). Do not let it block
TAA.

### 4. PBR material model, incrementally

The material model is still diffuse/bump/specular. A physically based BRDF with
metalness/roughness would align new content with everything authored in the last decade,
but the cost is not the shader — it is the thousands of existing materials and textures
that have no roughness/metalness data. Do it as an additive path: new optional material
keywords and a new interaction program, legacy materials unchanged, content migrated
where it is worth it. Do not make a flag day of it.

### 5. Platform reach: macOS first, then ARM64

This is the largest gap but also the one where "port to X" is least useful as a slogan.
macOS is a platform-layer project first (window/input, POSIX, dependencies, packaging —
see [CROSS_PLATFORM.md](CROSS_PLATFORM.md)); the documented shortest first boot is the
existing OpenGL 3.3 renderer, not a new API. ARM64 is orthogonal: the engine has a
generic SIMD fallback, but its fast paths are x86, and the third-party artefacts are
per-platform. The already-planned Windows Raw Input switch and pointer-policy cleanup
are the small, user-visible end of the same "old platform code" story.

### 6. Optional: put gameplay work on the existing job system

`idParallelJobList` is already there and the renderer uses it; `game/` has zero uses.
The cheap candidates are independent reads — visibility/sensing checks, animation
evaluation, material lookups — not entity state mutation. This is a profiling-led
change: only parallelise what the profiler says is a hot independent loop. It does not
need an ECS and should not be the first project.

## What I would not prioritise

- **ECS / data-oriented rewrite** — large risk to the mod API and entity system for a
  game whose entity counts do not demand it. The proposal's smaller seams give most of
  the maintainability benefit.
- **Physics middleware swap** — the in-house physics is tuned to TDM's movement and
  stealth gameplay; swapping it buys little and costs a lot.
- **GI, ray tracing, mesh shaders, GPU-driven culling** — solutions to open-world,
  multi-million-triangle problems. darkmod's levels are not that.
- **Virtual texturing, world streaming** — missions are self-contained; there is no
  world to stream.
- **A renderer replacement as a first move** — Vulkan first does not run on "all
  processors" (no native macOS, nothing older than ~2012–2016 depending on vendor) and
  is a multi-month rewrite. Add a renderer seam and, if wanted, a second backend behind
  a runtime flag; keep OpenGL working.
- **C++20/23 and modules** — not a bottleneck; the existing code is C++17 and the
  proposal already argues to defer this.
- **Replacing `idStr`/`idList`/`idDict`/math types globally** — churn without a payoff.

## A small first slice

The first slice is on branch `modernization/roadmap`:

1. CTest entries `darkmod.unit`, `darkmod.runTests` and `darkmod.smoke.map` exist; see
   [TESTING.md](TESTING.md). The engine's `runTestsAndExit` reports a failure status and
   the in-engine suite found and led to a guard for a missing optional DXT test image.
2. `CampaignPlan` was extracted from `CMissionManager` and covered by the standalone
   `darkmod.unit` executable. It is the first pure unit; the main-menu transition
   resolver is still a good second one.
3. Shader/material reload already existed (item 2); the smoke test now exercises it.

These are reviewable individually and do not change gameplay.

## Limits of this audit

- Counts and keyword searches were run over the tree excluding `build/`, `runtime/`,
  `thirdparty/`, and (for renderer feature counts) the GL loader in `renderer/backend/qgl`.
  "No symbol found" is strong evidence of absence for API names like PBR/TAA/compute,
  but it is not proof that a feature does not exist under another name.
- No build, launch, or profile was performed for this document. Effort and ordering are
  judgement, not measured cost.
- Keyword absence is not proof of absence: a search for `reloadShaders` missed the real
  `reloadGLSLprograms` / `reloadDecls` commands. The correction is in item 2.
- The existing [MODERNIZATION_PROPOSAL.md](MODERNIZATION_PROPOSAL.md) remains the
  authority for the refactoring sequence inside the current design; this audit does not
  replace it.
