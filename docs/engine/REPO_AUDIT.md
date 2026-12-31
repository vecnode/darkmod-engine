# Repository audit: what is needed, what is not

Baseline audited: upstream commit `95f060e60`, SVN r11443, on 2026-12-31.
The upstream baseline has **1,883 tracked files**. Fork-owned documentation,
scripts, and the CI workflow are additional and are not part of this count.

This is a static audit, not a compiler-verified dead-code proof. It compares
the tracked tree with the paths the Windows and Linux CMake configurations
select, then checks obvious references with `git grep`. An apparent candidate
stays in Git until its dependencies are understood and a clean build passes.

## Rough inventory

Using CMake's source extensions and its Windows `WITH_TOOLS=ON` and Linux
`WITH_TOOLS=OFF` default selections, the union is about **1,365 tracked files**
that are included in at least one standard CMake build graph. That is a broad
developer union, not the minimum runtime. It includes headers and optional
engine tools.

The remaining tracked paths are mostly one of:

- runtime data: 93 shader files under `glprogs/` (not C++-compiled, but copied
  by the build and required to run);
- build metadata and helper scripts;
- dependency recipes, patches, and optional third-party build inputs under
  `ThirdParty/`;
- two separate upstream programs, `tdm_installer` (94 files) and `tdm_package`
  (26 files);
- optional/legacy code and resources not selected by the default CMake build;
- platform resources, licences, docs, and the fork-owned files.

The count is only a navigation aid. A file can be essential at runtime without
being a C++ translation unit, and a file can sit in a default source glob
without being referenced.

## Strong dead-code candidates

These have explicit evidence in the current tree. They are candidates to
remove from the fork after the baseline build, not an instruction to delete
them blindly.

| Candidate | Files | Evidence / caution |
|---|---:|---|
| `framework/async/` | 12 | CMake labels it dead code and removes it from the source list. Two debugger headers still include its headers, so those includes or the debugger path must be untangled first. |
| `game/Game_network.cpp`, `game/MultiplayerGame.cpp`, `game/gamesys/Callbacks.cpp` | 3 | Explicitly excluded from CMake source lists. Mostly inherited multiplayer paths; check class declarations before removal. |
| `game/gamesys/TypeInfo.cpp`, `game/gamesys/TypeInfo_GenHelper.cpp` | 2 | Explicitly excluded. The optional `ID_USE_TYPEINFO` generator path is disabled by default. The public TypeInfo API/header is still referenced elsewhere, so do not mistake those references for dead declarations. |
| `idlib/math/Simd_AltiVec.cpp` | 1 | Explicitly excluded; legacy PowerPC/Altivec path. |
| `sys/win32/win_gamma.cpp` | 1 | Explicitly excluded legacy Windows gamma path. |
| `sys/msvc/properties/unused/` | 6 | Directory is named `unused`; no project references found. Deleted with history if no manual project uses it. |
| `sys/stub/` | 4 | No build inclusion or references outside the directory found. Likely an old porting stub. |
| `sys/osx/` | 53 | Pre-modern Xcode/Doom3-era tree, excluded from CMake and not covered by the supported build. It includes macOS-only source and resources. Archive or delete only if macOS support is definitively out of scope. |
| `tools/edit_stub.cpp`, `tools/decl/DialogEntityDefEditor.cpp`, `tools/common/RenderBumpFlatDialog.cpp` | 3 | Removed by the tools CMake configuration and not present in the no-tools graph. |
| `sys/linux/dedicated.cpp`, `sys/linux/test_scheduler.c`, `sys/posix/platform_osx.cpp` | 3 | Explicitly removed from the Linux source list; legacy/dedicated/platform leftovers. |

That is at most about **88** files in the table, and several are coupled to
headers still in use. It is not 88 immediately safe deletions. The smaller
high-confidence core is the group CMake itself blacklists plus the `unused`
property sheets; the old macOS tree is the largest archive decision.

## Not dead, but not needed for a minimal game run

| Area | Why it is there | Decision needed |
|---|---|---|
| `tools/` | Optional editor/importer/compiler utilities. Windows turns tools on by default with MFC; Linux's default CMake build turns them off. | Keep for engine development; consider excluding from a runtime-only build. |
| `ThirdParty/` | Build recipes, patches, and profiles for dependencies. The downloaded `artefacts/` directory is intentionally absent and ignored. | Needed only to build or rebuild dependencies from source. Do not classify as dead. |
| `tests/` | Test support included in build graphs. | Keep; tests are maintenance infrastructure. |
| `tdm_installer/` | Standalone official game installer/updater with its own CMake project. | Not needed by the engine binary. Move to an upstream-tools area or archive if the fork does not ship the official installer. |
| `tdm_package/` | Standalone upstream release packager. | Same decision as the installer. |
| `appveyor.yml`, `CiScripts/` | Upstream Windows CI/build automation. | Not used by this fork's GitHub Actions, but not dead upstream. The lowercase target is `ci/`; keep it until the fork's own CI replaces it. |
| `docs/upstream/mirror-readme.md` | Upstream mirror README, moved out of `.github/` so the fork's root README is GitHub's landing page. | Still provenance documentation. |
| `glprogs/` | Runtime shader data. | Required to run; not dead for lack of C++ compilation. |
| `MayaImport/` | Legacy Maya exporter DLL. The game contains optional dynamic import code and references its header, but CMake does not build it. | Not runtime-critical. Keep as an optional legacy tool or isolate it explicitly. |
| `TypeInfo/` | Standalone type-info generator for a disabled debugging feature. | Optional developer tool; candidates for removal only with the debug path. |

## What "needed" should mean

Three different questions get three different answers:

1. **Needed to run:** compiled engine code, runtime shaders, platform exports,
   third-party binaries/libraries, and official assets in ignored `runtime/`.
2. **Needed to build from source:** the engine sources, CMake/MSVC metadata,
   and third-party build inputs; `tools/` and tests can be disabled.
3. **Needed for the project:** tests, docs, CI, packaging, and optional
   tooling. They are optional for the player build but valuable to maintain.

Future classifications should use those labels. A file is not dead merely
because it is optional or because it lives outside the executable.

## Safe follow-up

1. Build the unmodified baseline on Windows and record the toolchain.
2. Take one candidate group at a time, starting with `sys/msvc/properties/unused`
   and the files explicitly blacklisted by CMake.
3. Remove the source and only now-unused includes/project entries in the same
   reviewed change; build and run the smoke test.
4. For old macOS code, make an explicit product decision first; do not let a
   cleanup silently remove a platform.
5. Re-run this inventory after significant upstream syncs and whenever the
   root-layout migration changes paths.
