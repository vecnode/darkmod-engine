# darkmod naming

Status: naming contract for the fork. The first product-boundary slice is
merged on `main`; the Windows x64 Release build and launch smoke test passed.
This does not claim that every identifier has already been renamed.

The fork's engine is called **`darkmod`**, all lowercase, not `TheDarkMod`,
`The Dark Mod`, or `thedarkmod`. The name is used for the project's own
identity. The original project and its assets remain The Dark Mod and must
still be identified accurately as the upstream origin.

## Product and build spelling

| Surface | Own spelling |
|---|---|
| Product name in fork-owned text | `darkmod` |
| CMake project and executable target | `darkmod` |
| Built executable | `darkmod.x64` or `darkmod.x86` (`.exe` on Windows) |
| Window title and runtime application name | `darkmod` |
| CMake option prefix, new own options | `DARKMOD_*` |
| Existing upstream `TDM_*` compatibility names | Keep until deliberately migrated |
| New C++ engine types | `Darkmod...`, following the capital `D` already used by existing `DarkMod` game classes; do not add another `TheDarkMod` spelling |

The product spelling is lowercase. C++ type names still follow normal source
conventions; the fork does not try to write class names in all lowercase.
Existing classes with `DarkMod`/`Darkmod` spelling are not mass-renamed just
for cosmetics.

The binary rename is intentionally independent of the file format. Keep
`Darkmod.cfg` and the other existing configuration names during the first
step so a test runtime and existing user settings do not break merely because
the executable changed name.

## What this rename does not touch

- Upstream copyright, GPL, BSD, and third-party licence headers remain. Their
  "The Dark Mod" and id Software attributions are legal provenance, not
  product branding to erase.
- `readme.md`, `notice.md`, and upstream documents may still say "The Dark
  Mod" when they refer to the upstream project or its official asset set.
- Upstream `TDM_*` macros, file and protocol identifiers, game-directory
  names, shader/package names, and asset format identifiers are not renamed
  in a branding pass. Many are compatibility interfaces.
- The upstream `trunk` branch, official upstream remote, and `git-svn-id`
  mapping keep their original names.

## Initial identity slice

The first reviewable source change is limited to the real product boundary:

1. Rename the CMake project and executable target from `TheDarkMod` to
   `darkmod`.
2. Set consistent lowercase x64/x86 output names in CMake and in the MSVC
   executable-name property sheets.
3. Change the runtime application name constants from "The Dark Mod" to
   `darkmod` and the own console engine-version label accordingly.
4. Keep licence notices, upstream classes, mission compatibility checks, and
   asset-related identifiers unchanged.

`GAME_NAME` is not only a title string: it feeds demo-file magic, server
descriptions, file-system descriptions, and network/game-name comparisons.
`GAME_VERSION` is also exposed as the game's `gamename`. That slice therefore
needs a build and a smoke test before it lands on `main`. Old official TDM
binaries and the own build can coexist in the test runtime; the official
installer may still refer to its original executable names.

The CMake and MSVC names are only the first slice. Renaming a class or a
subsystem is worthwhile only when the new name carries a real ownership or
design improvement; cosmetic global replacement would make upstream merges
and licence review harder without improving the engine.
