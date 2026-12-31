# Window, title bar and mouse-capture plan

Status: **Phase 1 and windowed resize persistence implemented** on
`fix/windowed-pointer` after tag `0.1.0`. The original diagnosis came from the
source plus the working copy's ignored local configuration. The remaining
Phase 2 items and Phases 3-4 are still proposals in this document.

## Implemented in the first fix

The current branch makes relative capture an explicit gameplay decision rather
than a consequence of window activation:

- [Session.cpp](../../framework/Session.cpp) requests relative input only when a
  map is spawned and no menu, GUI test, console or editor is active.
- `WM_ACTIVATE` no longer requests capture. `IN_Frame` applies the same focus
  rule in windowed and fullscreen modes.
- While the pointer is not captured, the window procedure sends ordinary
  client-coordinate movement and mouse-button events. The UI converts that to
  its 640x480 cursor space; the menu sensitivity path is bypassed for the
  ordinary pointer.
- While captured for gameplay, DirectInput still supplies relative motion and
  buttons. Its recentering now uses the real client centre in screen
  coordinates.
- When a windowed drag-resize ends, the new client size is stored in
  `r_customWidth`/`r_customHeight` so it becomes the next windowed start size.
  Fullscreen and maximised sizes are not recorded. The local ignored config
  was first set to the measured resized client area, 1852x1042, and then
  changed to the requested standard Full HD windowed size, 1920x1080.

The Windows Release build succeeded. A Release launch showed the native
title bar; during that smoke session the window was resized and a mission
reached gameplay without an error. System-pointer automation was unavailable,
so a controlled title-bar click/drag and the full gameplay-input matrix were
not machine-tested. Phases 2-4 below are still open.

## The finding

There are two different problems being seen as one:

