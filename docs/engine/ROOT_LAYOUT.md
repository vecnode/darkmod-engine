# Root layout

Status: **current and fixed** as of 2026-12-31. The earlier draft that put
the engine inside an `engine/` superdirectory is withdrawn: it would churn
include paths and the cross-platform build for no gameplay benefit. The root
is now normalized in place.

All top-level **directories** are lowercase. Project-owned root filenames are
lowercase too, with three deliberate tool conventions:

- `CMakeLists.txt` — CMake requires this exact spelling at the source root.
- `CMakePresets.json` — CMake requires this exact spelling; optional presets
  for the verified Windows x64 build.
- `AGENTS.md` — the agent-instruction filename.

## Current root

```text
darkmod-engine/
├── AGENTS.md
├── CMakeLists.txt
├── CMakePresets.json
├── compiling.txt
├── darkmod.sln
├── darkmod.vcxproj
├── darkmod.vcxproj.filters
├── darkmod.vcxproj.user
├── gen_svnversion.cmd
├── license.txt
├── mayaimport.vcxproj
├── mayaimport.vcxproj.filters
├── notice.md
├── readme.md
├── .editorconfig
├── .gdbinit
├── .gitignore
├── build/                 IGNORED compiler output
├── cm/                    collision model (not "CMake")
├── docs/
│   ├── engine/            ownership, naming, platform, layout, audit
│   └── upstream/          archived upstream mirror readme
├── framework/
├── game/
├── glprogs/               runtime shader data (kept name for the loader)
├── idlib/
├── mayaimport/            optional legacy Maya importer
├── renderer/
├── runtime/               IGNORED dev assets, local config, built executable
├── scripts/
├── sound/
├── sys/
├── tdm_installer/         standalone official installer/updater
├── tdm_package/           standalone upstream release packager
├── tests/
├── thirdparty/            dependency recipes; artefacts/ is IGNORED
├── tools/
├── typeinfo/              optional debugging generator
└── ui/
```

The `.git` directory is Git metadata and is not part of the project layout.
There is no `.github`, no `CiScripts`, and no CI configuration. Do not add
workflow files or scheduled jobs.

## What was normalized

- `ThirdParty/` → `thirdparty/`
- `MayaImport/` → `mayaimport/`
- `TypeInfo/` → `typeinfo/`
- `TheDarkMod.sln` → `darkmod.sln`
- `engine.vcxproj*` → `darkmod.vcxproj*`
- `MayaImport.vcxproj*` → `mayaimport.vcxproj*`
- `README.md` → `readme.md`
- `LICENSE.txt` → `license.txt`
- `NOTICE.md` → `notice.md`
- `COMPILING.txt` → `compiling.txt`
- Removed: `CiScripts/`, `appveyor.yml`, `.github/`

References in CMake, the Visual Studio projects/properties, the Maya import
source, the local build inputs, and documentation were updated for these
paths. `thirdparty/artefacts/` stays ignored and local; it moved with its
parent directory.

## Scope of lowercase naming

The root is lowercase. Inside the tree, C++ files retain established
mixed-case names such as `Game_local.cpp`, `RenderSystem_init.cpp`, and
`TypeInfoGen.cpp`. Those names belong to classes and upstream history; many
include statements are case-sensitive on Linux. Renaming them would be a
separate, high-churn refactor, not a root cleanup.

New top-level entries should be lowercase and placed in an existing
directory. New fork-owned root files should be lowercase except for the two
tool conventions above. Generated files, downloaded dependencies, official
assets, executables, and logs stay in ignored directories.
