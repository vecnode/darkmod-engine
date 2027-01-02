# Reloading content in a running game

The engine already has in-game reload commands. There is no automatic file
watcher: save the file, open the console (the console key is bound in
`DarkmodKeybinds.cfg`), run the command, look at the result. `reloadScript`
is the exception that is destructive: it restarts the current map.

| Console command | What it reloads | Notes |
|---|---|---|
| `reloadGLSLprograms [name]` | GLSL programs from `glprogs/` | With a name, regenerates one `GLSLProgram` (the program's internal name, not a file path). Without, regenerates all of them. Registered in [RenderSystem_init.cpp:439](../../renderer/RenderSystem_init.cpp#L439); implemented by [`GLSLProgramManager::Reload` / `ReloadAllPrograms`](../../renderer/backend/GLSLProgramManager.cpp#L118). |
| `reloadDecls [all]` | Declaration files, including materials (`.mtr`) | Without `all`, only files whose timestamp changed are reparsed. `all` forces every loaded declaration file. It does not discover new files. See the comment above [`ReloadDecls_f`](../../framework/DeclManager.cpp#L1738). |
| `reloadImages [all]` | Images whose source file changed | `all` forces; `bump` limits to normal maps; calls the game's `OnReloadImages` after the reload. |
| `reloadGuis [all]` | GUI files whose timestamp changed | `all` forces. |
| `reloadLanguage` | Localisation dictionary. | |
| `reloadScript` | Scripts are reloaded by restarting the current map. | Destructive to the current session state. |
| `reloadmap-diff` | A map diff sent through the DarkRadiant automation connection. | Not a console command for humans; used by the DarkRadiant live-update path in the automation handler. |

## The daily loop

1. Edit a file in `glprogs/` (shader) or `materials/` (material declaration).
   The file the engine sees must be the file you edited: a loose file in the
   runtime or FM tree, not a member of a packed `.pk4`. (A changed timestamp
   inside a packed archive does not turn into a changed loose file.)
2. In the game console run `reloadGLSLprograms` or `reloadDecls` (use `all` if
   the timestamp is not picked up).
3. For a material, also run `reloadImages` if you changed the texture it uses.

`reloadDecls` reloads declarations in place; a material that names a program
goes through `GLSLProgramManager` again when the material is reparsed. Shader
source changes do not need a map restart.

## What is covered by a test

`darkmod.smoke.map` (see [TESTING.md](TESTING.md)) loads the starting map,
runs `reloadGLSLprograms`, then `reloadDecls all` on a live map, takes a
screenshot afterwards, and requires the engine to exit with status 0. That
guards the basic "reload on a running map" path. It does not compare the
pixels after the reload, so it cannot tell whether a particular changed
shader took visible effect; that would be the next step (a golden-image
comparison).

## What is still missing

- No file watcher: reload is a console command, not automatic on save.
- No per-material reload: `reloadDecls` operates on whole declaration files.
- No command that validates all material and declaration files with line
  numbers. A failing parse goes through the normal declaration warnings.
