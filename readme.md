# darkmod-engine

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4?style=flat-square&logo=windows11&logoColor=white)
![Linux x64](https://img.shields.io/badge/Linux-x64-FCC624?style=flat-square&logo=linux&logoColor=black)
![macOS target](https://img.shields.io/badge/macOS-target-000000?style=flat-square&logo=apple&logoColor=white)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Engine tests](https://img.shields.io/badge/tests-doctest%20in--engine-6B7280?style=flat-square&logo=checkmarx&logoColor=white)

`darkmod-engine` is my independent, diverging game engine based on The Dark
Mod source (id Tech 4 lineage). The engine's own name and executable are
**darkmod**. It is not an official The Dark Mod release.

Windows is the primary development platform. Linux uses the same engine and
CMake build. macOS is a declared target, not a finished port yet; see
[Platform status and effort](#platform-status-and-effort).

## Current state

- Active branch: `main`
- Archived upstream snapshot: tag `upstream-r11443` (SVN r11443); no upstream remote is configured
- Build identity: product version and commit are generated from Git at build time
- Official development runtime: local, ignored `runtime/` (`dev17649-11412`)
- Build output: ignored `build/`
- Cleanup applied: 85 dead or off-platform files plus the old CI files removed
- Windows x64 Release: built, linked, and launch-smoke-tested
- Continuous integration: **none**; nothing is scheduled or uploaded

Upstream is archived provenance only. The imported snapshot is kept as tag
`upstream-r11443` and the preserved `refs/remotes/upstream/trunk` ref; there
is no upstream remote, update checker, automatic merge or pull request. See
[docs/engine/UPSTREAM_SYNC.md](docs/engine/UPSTREAM_SYNC.md).

## Build on Windows (primary)

### Requirements

- Windows 10/11 x64
- Git
- Python 3.x, standard library only, for the repository scripts
- CMake 3.16 or newer
- Visual Studio 2022 (IDE or Build Tools) with **Desktop development with C++**
  and a Windows SDK
- OpenGL 3.2-capable graphics to run the game

The optional MFC-dependent tools additionally need **C++ MFC for latest v143
build tools**. The runtime build below deliberately skips them.

The working copy was verified with Visual Studio 2022 Build Tools 17.14,
MSVC 19.44, Windows SDK 10.0.26100, and CMake 3.28.

### 1. Get the source and its ignored inputs

```powershell
git clone https://github.com/vecnode/darkmod-engine.git
cd darkmod-engine
```

Two inputs are intentionally outside Git:

- **Third-party libraries** live in `thirdparty/artefacts/`. Upstream's
  [mirror readme](docs/upstream/mirror-readme.md) explains the official SVN
  checkout. This working copy uses the r11443 `windows_64` configuration and
  `tdm_deploy` payload from that tree. The directory is ignored.
- **Official game assets** live in `runtime/`. Install the official 2.15
  development build there with the official installer. `dev17649-11412` is
  already installed locally. These files are not distributed by this
  repository.

`runtime/` also holds local configuration, logs, and the built executable. It
is disposable and must stay ignored.

### 2. Configure and build

From the repository root:

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
```

`WITH_TOOLS=OFF` skips the optional MFC-dependent tools and builds the runnable
engine. With MFC installed, omit it if the tools are wanted. The post-build
step copies the executable and shaders into `runtime/`.

Expected result:

```text
runtime\darkmod.x64.exe
```

For a fresh directory, CMake's `GAME_DIR` default points at this repository's
`runtime/` directory. If you reuse an old build directory from before the
fork's runtime change, reconfigure it with
`-DGAME_DIR=<absolute-path-to-repo>/runtime`.

With CMake 3.21 or newer the same Windows x64 configure/build is available as
presets (`CMakePresets.json`):

```powershell
cmake --preset windows-x64
cmake --build --preset windows-release --parallel
ctest --preset windows-release-tests
```

`windows-debug` builds the Debug configuration; `windows-release-clean`
performs a clean Release rebuild. The presets are optional convenience around
the same CMake project — the commands above remain the canonical path.

### 3. Run

Double-click:

```text
scripts\run-windows.bat
```

It changes to the repository root, configures, builds Release, enters
`runtime/`, and starts `darkmod.x64.exe`. The console stays open on failure.

Or run manually:

```powershell
cd runtime
.\darkmod.x64.exe
```

The Windows x64 Release build was launched and confirmed responsive with
window title `darkmod 2.15/64`; it loaded the local runtime and created
`Darkmod.cfg` and `Darkmod.log`. That is a launch smoke test, not a gameplay
or mission test. Windows can show a SmartScreen prompt for a freshly rebuilt,
unsigned executable; that prompt is for you to decide.

### 4. Local tests

After building, from the repository root:

```powershell
ctest --test-dir build/windows -C Release --output-on-failure
```

`darkmod.unit` runs the standalone doctest executable (no window, GPU, or
game assets). `darkmod.runTests` launches the engine from `runtime/`, runs
the existing in-engine doctest suite through `runTestsAndExit`, and exits
with a failure status CTest can read. Details and the way to add cases are
in [docs/engine/TESTING.md](docs/engine/TESTING.md). Tests are local only;
this repository has no hosted CI.

## Platform status and effort

The same engine source and one CMake project can serve Windows, Linux, and
macOS, but each OS needs its own platform layer. Sharing C++ gameplay,
renderer, audio, asset, and file-format code is realistic. Making the
compile-time platform code identical is not.

| Platform | Status in this working copy | Work required | Relative difficulty |
|---|---|---|---|
| **Windows x64** | Primary and verified build | Keep MSVC, MSBuild, and MSVC-specific branches healthy | Done |
| **Linux x64** | Upstream-supported path; not rebuilt in this copy | Install GCC/Clang, CMake, X11/GLFW and the other development packages; supply `linux_64` third-party artefacts; resolve any post-fork build errors; add a desktop smoke test | Low to moderate |
| **macOS** | Target only; not implemented | Add a modern macOS platform layer and CMake platform branch, replace X11/Xf86-specific includes where they leak into shared Linux code, link Cocoa/GLFW/OpenGL frameworks, handle `.dylib` loading, framework dependencies, bundle layout, and later signing/notarization; test on real Mac hardware | High; this is a port, not a switch |

The old Xcode-era macOS tree was deleted because it was not part of the
current build. Git history preserves it as reference only. The current GLFW
window code lives in `sys/linux/` and the Linux CMake branch links X11
libraries, so macOS must not be treated as supported until a Mac build and
run exist. Details are in
[docs/engine/CROSS_PLATFORM.md](docs/engine/CROSS_PLATFORM.md).

## Build on Linux

Install a C++17 compiler, CMake 3.16+, and the Linux packages listed in
[compiling.txt](compiling.txt). CPU-graphics development libraries must match
the `linux_64` third-party artifact set. Then:

```bash
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release -DWITH_TOOLS=OFF
cmake --build build/linux --parallel
cd runtime && ./darkmod.x64
```

The command shape is the same as Windows. This working copy has not yet been
compiled or run on Linux; report a Linux build as verified only after doing
that on a Linux host.

## Tests

The engine embeds a [doctest](https://github.com/doctest/doctest) unit-test
suite in `idlib`, the renderer, and other engine code. The `runTests` engine
console command runs it; `runTests --help` lists doctest options.

There is no CI, no hosted test badge, and no scheduled test job. The tests
badge is descriptive. Run builds and tests locally or ask for them
explicitly; do not expect a push to trigger automation.

## Repository map

| Path | Purpose |
|---|---|
| `cm/`, `framework/`, `game/`, `idlib/`, `renderer/`, `sound/`, `ui/` | Engine source |
| `sys/` | Platform, compiler project, and resource support |
| `glprogs/` | Runtime shader data copied into `runtime/glprogs` |
| `tests/` | In-engine doctest support |
| `tools/` | Optional tools, editors, importers, and compilers |
| `mayaimport/`, `typeinfo/` | Optional legacy/debugging helpers, not part of the runtime build |
| `tdm_installer/`, `tdm_package/` | Standalone upstream installer and packager |
| `thirdparty/` | Dependency recipes and patches; downloaded artefacts are ignored |
| `runtime/` | **Ignored** official dev assets, local config, and built executable |
| `build/` | **Ignored** compiler output |
| `scripts/` | Local build/run and read-only upstream-check helpers |
| `docs/engine/` | Naming, layout, cross-platform, audit, upstream, and asset decisions |

Root directory names and project-owned root filenames are lowercase. The two
intentional exceptions are `CMakeLists.txt`, whose name CMake requires
exactly, and `AGENTS.md`, the agent-instruction convention. C++
class/source filenames inside the tree retain their established mixed-case
names; a blind rename would break case-sensitive includes on Linux without
architectural benefit. See [Root layout](docs/engine/ROOT_LAYOUT.md).

## Development policy

- `darkmod` naming rules: [NAMING.md](docs/engine/NAMING.md)
- Cleanup evidence and status: [REPO_AUDIT.md](docs/engine/REPO_AUDIT.md)
- Agent and contributor rules: [AGENTS.md](AGENTS.md)
- Official assets and prebuilt third-party artefacts stay ignored in this
  repository. They are archived with manifests, catalogs and licences in the
  Hugging Face dataset
  [vecnode/darkmod-assets](https://huggingface.co/datasets/vecnode/darkmod-assets).
  Its mesh previews can be browsed with pictures in the
  [Dark Mod Asset Atlas](https://huggingface.co/spaces/vecnode/darkmod-asset-atlas).
  The former public GitHub list has been retired. See
  [ASSETS_PLAN.md](docs/engine/ASSETS_PLAN.md).

There is no GitHub Actions, AppVeyor, or scheduled CI in this repository.
The old `CiScripts/` and AppVeyor definitions were removed; local development
uses CMake directly, the Windows batch launcher, and the source-level scripts
in `scripts/`.

## Licence

The upstream source is a composite work: GPLv3-or-later with additional Doom
3 terms and BSD notices, plus separately licensed third-party components.
Read [license.txt](license.txt) and [notice.md](notice.md). Fork modifications
are provided under the same GPLv3-or-later terms, subject to the original
notices. Game assets are not part of this repository and remain under their
own official terms; the asset dataset does not relicense them.