1. The windowed frame is a normal Windows frame. There is no custom-drawn top
   bar. The project defines `WINDOW_STYLE` as overlapped + border + caption +
   visible + thick frame ([win_local.h:25](../../sys/win32/win_local.h#L25)),
   then adds system menu, minimise and maximise boxes
   ([win_glimp.cpp:487](../../sys/win32/win_glimp.cpp#L487)). Windows draws that
   caption and the resize borders.
2. While that ordinary window is active, the engine keeps the mouse in a
   game-like relative-input mode. That is what prevents normal use of the
   caption and edges. This is not a visual styling problem and the top bar
   does not need to be redrawn.

At diagnosis time the local ignored `runtime/Darkmod.cfg` had `r_fullscreen
"0"` and `r_customWidth "1280"`, `r_customHeight "720"`. So the reported case
is the windowed mode, not fullscreen. The source default is `r_fullscreen "2"`
(fullscreen windowed) at
[RenderSystem_init.cpp:44](../../renderer/RenderSystem_init.cpp#L44). That
mode intentionally uses `WS_POPUP` and has no title bar
([win_glimp.cpp:452](../../sys/win32/win_glimp.cpp#L452)). In other words:

- **windowed (0):** native title bar and resize frame exist, but are hard to
  reach because of the pointer policy;
- **borderless fullscreen (2):** no title bar by design, and it covers the
  monitor;
- **exclusive fullscreen (1):** no title bar; the display mode is changed
  through `ChangeDisplaySettings`.

## Why the mouse cannot reach the title bar

The input path does not use Win32 `SetCapture` or `ClipCursor`. Here, "grab"
means DirectInput acquisition, hiding the cursor and repeatedly putting the
cursor back inside the window.

1. `WM_ACTIVATE` calls `Sys_GrabMouseCursor(true)` whenever the window becomes
   active, without asking whether this is gameplay or a menu
   ([win_wndproc.cpp:278](../../sys/win32/win_wndproc.cpp#L278), especially
   line 293).
2. Every `idSessionLocal::Frame` asks for a grab again unless the console or
   an editor is active ([Session.cpp:2765](../../framework/Session.cpp#L2765)).
   There is no "the main menu is the current surface" check there.
3. `IN_Frame` skips the grab in windowed mode only when the window is
   inactive, already moving, or explicitly released
   ([win_input.cpp:759](../../sys/win32/win_input.cpp#L759)). An active,
   stationary window therefore stays grabbed whether it is showing the game or
   the mission menu.
4. While grabbed, `Sys_PollMouseInputEvents` calls `SetCursorPos` on every
   mouse poll ([win_input.cpp:1018](../../sys/win32/win_input.cpp#L1018), line
   1042). Moving toward the caption generates input, and the next poll pulls
   the pointer back toward the middle.

So the title bar is not blocked by a missing window style or by a custom
non-client area. It is blocked because the engine immediately undoes the
movement needed to reach it. The same explains why dragging or resizing by
the frame feels unavailable.

There are two additional defects in the same recentering expression:

```cpp
SetCursorPos(
    win32.win_xpos.GetInteger() + glConfig.vidWidth / 2,
    win32.win_ypos.GetInteger() + glConfig.vidHeight / 2
);
```

It mixes the saved outer-window position with the **client** dimensions and
ignores the caption/border offsets and DPI. The centre is not reliably the
centre of the client area. The actual fix should delete this as a general
mechanism, not merely correct its arithmetic. A relative-input backend should
derive motion from relative device samples; if the older backend needs
recentering, it must be confined to that mode and use screen coordinates from
the real client rectangle.

## Can the window be resized?

Yes; resize support is already present, but the pointer problem makes the
normal controls unusable and the runtime mode-switch path has a sizing bug.

Present pieces:

- the windowed style includes `WS_THICKFRAME`, `WS_MINIMIZEBOX` and
  `WS_MAXIMIZEBOX` ([win_glimp.cpp:487](../../sys/win32/win_glimp.cpp#L487));
- `WIN_Sizing` on `WM_SIZING` keeps the current aspect ratio, enforces a
  minimum client width of 256 and permits the normal free resize while Ctrl is
  held ([win_wndproc.cpp:27](../../sys/win32/win_wndproc.cpp#L27), dispatched
  at line 397);
- the initial window creation does call `AdjustWindowRect` and creates the
  outer window larger than the requested client size
  ([win_glimp.cpp:478](../../sys/win32/win_glimp.cpp#L478));
- `WM_WINDOWPOSCHANGED` reads the new client rectangle and updates
  `glConfig.vidWidth`/`vidHeight` when they are non-zero
  ([win_wndproc.cpp:240](../../sys/win32/win_wndproc.cpp#L240)).

Defects and limits:

- the grab prevents reaching the title bar and borders, so those existing
  features are effectively hidden;
- in `GLimp_SetScreenParms`, the windowed path computes `w` and `h` **before**
  calling `AdjustWindowRect`, then passes the unadjusted values to
  `SetWindowPos` ([win_glimp.cpp:772](../../sys/win32/win_glimp.cpp#L772),
  especially lines 780-783 and 822). Initial creation and runtime mode
  switching therefore disagree about whether the numbers mean the client area
  or the outer frame;
- that runtime path also drops `WS_MAXIMIZE` even when restoring from a
  maximised window, and has its own copy of the placement logic;
- there is no `WM_DPICHANGED` handling or explicit per-monitor DPI awareness.
  `Sys_AdjustMouseMovement` reads the monitor DPI for sensitivity, but the
  window placement and cursor-centre arithmetic do not account for it. This
  needs a real mixed-DPI test; it is not established by source reading alone;
- resizing changes the live renderer size, but a drag-resized client size is
  not written back to the persisted resolution settings. Whether it should be
  is a product decision separate from making resize work.

## What the input rule should be

The relevant question is not "is the game fullscreen?". It is:

> Is the player actively controlling a relative-mouse 3D view?

Relative capture is appropriate for mouse-look during gameplay. It is not
appropriate for a mission list, briefing, difficulty screen, shop, pause
menu, console, loading screen or window move/resize. A windowed game can need
relative input during mouse-look; a fullscreen game still has menus that need
an ordinary pointer.

Proposed behaviour:

| Situation | Pointer behaviour | OS frame |
|---|---|---|
| Windowed, gameplay mouse-look active | relative capture | native caption, borders and resize handles |
| Windowed, any menu/console/loading or inactive window | ordinary desktop pointer | native caption, borders and resize handles |
| Borderless fullscreen, gameplay mouse-look | relative capture | none; covers the monitor |
| Borderless fullscreen, menu/console/loading | ordinary visible pointer | none |
| Exclusive fullscreen | same pointer rule as borderless; keep the legacy display-mode path | none; display mode may change |
| Dragging/resizing the window | ordinary pointer and no recapture until the gesture ends | native while windowed |

Capture should be an explicit **intent** supplied by the gameplay/UI layer,
not a consequence of window activation. Fullscreen should not imply capture
while a menu is open.

## Implementation plan

### Phase 0 - lock the definitions and the compatibility surface

- Keep `r_fullscreen` values `0`, `1`, `2` and their setting labels unchanged.
- Introduce names for the three modes rather than testing an integer or
  `GetBool()` throughout input code:
  `WindowMode::Windowed`, `WindowMode::ExclusiveFullscreen`,
  `WindowMode::BorderlessFullscreen`.
- Treat `win32.cdsFullscreen` as an implementation detail. Its current value
  is true for borderless fullscreen too, so it must not continue to serve as a
  general "should grab the pointer" test.
- Write the acceptance matrix below into the change record. Test on Windows
  with the ignored runtime and a disposable test mission; no hosted checks.

### Phase 1 - make pointer policy explicit and fix windowed input

This is the first code change, independent of the larger class cleanups.

1. Add a pure policy type. Its inputs should be the actual decision inputs:
   window mode, foreground state, requested pointer intent, whether a UI or
   modal surface is active, and whether the window is moving/resizing. Its
   output is either `Release` or `CaptureRelative`. Unit-test the table in the
   previous section, including inactive-window and mode-change cases.
2. Add an explicit API for intent (for example
   `SetPointerIntent(PointerIntent::Interface | RelativeGameplay)`). A menu,
   loading screen, pause state and console request `Interface`; only active
   in-world mouse-look requests `RelativeGameplay`. Keep any existing helper
   as a compatibility adapter while callers move.
3. Stop requesting capture from `WM_ACTIVATE` and from every
   `idSessionLocal::Frame`. A focus regain may make a previously requested
   relative mode eligible again, but it must not turn a menu into a captured
   view. Capture should also be released immediately on deactivation and
   window move/resize, not only at the next frame.
4. Remove the unconditional `SetCursorPos` from `Sys_PollMouseInputEvents`.
   For the DirectInput relative path, hide the cursor and confine/recentre it
   inside the actual client rectangle only while the policy says
   `CaptureRelative`. Compute the centre with `ClientToScreen` (or an
   equivalent API), never `outer position + client size / 2`. Releasing must
   restore the ordinary cursor and release all device acquisition state even
   if focus was lost in the middle of a transition.
5. Audit cursor visibility. The existing `ShowCursor` loops up to ten times
   ([win_input.cpp:591](../../sys/win32/win_input.cpp#L591),
   [win_input.cpp:622](../../sys/win32/win_input.cpp#L622)) should be replaced
   at this boundary by one owned cursor policy so that a missed transition
   cannot leave the window with no pointer. Do not combine this with a new
   cursor design for menus.

Expected user result after Phase 1: the windowed title bar, maximise box and
edges are clickable; a menu uses the ordinary cursor; gameplay mouse-look is
unchanged; fullscreen menu screens no longer hold the cursor either.

### Phase 2 - one placement calculation and a reliable resize path

1. Extract the duplicated placement/style code into a small window-geometry
   helper. Given the requested **client** size, current window style and
   windowed position/maximised state, return the outer rectangle and style.
   Use `AdjustWindowRectEx` consistently in initial creation and runtime mode
   changes.
2. Fix `GLimp_SetScreenParms`: compute `w`/`h` from the adjusted outer `RECT`,
   restore `WS_MAXIMIZE` when appropriate, and use one `SetWindowPos` path.
3. Keep `r_customWidth`/`r_customHeight` as the requested client size. Preserve
   `win_xpos`, `win_ypos` and `win_maximized`. Do not silently replace the
   selected render resolution with the desktop size when entering windowed
   mode.
4. Keep the current aspect-ratio resize rule and Ctrl bypass; they are existing
   behaviour. Change only the mechanisms that make the controls unreachable or
   compute the wrong rectangle.
5. A separate optional change can persist a drag-resized client size and
   restore it on the next launch. Confirm that it does not conflict with the
   video settings screen before adding it.

### Phase 3 - DPI and multiple monitors

- Declare the intended DPI-awareness mode and handle `WM_DPICHANGED` after
  Phase 2. Use physical-pixel screen coordinates consistently for client
  centring and placement.
- Verify moving a window between monitors with different scale factors,
  restoring after minimise/maximise and switching modes on the secondary
  monitor. Make no claim of DPI correctness until this is run.
- This may affect UI scale and render resolution, so do not fold it into the
  title-bar fix.

### Phase 4 - optional Raw Input backend

Add relative mouse input through `WM_INPUT`/Raw Input behind an opt-in switch
first. Raw Input supplies relative deltas without needing to herd the desktop
pointer, which fits the mouse-look use case better. Preserve the existing
sensitivity/acceleration application, focus rules, button mapping, wheel and
gamepad paths. Keep DirectInput as the fallback until manual comparison passes
on all display modes. This is an enhancement, not required to make the
title bar usable.

## Acceptance matrix

Run this manually on Windows; a compile does not prove any row.

| Area | Check |
|---|---|
| Windowed frame | Click and drag the caption; double-click maximise; use minimise/maximise/restore; drag every edge/corner; Ctrl-drag changes aspect freely. Cursor can leave the window normally. |
| Menus and UI | Move and click through Main Menu, New Mission, briefing, difficulty and shop using the ordinary pointer. Escape back to an in-world menu shows a pointer; closing it returns to mouse-look only when gameplay is active. |
| Loading and console | Opening the console or seeing the loading screen releases relative input. Closing the console returns to gameplay only if gameplay still owns the view. |
| Three display modes | `r_fullscreen 0`, `1`, `2` and Alt+Enter work. Windowed has native chrome; fullscreen modes have none. Returning to windowed restores caption, border, resize handles and the expected client size. Borderless covers the intended monitor. |
| Focus and gestures | Alt-Tab while playing or while in a menu must stop camera motion; re-focusing a menu must not capture the pointer; title-bar drag/resize never recentres the pointer. |
| Gameplay parity | Mouse-look direction, sensitivity, acceleration, vertical axis, button bindings and wheel behave as before. No camera movement is queued while a menu, loading screen or unfocused window is active. |
| Resolution and save | A new launch uses the saved window position/maximised state; a windowed mode round-trip preserves requested client dimensions. Savegame or game-settings files keep their existing names and meanings. |
| DPI / multi-monitor (Phase 3) | Test 100%, 125% and 150% scaling and moving between monitors before ticking this row. |

The first implementation branch should be limited to Phase 1 and reviewed on
its own. It is a user-visible input fix, not a gameplay change. Phase 2 can
follow once the cursor no longer blocks the native window controls.
