# Root layout contract

Status: target layout, **not yet applied** to the source tree. It is fixed
from this point as the destination for fork-owned work; each migration step
still needs a build and review.

Every top-level directory is lowercase. Files with casing required by a
cross-platform toolchain, and the conventional `README.md`, `LICENSE.txt`,
and `NOTICE.md`, are deliberate exceptions. New top-level directories are not
added casually: an engine concern goes into `engine`, a build helper into
`cmake` or `ci`, and a tool into `tools`.

## Target

```text
darkmod-engine/
├── .github/               workflows and repository automation
├── build/                 IGNORED compiler build trees
├── ci/                    former CiScripts; automation owned by the build/CI layer
├── cmake/                 CMake modules, including former sys/cmake helpers
├── docs/
│   ├── engine/            ownership, naming, layout, audits
│   ├── history/           decision records
│   └── upstream/          optional archived upstream digests
├── engine/                the compiled engine
│   ├── cm/                collision model (the existing name is not "CMake")
│   ├── framework/
│   ├── game/
│   ├── idlib/
│   ├── renderer/
│   ├── sound/
│   ├── sys/
│   └── ui/
├── runtime/               IGNORED official dev assets and local test executables
├── scripts/               fork-owned automation
├── shaders/               shader sources copied into runtime (formerly glprogs)
├── tests/                 engine tests
├── thirdparty/            dependency recipes and patches (formerly ThirdParty)
├── tools/
│   ├── compilers/         existing engine compilers
│   ├── msvc/              Visual Studio property sheets and project support
│   └── ...                optional editors/importers/tools
├── CMakeLists.txt         CMake's required root filename
├── LICENSE.txt            upstream licence, unchanged
├── NOTICE.md              fork provenance
├── README.md              fork entry point and build guide
└── AGENTS.md              rules for agents and contributors
```

`darkmod.sln` and the main Visual Studio project belong at the root during the
transition, renamed from their upstream names only after the project
references are updated. They are build-system files, not another source
directory. Old macOS project files are not part of the target and have been
removed; see the repository audit.

## Mapping from today

| Today | Target | Treatment |
|---|---|---|
| `cm/`, `framework/`, `game/`, `idlib/`, `renderer/`, `sound/`, `sys/`, `ui/` | `engine/...` | Engine-owned code; move after the baseline build |
| `glprogs/` | `shaders/` | Runtime data, still copied into `runtime/glprogs` for compatibility |
| `tests/` | `tests/` | Keep the test boundary visible at root |
| `tools/` except below | `tools/` | Keep tools separate from the playable engine |
| `ThirdParty/` | `thirdparty/` | Recipes and patches only; no downloaded binaries |
| `CiScripts/` | `ci/` | Lowercase automation directory |
| `MayaImport/`, `MayaImport.vcxproj*` | `tools/mayaimport/` | Optional legacy importer; do not mix it into engine core |
| `TypeInfo/` | `tools/typeinfo/` | Optional debugging generator; audit before moving or dropping |
| `tdm_installer/` | `tools/upstream/installer/` | Standalone upstream game installer; not part of the engine executable |
| `tdm_package/` | `tools/upstream/packager/` | Standalone upstream release packager; not part of the engine executable |
| `sys/cmake/` | `cmake/` | Update includes and the build-tree references |
| `sys/msvc/` | `tools/msvc/` | Project support; keep the generated `natvis` sources with the platform code until its references are updated |
| `TheDarkMod.sln`, `engine.vcxproj*` | `darkmod.sln`, `darkmod.vcxproj*` | Rename when the MSVC paths are updated and testable |
| upstream-only root docs/files | stay or move by audit | Do not delete while merely tidying names |
| `runtime/`, `build/` | ignored | Never version local assets, binaries, logs, or user settings |

The `darkmod-engine/runtime/` directory replaces the old sibling `../darkmod`
assumption. Both CMake and the MSVC output properties must point their game
copy and executable output there. The legacy directory name `glprogs` stays
inside the runtime unless the loader reference is changed and tested; the
source folder can be renamed without changing runtime discovery.

## Migration order

1. Keep a built, runnable baseline from the unmodified tree. The official dev
   assets live only in ignored `runtime/`.
2. Apply the product-boundary identity slice described in `NAMING.md`. Verify
   a real build and smoke test while the path layout is still familiar.
3. Move build metadata and fork-owned directories: `cmake`, `ci`, `scripts`,
   `docs`, and the ignored directories. Update references.
4. Move optional programs into `tools/upstream` and legacy code into the
   audited locations. Do not delete dead candidates during a rename.
5. Move the engine directories under `engine/` and shaders to `shaders/` in a
   single mechanical change. Update CMake, MSVC includes/project files and
   test paths; rebuild on every supported target.
6. Only then simplify build files and delete audited dead files.

Do not interleave the mechanical move with behavior changes. A merge from
upstream uses path-aware rename detection, but every upstream edit to a moved
file can become a conflict. That is the cost of a truly own top-level tree.
If maintaining cheap automatic merges becomes more valuable than the new
path layout, stop after step 3: keep upstream's internal directories and
adopt only lowercase root names and own branding.

## Placement rules

- Runtime data, downloaded dependencies, executables, generated `svnversion.h`,
  and local user configuration are never committed.
- Build/packaging utilities are not engine modules.
- `glprogs/` content is data even though CMake does not compile it.
- Test files and test support stay in the repository; they are not dead just
  because a release binary does not load them.
- Every deletion needs evidence and a clean build, not just an apparent lack
  of search hits.
