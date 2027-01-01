# Nightglass — darkmod interface direction

Status: **design prototype plus first in-engine HUD slice**. The two browser
screens remain visual and interaction specifications for the mission library
and the wider HUD direction. The HUD itself is now selectable in the engine
with `tdm_ui_nightglass 1`; it defaults to `0`, leaving the classic HUD in
place. The mission library is still the browser prototype.

Open [the gallery](index.html) in a browser, or the two full-size screens:
[HUD](hud.html) and [missions](missions.html).

## The idea

Nightglass takes the two references the owner named without copying either
screen:

- from modern Thief: a watchful, editorial UI with hard geometry, restrained
  ornament and one strong accent colour;
- from GTA: a radar the player can read in a glance, and a menu where the next
  action is obvious.

The visual world is a **night survey instrument laid over the city**: blue-black
ink, thin engraved map lines, porcelain text, brass for objectives and patina
green for the player's own state. It is not parchment with a new border, not a
neon cyberpunk overlay, and not a wall of glass cards.

No artwork from the official game assets is embedded in this prototype. The
street scene, cover art and mission data are synthetic, illustrative content.
The in-engine capture lower down is a real frame from the installed *A New
Job* mission, not the synthetic scene.

## In-engine HUD slice

The first playable slice draws the Nightglass HUD from a read-only snapshot of
the local player and mission:

| HUD element | Live source |
|---|---|
| Mission/place line | `CModInfo::displayName` and the HUD location state |
| Primary objective | first visible, applicable, mandatory incomplete objective in `CMissionData` |
| Radar borders | a mission-wide `idAAS::GetWallEdges` cache built once per map, independent of player position; the radar transforms and clips it to the circular view |
| Minimap objective markers | every visible, applicable, active objective that names an `info_tdm_objective_location` target |
| Player arrow, map rotation | player origin and `viewAngles.yaw`; the radar is heading-up |
| Light/visibility | the same smoothed `m_fBlendColVal` value that feeds `lightgem_val` |
| Health | player `health` / `maxHealth` |
| Equipped item | current weapon item, including its real ammo when it uses ammo |
| Consumables | up to two real stackable, non-weapon inventory items; the strip is omitted when the mission gives none |
| Reticle interaction prompt | `m_FrobEntity` when a real frob target is under the reticle; target text from `inv_name`, key label from the player's current `IMPULSE_FROB` binding |
| Grab state | `m_bGrabberActive` and `CGrabber::GetSelected()`; shows `NOT GRABBING` or `GRABBING / <held item>` under the detection line |
| Quiet status | `CMissionData::GetNumberTimesPlayerSeen()`; the copy is "undetected" only at zero |
| Mission timer | the live `idGameLocal::m_GamePlayTimer` |

The radar reveals no guard positions. Its border layer is an off-white,
mission-wide AAS edge cache built once per map. Player position and heading
only transform and clip that same set to the 900-unit radar window; moving or
turning never regenerates the cache around the player. Segments are clipped
against the radar circle, not dropped when both ends fall outside it. Objective
markers for off-radar targets clamp to the rim. Both marker sizes use a solid
brass fill over a dark border so the interior stays visible over the white map
lines; the primary one is larger and has a halo. The legend gives the marker
count and the primary objective's distance in game units. Completed, invisible
and inapplicable objectives are not plotted, and neither are active objectives
that have no named location target.

Two developer aids make the slice testable:

- `tdm_ui_nightglass 0|1` switches between the classic HUD and Nightglass.
- `nightglass_state` prints the current snapshot without changing the game.

`Tab` is bound to the `toggleHud` command after the key-binding file loads. It
toggles `g_showHud`, so it hides and restores the HUD (or the classic HUD when
Nightglass is off). The automation test exercised the actual Tab binding in
the running mission and confirmed `visible=1 -> 0 -> 1`.

