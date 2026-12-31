# Repository audit: cleaned tree

Baseline audited: upstream commit `95f060e60`, SVN r11443, on 2026-12-31.
The upstream baseline had **1,883 tracked files**. On 2026-12-31, **85
obsolete or dead files were removed** from the divergent fork; see the
cleanup log below. A further **10 CI-only files** (`.github/workflows/`,
`CiScripts/`, and `appveyor.yml`) were removed when the repository adopted a
no-CI policy. The remaining baseline paths are the live engine, optional
tools and data, and disabled debug code that has not yet been retired.

This audit is evidence-based but not a formal proof. It combines the tracked
tree, CMake source selection, Visual Studio project membership, and reference
checks with `git grep`. The Windows x64 runtime build was re-run successfully
after the cleanup.

## Removed on 2026-12-31

These files were not part of either supported default CMake build and had no
live caller. Their removal also removes their old build-list entries and, for
`framework/async`, two unused debugger includes.

| Removed group | Files | Reason |
|---|---:|---|
| `framework/async/` | 12 | CMake had explicitly removed it as dead code. Only two debugger headers still included it, and neither used its types; those includes were removed too. |
| `game/Game_network.cpp`, `game/MultiplayerGame.cpp` | 2 | Inherited multiplayer implementation explicitly excluded from both CMake and the Visual Studio project. No includes or call sites remained. |
| `idlib/math/Simd_AltiVec.cpp` | 1 | Obsolete PowerPC/Altivec SIMD implementation, explicitly excluded. |
| `sys/win32/win_gamma.cpp` | 1 | Obsolete, explicitly excluded Windows gamma implementation. |
| `sys/linux/dedicated.cpp`, `sys/linux/test_scheduler.c`, `sys/posix/platform_osx.cpp` | 3 | Explicitly removed from the Linux source list; obsolete dedicated/platform leftovers. |
| `tools/edit_stub.cpp`, `tools/decl/DialogEntityDefEditor.cpp`, `tools/common/RenderBumpFlatDialog.cpp` | 3 | Explicitly excluded from both tools configurations and not in the Visual Studio project. |
| `sys/msvc/properties/unused/` | 6 | Directory marked `unused`, no references in any project. |
| `sys/stub/` | 4 | No build inclusion and no references outside the directory; old porting stub. |
| `sys/osx/` | 53 | Obsolete Xcode/Doom3-era macOS tree, outside CMake. macOS is now a declared future target, but that old tree is not a usable modern port; Git history retains it as reference. |
| **Total** | **85** | All deletions are in one reviewed commit; the Release runtime build still links. |

No test, optional tool that builds and runs, third-party recipe, installer, or
packager was deleted merely for being outside the minimal runtime.

## A correction: `game/gamesys/Callbacks.cpp` is live

An earlier version of this audit listed `game/gamesys/Callbacks.cpp` as a dead
candidate because CMake excludes it from its standalone source list. That was
wrong. `game/gamesys/Class.cpp` deliberately does:

```cpp
// generated file - see CREATE_EVENT_CODE
#include "Callbacks.cpp"
```

It is generated event-dispatch code compiled as part of `Class.cpp`. CMake
must not compile it a second time, but the file is required. It was kept, and
its CMake exclusion now carries a comment explaining why.

## Remaining excluded code: optional debugging

`game/gamesys/TypeInfo.cpp` and `game/gamesys/TypeInfo_GenHelper.cpp` are
still excluded. They belong to the optional `ID_USE_TYPEINFO` debugging path,
which is disabled by default in `framework/BuildDefines.h`. The related
`TypeInfo/` generator (3 files) and `TypeInfo.h` API are also still present.
The header is referenced by live source, and the generator is useful if that
debugging path is ever revived. This group is not dead enough to delete
without also removing or refactoring the debug feature; that is a product
decision, not a file-cleanup step.

## Not dead, but optional

| Area | Why it remains | Use / decision |
|---|---|---|
| `tools/` (excluding the removed three files) | Editors, importers, and compilers. Windows enables tools by default with MFC; Linux's default CMake keeps them off. | Optional development tools. Use `-DWITH_TOOLS=OFF` for the runtime-only build, which is verified here. |
| `tests/` | Test support. | Keep; tests are maintenance infrastructure. |
| `thirdparty/` | Dependency recipes, patches, and profiles. The downloaded `artefacts/` directory is ignored and local. | Needed to rebuild dependencies; not runtime code itself. |
| `tdm_installer/` | Standalone official game installer/updater. | Functional separate program. It is how local official assets are maintained; not part of the engine executable. |
| `tdm_package/` | Standalone upstream release packager. | Functional separate program; not part of the runtime. |
| `CiScripts/`, `appveyor.yml`, `.github/` | Old upstream CI/build helpers. | **Removed** on 2026-12-31. The fork has no CI; local CMake and the Windows launcher replace this workflow. |
| `mayaimport/` and its project files | Legacy Maya exporter DLL; the game has optional dynamic import code and references the header, but CMake does not build it. | Optional legacy tool, not runtime-critical. |
| `glprogs/` | Runtime shader data. | Required; copied to `runtime/glprogs` by the build. |
| `docs/upstream/mirror-readme.md` | Original mirror README, moved out of `.github/` so the fork README is GitHub's landing page. | Provenance documentation. |

## How to judge the next candidate

Three questions give different answers:

1. **Needed to run:** compiled engine code, runtime shaders, platform exports,
   third-party binaries/libraries, and official assets in ignored `runtime/`.
2. **Needed to build from source:** engine sources, CMake/MSVC metadata, and
   third-party build inputs; tools and tests can be disabled.
3. **Needed for the project:** tests, docs, packaging, and optional
   tooling. They are optional for a player build but still useful.

Before another deletion: check includes and generated-include cases such as
`Callbacks.cpp`, search project files, remove one coherent group, rebuild on
every supported target, and run the launch smoke test. Git history keeps
every removed file if a feature is ever revived.
