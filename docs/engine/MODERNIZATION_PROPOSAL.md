# Modernization proposal after 0.1.0

Status: **proposal only**. This document was written on `docs/0.2-proposals`
after tag `0.1.0`; it does not change engine source, defaults, save data, UI
flow or gameplay. The aim is to make the existing game easier to change and
test while preserving its behaviour.

## What "modern" should mean here

The useful upgrades are not a new language, a new engine architecture or a
wholesale replacement of idTech's containers. They are:

1. smaller units with one clear owner and one reason to change;
2. explicit state types instead of booleans and integer mode codes;
3. pure decisions that can be tested without a window, GPU, sound card or game
   assets;
4. standard-library ownership and filesystem utilities at new boundaries;
5. reproducible local build/test entry points, with no hosted CI.

The project already uses C++17 ([CMakeLists.txt:38](../../CMakeLists.txt#L38)),
`std::shared_ptr` in mission-facing code, `std::filesystem` behind
`stdext` and doctest in the engine. Moving to C++20 should not be the first
step: it expands compiler/language risk without first fixing the boundaries
below. A later C++20 bump makes sense only after the supported compiler set is
fixed and the same release and test checks pass.

## Modern additions, in priority order

| Addition | What it buys | Why this repository can use it | Limit |
|---|---|---|---|
| CMake presets for Windows Debug and Release, plus a clean rebuild preset | Removes repeated command-line choices and gives contributors the same build shape | The verified CMake version is newer than presets require; `WITH_TOOLS=OFF` is already the intended runtime build | Raising the documented CMake minimum would be a separate compatibility decision. `CMakePresets.json` is a third tool-mandated mixed-case root filename and must be recorded in `ROOT_LAYOUT.md`. |
| A small local test executable / CTest target for pure policy code | Tests menu transitions and mission selection in seconds, without launching the renderer or using official assets | doctest is already a required CMake dependency | Existing in-engine `runTests` stays useful. No workflow, scheduled job or hosted check is added. |
| Compiler warnings and opt-in static analysis on new/extracted modules | Catches mistakes where the code is new and small | Existing code has years of warning debt; a repository-wide `/WX` would be noisy and risky | Do not make old code warning-clean in the same change. Start with new targets and clean builds on Windows. |
| Standard RAII for newly touched OS resources | Closes handles and release contexts on every exit path | A window and GL context are already round-trippable, so resource ownership can be made explicit | Do not turn every raw pointer in idTech into a smart pointer. Do not replace `idList`, `idStr`, `idDict` or math types globally. |
| `std::filesystem` directly in new code | One spelling of path operations, already available in C++17 | The existing `stdext` layer wraps `std::filesystem`; the migration path exists | Treat deleting the wrapper as a separate mechanical change. It is not a prerequisite for the better boundaries. |
| Raw Input as an optional relative-mouse backend | Removes the need to hide, clip and recenter the OS cursor during mouse-look | Windows already supports it; it is a better fit for relative motion than recentering a visible pointer | Keep it opt-in and keep the existing DirectInput path until sensitivity, acceleration, focus and gameplay parity are checked. This belongs to the window/input plan, not this refactor. |

Useful non-goals: C++20 modules, replacing the renderer or scripting VM,
adopting an ECS, clang-format over the whole tree, or renaming upstream
identifiers for style. Those are large changes with little immediate value for
the requested cleanup.

## Classes and responsibilities that need better boundaries

### 1. Main-menu transitions: a state machine before a command dispatcher

**Today.** The transition descriptors, skip rules, redirects, music/background
updates and the `map` side effect all live inside
`idGameLocal::HandleMainMenuCommands`
([Game_local.cpp:3903](../../game/Game_local.cpp#L3903)). The state names are
strings; GUI state keys and numeric values arrive through the GUI command
protocol. This method is about 1,100 lines long and sits in an 8,442-line file.

**Proposed concept.** `MainMenuStateMachine` (or an equivalently small plain
type) owns:

- a closed `MainMenuState` enum/descriptor list;
- the existing `FORWARD`/`BACKWARD` transition table;
- the existing skip and redirect rules;
- a pure result such as `{ nextState, startMapCommand? }`.

`idGameLocal` keeps the side effects: changing the GUI, music, backgrounds,
writing persistent information and queuing commands.

**Why this first.** It is high value with low gameplay risk. The current table
already defines the intended behaviour. A test can assert that every current
state/action pair resolves exactly as before, including skips, `inGame`
redirects and disabled states.

**Not part of this slice.** Replacing GUI scripts, renaming visible screens,
changing UI state variable names, moving menu code to another DLL, or changing
which screens are skipped.

### 2. Mission management: separate the catalog, activation and campaign plan

**Today.** `CMissionManager` documents the confusion between a mod, a mission
and a map ([MissionManager.h:135](../../game/Missions/MissionManager.h#L135)).
Its one class currently owns:

- the local mission catalog and database;
- scanning/moving new packages and reading package metadata;
- installing/uninstalling the current package (`currentfm.txt`);
- the campaign map sequence and current mission index;
- save/restore of that index;
- remote list, details and screenshot requests plus their transient statuses.

Its implementation is 1,701 lines and its header exposes all of those
operations together.

**Proposed vocabulary and types.**

| Term | Meaning after the split | Owner |
|---|---|---|
| Package/mod | An archive or campaign package installed under `fms/` | Catalog/installation |
| Mission | One playable entry in a campaign, addressed by an index | Campaign plan |
| Map | One `.map` the engine loads | Engine/session |

Suggested seams:

- `MissionCatalog`: enumerate packages, read metadata, search/sort/filter.
- `ActiveMission`: read/write `currentfm.txt` and expose the selected package.
- `CampaignPlan`: parse the map sequence, hold the mission index, answer
  `StartingMapFor(index)` and `ProceedToNextMission()`.
- `MissionDownloadService`: own remote requests and their status. It is
  optional and separate from the local catalog.

Keep `CMissionManager` as a thin facade during the migration. Existing callers
can continue to call it while each piece moves behind it.

**First safe slice.** Extract `CampaignPlan` as a standalone value. It has
small inputs (sequence file text, current index) and clear outputs (starting
map, next-mission availability). Preserve the save field and old savegame
compatibility. Do not redesign package installation or the download protocol.

### 3. Window and pointer state: stop encoding a policy in independent flags

**Today.** `win32` is a global struct with independent booleans
`activeApp`, `mouseReleased`, `movingWindow`, `mouseGrabbed` and
`cdsFullscreen` ([win_local.h:55](../../sys/win32/win_local.h#L55)).
`r_fullscreen` is an integer with values 0, 1 and 2. Window style, display
mode, focus and pointer grab are spread over `win_glimp.cpp`,
`win_wndproc.cpp`, `win_input.cpp`, `RenderSystem_init.cpp`, `Session.cpp`
and `Common.cpp`.

That representation cannot express the question the input code actually
needs to answer: *is this a relative-mouse gameplay moment, or is the user
using a desktop/UI surface?* The current answer is largely "capture whenever
active unless a narrow exception applies". This is also the direct cause of
the title-bar problem.

**Proposed concepts.**

- `WindowMode { Windowed, BorderlessFullscreen, ExclusiveFullscreen }`, mapped
  from the existing 0/1/2 CVar values without changing those values.
- `PointerIntent { None, RelativeGameplay }` as an explicit caller request,
  not inferred from "window is active".
- `PointerCapturePolicy`: a pure decision from mode, foreground state, pointer
  intent, modal UI/loading state and move/resize state to the required pointer
  behaviour. It can be unit tested.
- Later, a `Win32Window` owner for the HWND/HDC/HGLRC and the window-placement
  helper. `Win32Input` remains responsible for device acquisition.

Implementing the pointer policy and the title-bar fix is a separate,
user-visible branch. It should land before the larger `Win32Window` cleanup.
The detailed plan, evidence and acceptance checks are in
[WINDOW_AND_INPUT_PLAN.md](WINDOW_AND_INPUT_PLAN.md).

### 4. The GUI bridge: a view model instead of stringly typed screen state

**Today.** `CModMenu` mixes list sorting, search, metadata presentation and
writes raw GUI keys such as `missionList_sel_0` and `missionList_item_%d`
([ModMenu.cpp:220](../../game/ModMenu.cpp#L220),
[ModMenu.cpp:420](../../game/ModMenu.cpp#L420)). `idGameLocal` also sends raw
GUI command strings to `CModMenu`, `CDownloadMenu` and `CShop`.

**Proposed concept.** A `MissionListModel` owns selection, sort and search
results without calling a GUI. A thin presenter maps that model to the
existing state keys. Keep the current keys as compatibility surface.

This is lower priority than the state machine and campaign plan. Do it only
when fixing a list bug; otherwise it risks becoming a UI rewrite.

### 5. The menu command parser: typed commands after the state machine

**Today.** The first half of `HandleMainMenuCommands` accumulates tokens from
the GUI command protocol, infers argument counts from a few names and then
combines parsing and dispatch. Its own comment describes edge cases caused by
command tokenization ([Game_local.cpp:3905](../../game/Game_local.cpp#L3905)).

After the state machine is separate, introduce a small parsed result for the
handful of commands that need arguments. Unknown commands should keep their
current permissive treatment until each consumer is moved. This is a medium
risk because GUI scripts depend on the exact event/token sequence; test it
against real GUI flows, not only unit inputs.

## Suggested order and branch boundaries

| Order | Branch-sized change | Type | Risk | Required proof |
|---|---|---|---|---|
| 0 | This flow document and the two plans | documentation only | none | Docs reviewed; no source diff |
| 1 | Windowed-mode pointer fix using a pure `PointerCapturePolicy` | user-visible bug fix, no gameplay logic | medium | Windowed title bar/drag/resize, all three display modes, menu/console/loading, focus loss; separate from refactors |
| 2 | Extract and test the main-menu transition resolver | pure refactor | low | Exhaustive old-vs-new transition table; full menu smoke test |
| 3 | Extract `CampaignPlan` from `CMissionManager` | pure refactor | low to medium | Campaign starting-map tests; save/restore compatibility; mission smoke test |
| 4 | Separate menu command parsing from dispatch | internal refactor | medium | Scripted GUI command sequences plus real menu smoke test |
| 5 | Split the local catalog from `MissionManager` and remote requests | architectural refactor | medium to high | Install/uninstall/download flows on a disposable test runtime |
| 6 | Later platform cleanup (`Win32Window`, optional Raw Input, DPI handling) | platform enhancement | medium to high | Manual matrix on real Windows and monitors |

Items 2 and 3 are the best first code changes: they are small enough to review,
can be tested without the runtime, and make the next changes easier without
altering the mission or the game.

## Guardrails for every slice

- Do not change CVar names/values, savegame fields, mission package layout,
  `fs_currentfm`/`currentfm.txt`, GUI state-key names, game API version,
  defaults, key bindings or gameplay rules.
- Preserve upstream copyright/licence headers and compatibility identifiers.
- Extract one coherent unit, leave a forwarding facade while callers move, and
  build both Debug and Release. A successful compile is reported separately
  from a smoke test that reaches the main menu and starts a mission.
- Add tests for the policy being extracted before deleting its old inline
  copy. "Moved the code" is not the proof of equal behaviour.
- Do not fix unrelated formatting, rename source files or replace core
  containers in the same branch. Small diffs are what make a no-gameplay-change
  claim reviewable.
- There is no CI. Any test target added stays local and opt-in.