The existing mouse-wheel binds are not replaced by the HUD: `MWHEELUP` is
`_impulse15` (previous weapon) and `MWHEELDOWN` is `_impulse14` (next weapon).
The engine automation test confirmed those live bindings with `bind`, then exercised
the same next/previous usercmds while the HUD was on: they toggled the enabled
Blackjack and Unwielded weapon slots and the bottom-right label followed.

The bottom-right loadout is deliberately compact: a 408x100 design-pixel plate
with the same top border, right accent treatment and size as the top-right
panel (the right plate gained 18 pixels in height for the new grab-state line),
a 44-pixel equipment tile, 28-pixel selected-item label and a short condition
bar. It still occupies much less of the frame than the first draft.

The painter is single-pass. `NightglassHud::Draw` is called once per frame from
`idPlayer::DrawHUD`; labels are drawn once (the opaque panels carry contrast,
without a second shadow copy of every glyph) and each radar border is drawn
once. The earlier doubled appearance came from redundant shadow/keyline passes
and a second perimeter-edge layer, not from a duplicated HUD call.

When a real frob target is under the reticle, the prompt appears just below the
reticle as a dark, brass-framed keycap with light text plus `INTERACT` (and the
target name when the entity provides `inv_name`). The key is not hard-coded:
`IMPULSE_FROB`'s current binding is read from `idKeyInput`, with mouse buttons
spelled out as `LEFT MOUSE`, `RIGHT MOUSE` or `MIDDLE MOUSE`. In the mission
verification at `1165 -712 217.5` (`ROOM_4`) the prompt showed
`RIGHT MOUSE  INTERACT - Rothwick's Diary`; the binding was also confirmed in
the live console as `bind "MOUSE2" "_impulse41"`.

The top-right plate now has a third line under `UNDETECTED`: `NOT GRABBING`, or
`GRABBING / <name>` when `CGrabber` currently holds an object (the state comes
from `m_bGrabberActive` / `GetSelected()`, not from whether the mouse button
was last pressed). This line makes the grab/drop behaviour visible while you
learn the right-click hold. At the street capture the real state was
`grabbing=0`.

![Live contextual key prompt on a frobable target in A New Job](review/hud-anewjob-prompt.png)

The HUD is drawn as a normal player overlay through the engine's `renderSystem`
2D path, using self-hosted bitmap atlases generated from the licensed Barlow
files already in `docs/ui/fonts`. The atlases live under
`game/nightglass/assets/nightglass_fonts`; regenerate them with
`python scripts/generate_nightglass_fonts.py` (requires Pillow for the
development step only). The normal CMake post-build copies the assets into
`runtime/`. The OFL licence texts travel with the atlases.

### Verified capture — A New Job

![Nightglass HUD running in A New Job with two objective markers on the radar](review/hud-anewjob-1920.png)

The frame is the engine's own 1920x1080 `screenshot` output from the installed
`newjob` mission (`Official 1: A New Job`, map `prologue9`). The capture was
staged at the lit street position from the mission's opening; the live snapshot
at that point was:

```text
mission   Official 1: A New Job
map       maps/prologue9.map
location  Generic_Streets
objective Find your way to Canonbury Tavern and get inside.
position  333.20 -1604.78 11.82   yaw 88.30
health    100 / 100
light     0.138 -> 14% exposure, "HIDDEN IN SHADOW"
equipped  Unwielded (unmodified direct-start capture; see the wheel note above)
kit       none (the real opening inventory has no stackable non-weapon item)
seen      0
markers   2: inn_objective (primary) and mission_end
clock     00:35
grab      not grabbing
```

The radar legend therefore reads `2 MARKED / 1505 u`: the two exposed
objective targets are on the rim, with the primary one closer to north-east.
The white border network comes from the mission-wide AAS cache, clipped to the
radar. The close-up shows the markers and those borders more clearly:

![Radar detail from the in-engine A New Job frame](review/hud-anewjob-radar.png)

