# Startup flow: from launch to the first playable frame

Status: current behaviour at tag `0.1.0`, traced from the source and the local
ignored runtime GUI package on 2026-12-31. This is a code-path map, not a
startup-time benchmark. Mission packages can change labels, skip screens or
override GUI files. The paths below are the stock, single-player path.

## The short version

Launching `darkmod` does **not** load a playable level. It initialises the
engine, opens the window and OpenGL context, loads the game DLL, scans the
mission catalog, loads the main-menu GUI and enters the main menu.

Selecting a different mission is a larger operation than it looks: the game
writes `currentfm.txt` and runs `reloadEngine menu`, which shuts down and
re-initialises the game layer. The main menu then comes back with that mission
active. This is an engine reload, not a map load.

The chosen mission's map is loaded only after the pre-game screens. At
`START_GAME` the menu queues a `map <name>` command. That command eventually
reaches `idSessionLocal::ExecuteMapChange`, which shows the loading screen,
loads the render world and game entities, spawns the player and sets
`mapSpawned = true`.

```mermaid
flowchart TD
    boot["WinMain -> common->Init"] --> init["InitGame<br/>files, config, window, UI"]
    init --> dll["Load game DLL + session<br/>scan missions; build main menu"]
    dll --> menu["Main menu<br/>MAINMENU_NOTINGAME"]
    menu -->|New Mission| select["Mission list<br/>MOD_SELECT"]
    select -->|Select Mission| restart["Write currentfm.txt<br/>reloadEngine menu"]
    restart --> init
    menu -->|Start Mission| pregame["Skippable pre-game chain<br/>briefing video -> briefing -> difficulty -> shop"]
    pregame --> start["START_GAME<br/>queue map command"]
    start --> loading["Loading screen<br/>ExecuteMapChange"]
    loading --> play["Gameplay<br/>mapSpawned = true"]
```

## Screen by screen

| Step | What the player sees | What the engine is doing | Is a level loaded? |
|---|---|---|---|
| 1 | Early console may exist briefly; the game window appears | `WinMain` calls `common->Init`. `idCommonLocal::InitGame` reads the active mission, loads configuration, opens the window and renderer, loads the game DLL and initialises the session. | No playable map. `idGameLocal::Init` registers game systems and calls `CMissionManager::Init`; that scans mods, initialises the mission database and reads starting-map metadata. No BSP/world has been loaded. |
| 2 | Main menu, usually after the startup intro event | `session->StartMenu(true)` creates or reuses `guis/mainmenu.gui`, activates it and enters `MAINMENU_NOTINGAME`. | No playable map. The menu is a GUI, not a loaded level. |
| 3 | **New Mission** list (`MOD_SELECT` / `NewGameMenuState`) | The GUI sets `targetmode = MM_STATE_MOD_SELECT`; the GUI's `NewGameMenuState` calls `refreshMissionList`, which reloads and sorts the installed-mission list. Selecting an entry calls `onMissionSelected` and fills its details. | Still no level. Only mission metadata, screenshots and readme text are being read. |
| 4 | Mission Selected dialog, then the game restarts | **Select Mission** calls `installSelectedMission`; after the version check, `CMissionManager::InstallMod` writes `currentfm.txt`. OK calls `darkmodRestart` -> `SetupReloadEngine`, which queues `reloadEngine menu`. `Com_ReloadEngine_f` shuts down and re-initialises the game layer, then starts the menu again. | No level load. This is a full game-layer reload so the filesystem and mission manager pick up the newly selected mission. |
| 5 | Main menu again, now with the selected mission available | **Start Mission** calls `onstartmissionclicked`: resets the campaign mission index to 0, clears persistent pre-game information, recreates the main-menu GUI and requests the briefing start state. | Still no level. |
| 6 | Briefing video, briefing text, objectives/difficulty, shop | The menu state machine follows `MAINMENU_NOTINGAME -> BRIEFING_VIDEO -> BRIEFING -> DIFF_SELECT -> SHOP -> START_GAME`. A mission can disable states, in which case the resolver skips them. | No BSP/world. The GUI reads mission data such as the briefing xdata and changes pre-game mission state. `mapSpawned` is still false. |
| 7 | Loading screen, which may be custom for the mission | At `START_GAME` the code chooses the map (mission override first, otherwise the mission/campaign starting map) and queues `map <name>`. `Session_Map_f` validates the map file and calls `StartNewGame` -> `MoveToNewMap` -> `ExecuteMapChange`. That loads the map-specific `guis/map/<map>.gui` or the default loading GUI, releases the cursor, loads the render world, initialises/spawns game entities, runs ten settling frames and finishes the progress bar. | **Yes.** `rw->InitFromMap` loads the render world; `game->InitFromNewMap` loads the game map and populates entities; `SpawnPlayer` creates the player. |
| 8 | First playable frame | `ExecuteMapChange` switches back to the game sound world, clears queued input, sets `mapSpawned = true` and returns to the normal frame loop. | The level is live. |

