# darkmod-engine

![Windows x64](https://img.shields.io/badge/platform-Windows%20x64-0078D4?style=flat-square&logo=windows11&logoColor=white)
![Linux x64](https://img.shields.io/badge/platform-Linux%20x64-FCC624?style=flat-square&logo=linux&logoColor=black)
![CMake](https://img.shields.io/badge/build-CMake%203.16%2B-064F8C?style=flat-square&logo=cmake&logoColor=white)

`darkmod-engine` is my independent, diverging game-engine codebase built from
The Dark Mod source (id Tech 4 lineage). The engine's own name and built
executable are **darkmod**. It is not an official The Dark Mod release or an
upstream contribution project.

Windows x64 is the primary development and verified target. Linux x64 is the
other supported CMake target. macOS is not an active target; the obsolete
Xcode-era source was removed from the tree.

## Current state

- Active line: `main`
- Imported upstream snapshot: tag `upstream-r11443`, SVN r11443
- Official development runtime: local, ignored `runtime/` (`dev17649-11412`)
- Build output: ignored `build/`
- Cleanup applied: 85 dead or off-platform files removed from the original tree
- Windows x64 Release: built, linked, and launch-smoke-tested
- Engine architecture work: see [docs/engine](docs/engine)

Upstream is now a **read-only reference**, not a branch to keep merged. There
is no automatic upstream sync, no mirror-update push, and no pull request to
the upstream project. To see what they added, run the checker:

```powershell
python scripts/check_upstream.py
```

It fetches only remote-tracking information and prints new commits since the
latest `upstream-rNNNN` snapshot tag. It does not merge, cherry-pick, push, or
change a local branch. Taking a commit is a separate choice; see
[docs/engine/UPSTREAM_SYNC.md](docs/engine/UPSTREAM_SYNC.md).

## Build on Windows (primary)

### 1. Requirements

- Windows 10/11 x64
- Git
- Python 3.x (standard library only, for the repository scripts)
- CMake 3.16 or newer
- Visual Studio 2022 (IDE or Build Tools) with the **Desktop development with
  C++** workload and a Windows SDK
- OpenGL 3.2-capable graphics for running the game

If you want the optional in-engine tools, add the **C++ MFC for latest v143
build tools** component. The runtime-only build below does not need MFC.

The working copy was verified with Visual Studio 2022 Build Tools 17.14,
MSVC 19.44, Windows SDK 10.0.26100, and CMake 3.28.

The Windows x64 Release build was launched on 2026-12-31. The process stayed
responsive with the window title `darkmod 2.15/64`, loaded its local runtime,
and created `Darkmod.cfg` and `Darkmod.log`. That is a launch smoke test, not a
full gameplay or mission test.

### 2. Get the source and its ignored inputs

```powershell
git clone https://github.com/vecnode/darkmod-engine.git
cd darkmod-engine
```

Two kinds of input are intentionally outside Git:

- **Third-party libraries** go in `ThirdParty/artefacts/`. Upstream's
  [mirror README](docs/upstream/mirror-readme.md) explains the official SVN
  checkout. This working copy uses the r11443 `windows_64` configuration and
  `tdm_deploy` payload from that tree. The directory is ignored.
- **Official game assets** go in `runtime/`. Use the official development
  installer and select the 2.15 development build. The installed
  `dev17649-11412` runtime is already local; it is not distributed by this
  repository.

`runtime/` is disposable: it contains the official assets, local
configuration, logs, and the executable we build. It must stay ignored.

### 3. Configure and build

From the repository root:

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
```

`-DWITH_TOOLS=OFF` skips the MFC-dependent editor tools and keeps the build to
the runnable engine. If MFC is installed and you want those tools, omit it.
CMake's post-build step copies the executable and `glprogs/` shaders into
`runtime/`.

Expected result:

```text
runtime\darkmod.x64.exe
```

The build directory, generated version header, downloaded artefacts, and game
data are not tracked.

### 4. Run

```powershell
cd runtime
.\darkmod.x64.exe
```

The first launch creates or updates local configuration in `runtime/`. Keep
that directory out of commits.

## Build on Linux

The upstream [COMPILING.txt](COMPILING.txt) lists the packages. The CMake path
is the cross-platform route:

```bash
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release -DWITH_TOOLS=OFF
cmake --build build/linux --parallel
cd runtime && ./darkmod.x64
```

The Linux build also needs the matching third-party artefact tree and the
official runtime assets. Upstream's default is GCC with C++17 and CMake 3.16+.
Linux is a maintained target in the shared CMake code, but this working copy
has so far been compiled and run on Windows only.

macOS is not an active target and its obsolete Xcode-era source has been
removed. Do not treat macOS as a working build.

## Repository map

| Path | Purpose |
|---|---|
| `cm/`, `framework/`, `game/`, `idlib/`, `renderer/`, `sound/`, `ui/` | Engine source |
| `sys/` | Platform, compiler project, and resource support |
| `glprogs/` | Runtime shader data copied into `runtime/glprogs` |
| `tests/` | Test support |
| `tools/` | Optional tools, editors, importers, and compilers |
| `ThirdParty/` | Dependency recipes and patches; downloaded artefacts are ignored |
| `runtime/` | **Ignored** official dev assets, local config, and built executable |
| `build/` | **Ignored** compiler output |
| `scripts/` | Fork automation, including the read-only upstream checker |
| `docs/engine/` | Naming, layout, audit, upstream, and asset decisions |
| `.github/` | Fork workflows and repository automation |

The [root layout contract](docs/engine/ROOT_LAYOUT.md) defines the fixed
lowercase target structure. The source tree has not yet been moved into that
layout; the contract records the migration order and its upstream-merge cost.

## Working on the engine

- The `darkmod` naming rules and first identity slice are in
  [NAMING.md](docs/engine/NAMING.md). Upstream licence and attribution
  headers are never removed by a rebrand.
- The evidence-backed cleanup candidates are in
  [REPO_AUDIT.md](docs/engine/REPO_AUDIT.md). Optional tooling is not dead
  merely because the runtime build does not need it.
- Agent and contributor working rules are in [AGENTS.md](AGENTS.md).
- Official game assets remain local. The public
  [darkmod-assets](https://github.com/vecnode/darkmod-assets) repository is
  only a tracking list with package names, sizes, entry counts, and hashes:
  no binaries, and no personal or credit information. See
  [ASSETS_PLAN.md](docs/engine/ASSETS_PLAN.md).

## Licence

The upstream source is a composite work: GPLv3-or-later with additional Doom
3 terms and BSD notices, plus separately licensed third-party components.
Read [LICENSE.txt](LICENSE.txt) and [NOTICE.md](NOTICE.md). Fork modifications
are provided under the same GPLv3-or-later terms, subject to the original
notices. Game assets are not part of this repository and remain under their
own official terms; the public asset inventory does not relicense them.