The cache was checked at two positions in the same mission: the street frame
above and the objective room at `1204 -377 -12.5` (`ROOM_DOWN`). The diagnostic
reported the same complete set at both places (`areas=2521`, `returned=8106`,
`drawn=2461`); only the player transform and the 900-unit clipped view changed.
No player-position filter is applied to the stored edges.

To reproduce this build locally:

```powershell
cmake --build build/windows --config Release --parallel
cd runtime
.\darkmod.x64.exe +set r_fullscreen 0 +set r_customWidth 1920 +set r_customHeight 1080 `
  +set tdm_ui_nightglass 1 +set com_automation 1 +map prologue9
```

The test run used `tdm_player_wait_until_ready 0` for a direct start and
`setviewpos 333.77 -1603.39 79.89 26.3 88.3 0` to stage the view at the street
position; `tdm_show_viewpos` was left at `0` for the saved frame. Those two
commands only affect the test session, not the saved mission or the HUD data.

`+map` is a developer shortcut: it skips the normal briefing/shop pass that
populates New Job's starting equipment. For the separate wheel-input check the
mission's standard starting Blackjack was temporarily enabled (that hook is not
committed); the final capture above is from the unmodified build and therefore
shows `Unwielded`. Starting the mission through the normal menu/shop flow
populates the real starting loadout. The first slice is verified at 1920x1080
only; 16:10 and 21:9 scaling and the mission-library reskin remain design work.

## HUD

The game remains the subject. The HUD stays at the edges, leaving the centre
for movement, shadows and doors.

- **Top left — objective.** One primary objective in a strong condensed face,
  introduced by a rotated brass marker. Long objectives wrap to two lines; a
  mission with no active objective removes the block instead of leaving a
  decorative shell.
- **Bottom left — radar and visibility.** The minimap is circular, 310 px at
  1080p, north-up on its rim with the map rotating and the player arrow fixed.
  It shows static walkable geometry, landmarks, and known objectives. Amber
  diamonds are objectives; a small ring marks the player. A dotted halo is the
  player's audible footprint, not an enemy detector.
- **Visibility.** The old lightgem keeps its exact underlying data
  (`lightgem_val`) but becomes a compact eye/lens gauge with the words
  “Hidden in shadow”. It is not colour-only.
- **Bottom right — equipment.** The equipped item and two frequently used
  consumables are shown; health is present only when it needs attention. The
  old dynamic-HUD rules remain the source of truth.
- **Context.** The interaction prompt is one keycap and one verb near the
  reticle, e.g. `E  Pick up — Coin purse`.
- **Top right — consequence.** “No one knows you are here” is a quiet status
  line. It must come from existing detection data and must never use a radar
  blip to reveal an unseen guard.

The design deliberately does **not** put guard or loot blips on the minimap.
That would change stealth. Enemy markers should only appear if an existing
game mechanic explicitly reveals them, and then through the same data path as
the world marker.

### Minimap rules

1. North is a fixed rim label; the map rotates inside the fixed player arrow.
   A north-up alternative is acceptable later, but heading-up is the default
   because it matches the GTA reading habit.
2. Draw geometry first, landmarks second, known objective blips third. Keep a
   dark scrim under lines and limit the radar to about a quarter of the screen
   height.
3. Everything inside the radar must be already-known information. Do not leak
   unvisited rooms, movable property, guards, or objective completion before
   the game reveals it.
4. The ring, not colour alone, carries the objective and player roles. At
   reduced opacity or colour-blind viewing the shapes still differ.
5. Honor the existing HUD visibility and opacity settings. Hide the radar when
   the HUD is hidden; do not create a separate always-on overlay.

### Proposed game data seam

The prototype's map is deliberately a drawing, not a fake implementation.
The in-engine version needs a small read-only model, separate from the GUI:

```text
DarkmodMapModel (built at map load)
  static geometry, walkable areas, doors / landmarks, map bounds
  world-to-map transform
  known objective positions
  player position and yaw
