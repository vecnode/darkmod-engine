# TAA plan — first cut implemented

Status: the first cut is **implemented** on `modernization/roadmap`: a
camera-only TAA behind `r_taa`, off by default. The design study below is kept
as the record of the integration points and limits.

Implementation notes (differences from the original plan):

- New files: `renderer/backend/stages/TaaStage.{h,cpp}` and
  `glprogs/stages/taa/taa.frag.glsl`. The pass runs at the end of
  `RenderBackend::DrawView` for the main view rather than in `LeavePrimary`.
  It snapshots colour and depth into `resolveFbo`, blends into `primaryFbo`
  (so the normal `LeavePrimary`/tonemap path is unchanged), then refreshes
  `currentRenderImage` and the ping-pong history.
- `R_SetupProjection` adds a Halton(2,3) subpixel jitter for the main view
  when `r_taa` is on. The reprojection uses the previous frame's jittered
  world-to-clip matrix; the shader reconstructs the world position from the
  current depth texture with the inverse of the current matrix.
- The pass is skipped while MSAA is enabled (`r_multiSamples > 1`): that
  depth resolve has not been validated for this path. TAA is camera-only —
  there are still no per-object motion vectors, so moving geometry can ghost.
- `r_taa` is not archived (it is off by default and set with `+set r_taa 1`
  or the console for a session). `r_taaBlend` is archived; its default 0.1
  keeps 90% history.
- `darkmod.smoke.taa` runs the same map smoke with `r_taa 1`, and
  `darkmod.smoke.map` keeps TAA off. Both pass, and the normal suite passes.

Still open: a visual review on moving geometry and camera cuts, per-object
motion vectors, and a golden-image comparison (the smoke test only requires
the run to finish and a screenshot to appear).

## What the renderer does now