## Where this happens in the code

### 1. Boot and construction

- Windows entry and the main loop: [win_main.cpp:1037](../../sys/win32/win_main.cpp#L1037).
- Top-level engine initialisation: [Common.cpp:2798](../../framework/Common.cpp#L2798). The game-specific initialisation is [Common.cpp:2952](../../framework/Common.cpp#L2952); it opens the renderer before loading the game DLL and calls `session->Init()` at line 3058.
- One-time game setup and mission catalog scan: [Game_local.cpp:443](../../game/Game_local.cpp#L443) and [MissionManager.cpp:164](../../game/Missions/MissionManager.cpp#L164). Reading the starting map and campaign map sequence happens here, not at map load.
- Session setup: [Session.cpp:3271](../../framework/Session.cpp#L3271). Normal startup calls `StartMenu(true)` from [Common.cpp:2878](../../framework/Common.cpp#L2878) when the command line did not queue commands.
- Menu creation and activation: [Session_menu.cpp:85](../../framework/Session_menu.cpp#L85) and [Session_menu.cpp:137](../../framework/Session_menu.cpp#L137).

### 2. Mission selection and its reload

- The stock GUI's `New Mission` and `Start Mission` actions are in the local
  runtime package `tdm_gui01.pk4` (`guis/mainmenu_main.gui` and
  `guis/mainmenu_newgame.gui`). The package is ignored and is not part of this
  repository.
- C++ handlers for the mission list: [ModMenu.cpp:43](../../game/ModMenu.cpp#L43), with UI model refresh at [ModMenu.cpp:420](../../game/ModMenu.cpp#L420).
- Selecting and saving the active mission: [MissionManager.cpp:977](../../game/Missions/MissionManager.cpp#L977) and [MissionManager.cpp:1035](../../game/Missions/MissionManager.cpp#L1035).
- Restart request: [ModMenu.cpp:515](../../game/ModMenu.cpp#L515) -> [CmdSystem.cpp:766](../../framework/CmdSystem.cpp#L766) -> [Common.cpp:1654](../../framework/Common.cpp#L1654).
- Starting the selected mission from the main menu: [Game_local.cpp:4948](../../game/Game_local.cpp#L4948).
- Which pre-game states exist and how `FORWARD` maps to the next state: [Game_local.cpp:4167](../../game/Game_local.cpp#L4167) and [Game_local.cpp:4196](../../game/Game_local.cpp#L4196). State skipping is at [Game_local.cpp:4227](../../game/Game_local.cpp#L4227).
- `START_GAME` chooses the map and queues the `map` command: [Game_local.cpp:4293](../../game/Game_local.cpp#L4293).

### 3. Map load

- `map` command entry and file check: [Session.cpp:106](../../framework/Session.cpp#L106).
- New-game spawn data and `MoveToNewMap`: [Session.cpp:1130](../../framework/Session.cpp#L1130).
- `ExecuteMapChange`: [Session.cpp:1444](../../framework/Session.cpp#L1444). The loading GUI is chosen at [Session.cpp:1388](../../framework/Session.cpp#L1388); the loading screen starts at [Session.cpp:1510](../../framework/Session.cpp#L1510).
- Render world load: [Session.cpp:1540](../../framework/Session.cpp#L1540). Game map initialisation: [Game_local.cpp:1905](../../game/Game_local.cpp#L1905). Player spawn and settling frames: [Session.cpp:1570](../../framework/Session.cpp#L1570).
- Loading finishes and gameplay becomes valid: [Session.cpp:1600](../../framework/Session.cpp#L1600), ending with `mapSpawned = true` at line 1650.

## Consequences worth knowing

- A mission selection is a lifecycle boundary. Anything that assumes the
  mission catalog, filesystem search path or mission manager is stable across
  that click is wrong; the engine is deliberately rebuilt there.
- The pre-game screens all run before a playable map exists. Do not tie a
  gameplay-only system to those screens; `DIFF_SELECT`, `SHOP` and briefing
  already live in the game layer with `mapSpawned == false`.
- The menu state machine is currently table-driven but implemented inside the
  8,442-line `Game_local.cpp`. That is a good candidate for a small,
  behaviour-preserving extraction, described in
  [MODERNIZATION_PROPOSAL.md](MODERNIZATION_PROPOSAL.md).
- `r_fullscreen`, window activation and pointer capture are independent of this
  state flow. The pointer problem visible on the pre-game screens is analysed
  in [WINDOW_AND_INPUT_PLAN.md](WINDOW_AND_INPUT_PLAN.md).