```

`DarkmodRadarPainter` or an equivalent GUI layer consumes that model. It should
not read mission scripts or inspect entities directly. Geometry extraction can
be baked once per map into an ignored local cache; no mission asset format or
savegame field should change. Start with the static geometry layer; add
landmarks and objective baking only after the coordinate transform is verified.

## Mission library

The mission list is rebuilt around one clear decision rather than a column of
old buttons:

- **Left rail.** Six persistent destinations: play, missions, saves, settings,
  and quit. It stays narrow so the library owns the screen.
- **One featured job.** A large cover area, a single dominant title, one clear
  primary button, and one quiet secondary action. Selecting another row
  updates the feature; it does not open a stack of modal dialogs.
- **The job index.** Compact rows with a small cover, status, save count and a
  clear selected state. Search and filter stay visible. Empty search shows a
  useful message rather than an empty hole.
- **States in the first implementation:** installed / not installed,
  completed / in progress, selected, hover/focus, empty search, download
  in-progress and install failure. Buttons keep explicit verbs and outcomes.

The current `CModMenu` callbacks and state keys are the compatibility surface:
`refreshMissionList`, `onMissionSelected`, `installSelectedMission`,
`onModSearch`, `onModSortMissions`, `loadModNotes`, and the `missionList_*`
keys. The redesign changes presentation, not mission management. An install
still goes through the existing version check and engine-reload flow.

## Tokens

| Role | Value | Use |
|---|---|---|
| Night | `#04090B` | Page ground, radar rim |
| Deep water | `#071316` | Panels and dark map areas |
| Ink panel | `#0B1B1E` | Art and map blocks |
| Porcelain | `#EDF0E8` | Primary text, player arrow |
| Muted | `#A6B6B0` | Metadata, secondary copy |
| Brass | `#D6A04B` | Objective, selected state |
| Brass highlight | `#F2C77D` | Primary action, focus, player arrow |
| Verdigris | `#64C2B3` | Player status, quiet confirmation |
| Alert | `#E2695A` | Failure / damage, used sparingly |

Type: **Barlow Condensed** for mission titles and HUD objectives, **Barlow** for
copy, metadata and controls. Both are self-hosted under the SIL Open Font
License in [fonts](fonts/). The licensed font files are part of the prototype
only; the engine implementation should bundle the same OFL files with the
game rather than rely on installed system fonts.

## What stays untouched

- TDM's compatibility numbers, mission package format, saves, cvars, input
  bindings and mission scripts.
- The lightgem's meaning and the existing dynamic HUD behaviour. Nightglass
  only presents the same state.
- Existing menu commands and install/restart logic.
- `0.1.0` remains the release tag at its original commit. This prototype is a
  post-release design branch.

## Delivery path

1. **Review this direction and the two prototype screens.** The screens are
   intentionally static in-game concepts; they are not presented as working
   engine screens.
2. **HUD shell slice.** Add a new GUI overlay and switch via a cvar
   (`tdm_ui_style=classic|nightglass`, default classic). Bind it to existing
   `player_health`, `player_air`, `lightgem_val`, weapon and inventory state.
   No game code changes. Verify 16:9, 16:10 and 21:9 with `cstAnchor`.
3. **Radar slice.** Implement `DarkmodMapModel`; load static geometry at map
   start; draw a circular, heading-up radar with player and known-objective
   markers. Validate coordinates on several maps, including rotated or
   multi-floor layouts. Do not add enemies.
4. **Mission library re-skin.** Replace the mission screen's visual layout
   while keeping the `CModMenu` state and callbacks. Implement featured job,
   compact rows, search, filter and empty state.
5. **Persistence and performance.** Cache only generated local map textures
   under ignored runtime data; keep HUD updates allocation-free per frame;
   respect reduced motion and HUD opacity.

The finish condition for the in-engine work is a visual smoke test at
1920×1080 and 3840×2160 at 150%, with the old HUD still selectable until the
new one has passed a complete mission-start / pause / inventory flow.