- A 3D view is drawn by `RenderBackend::DrawView` into the primary FBO
  ([RenderBackend.cpp:75](../../renderer/backend/RenderBackend.cpp#L75)). Post
  processing surfaces (`SS_POST_PROCESS`) are part of that same view. The
  lightgem uses the same path into its own FBO and is not a candidate.
- `viewDef_t` distinguishes subviews with `isSubview` and lightgem views with
  `IsLightGem()` ([tr_local.h:565-601](../../renderer/tr_local.h#L565)). TAA
  should attach only to the main 3D view.
- When the first 2D view arrives, `LeavePrimary` resolves/blits `primaryFbo`
  into `guiFbo` and UI is then drawn into that same `guiRenderImage`
  ([tr_backend.cpp:658-712](../../renderer/backend/tr_backend.cpp#L658)). The
  tonemap pass reads `guiRenderImage`
  ([RenderBackend.cpp:335](../../renderer/backend/RenderBackend.cpp#L335)).
  **Do not put TAA in the tonemap shader**: by then the HUD/UI is already in the
  image and would be temporally smeared. Attach it at the copy from primary to
  gui, before UI drawing, or apply it to `primaryFbo` at the end of the main
  view.
- `ResolvePrimary` and `UpdateCurrentRenderCopy` already put the current colour
  into `currentRenderImage`; `currentDepthImage` is the matching depth texture.
  Both live at render resolution (`r_fboResolution`), not display resolution.
- Projection jitter already exists for screenshot supersampling:
  `R_ComputeProjection` takes a pixel-space jitter and `R_SetupProjection`
  supplies random values when `r_jitter` is on
  ([tr_main.cpp:979-1045](../../renderer/tr_main.cpp#L979)). A TAA jitter can
  reuse that path with a low-discrepancy sequence instead of random.
- Useful precedents: `BloomStage` shows the minimal full-screen pass pattern
  (history-less FBOs via `frameBuffers->CreateFromGenerator`, a `GLSLUniformGroup`,
  `programManager->LoadFromFiles` and `GL_SelectTexture` bindings). `TonemapStage`
  is the simplest final pass.

## Minimal first cut

A camera-only TAA, default **off** behind a new renderer cvar (for example
`r_taa`), with no per-object motion vectors. That is the same level of TAA
many older engines ship: it fixes static-edge shimmer from the shadow volumes,
shadow-map edges and SSAO, and leaves ghosting on fast moving characters.

1. **Jitter.** For the main view only, in `R_SetupProjection`, feed
   `R_ComputeProjection` a Halton(2,3) sequence centred on zero instead of the
   random `r_jitter` values. Reset the sequence when TAA is off/on toggled. A
   screenshot's `r_jitter` mode must keep its current behaviour.
2. **History.** Two `idImageScratch` attachments at display (gui) resolution in
   the colour format `frameBuffers->colorFormat` (or `GL_RGBA16F` if that is the
   resolved target's format). Two FBOs via `CreateFromGenerator` so a
   resolution change destroys and recreates them with the rest of the
   framebuffer set. Invalidate history on the first frame, a change of viewport
   or colour format, and when a frame has no main view.
3. **Per-frame input.** At the `LeavePrimary` copy into `guiFbo`, after the
   existing resolve/blit: copy the primary depth into `resolveFbo`'s depth
   attachment (the `currentDepthImage` texture) if it is not there; record the
   current view's world→clip matrix and remember the previous frame's matrix.
   Save these from `DrawView` — at `LeavePrimary` the `backEnd.viewDef` is
   already the 2D view.
4. **TAA shader.** A new `glprogs/stages/taa/taa.frag.glsl` using the existing
   `fullscreen_tri.vert.glsl`:
   - reconstruct the current world position from the depth texture and the
     inverse current world→clip matrix;
   - project it with the previous frame's world→clip matrix for the previous
     UV; reject points outside [0,1] or behind;
   - blend the current colour with the history (exponential weight, e.g. 0.1
     for a stationary camera) and clamp the history to the min/max of a small
     current-frame neighbourhood (5–9 taps) to stop trails;
   - if history is invalid, return the current colour.
   The matrix convention has to be checked against `viewDef.viewRenderMatrix` /
   `projectionRenderMatrix` (both are `idRenderMatrix`, already transposed for
   the GPU) before writing the shader; do not guess row/column order.
5. **Output.** Write the blend into the next history FBO, blit/copy it back to
   `guiFbo` (or write into a scratch and use it as the tonemap source), then
   swap history. UI is drawn afterwards and is therefore unaffected.
6. **Reset cases.** Map load, cinematic and camera cuts should start with
   history invalid; the neighbourhood clamp makes a missed cut a one-frame
   smear rather than a permanent trail. `r_taa` changes immediately take
   effect (and reset history).

## What is explicitly not in the first cut

- Per-object motion vectors (skin/movement ghosting remains).
- A second pass for sharpening, TAA upscaling or FSR.
- Any change to the tonemap or the UI path.
- Enabling TAA by default. Existing MSAA and `r_fboResolution` paths must
  stay intact when TAA is off.

## Verification available now

- `darkmod.unit` and `darkmod.runTests` must stay green (they are the guard
  for the shader compiler and the existing render helpers).
- `darkmod.smoke.map` already loads a real map, runs the reload commands and
  takes a screenshot. Extend it (or add a second entry) with `+set r_taa 1`
  and the existing `DARKMOD_SMOKE_MAP` to at least prove the new pass compiles,
  links and does not crash the frame.
- A real visual check still needs the owner's eyes on a non-moving and a
  moving-camera scene. The audit's golden-image comparison is not implemented
  yet, so a pixel pass is not claimed by the smoke test.

## Files this will touch (expected)

- `renderer/backend/stages/TaaStage.{h,cpp}` (new), two shader files under
  `glprogs/stages/taa/`.
- `renderer/backend/FrameBufferManager.cpp` (`LeavePrimary` hook and
  invalidation on purge/resolution change).
- `renderer/backend/RenderBackend.cpp` / `.h` (stage init/shutdown, remember
  the main view matrices).
- `renderer/tr_main.cpp` (jitter source) and a cvar declaration.
- `tests/engine_smoke.cmake` (optional TAA smoke toggle).
