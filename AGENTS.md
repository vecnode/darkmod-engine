# AGENTS.md

This file applies to the whole `darkmod-engine` repository. Read it before
changing code or repository configuration.

## Project identity

- The engine is **`darkmod`**. The CMake target and built executable use that
  name. New product-boundary text should use lowercase `darkmod`.
- This is an independent, diverging codebase based on The Dark Mod source.
  Do not present it as an official release.
- Never remove or rewrite upstream copyright and licence headers. Attribution
  to The Dark Mod and id Software is legal provenance, not obsolete branding.
- Follow [docs/engine/NAMING.md](docs/engine/NAMING.md) before renaming a
  target, class, compatibility macro, package name, or config file.

## Upstream provenance

- This is the owner's independent engine. No upstream remote is configured;
  do not re-add one, poll it, merge its branches or open pull requests.
- The imported snapshot is retained as history: tag `upstream-r11443` and the
  archived `refs/remotes/upstream/trunk` ref remain. Do not delete, rewrite or
  repoint them. They are read-only provenance, not a branch to track.
- Licence, copyright and attribution notices remain part of the source. They
  are legal provenance, not update instructions.
- This repository has **no CI**. Do not add GitHub Actions, AppVeyor, or any
  scheduled/timed workflow. Run builds and tests locally only when the owner
  asks, and report the results without uploading them.

## Read before work

- [readme.md](readme.md) for the verified build/run path.
- [docs/engine/ROOT_LAYOUT.md](docs/engine/ROOT_LAYOUT.md) for the fixed
  lowercase root contract and migration status.
- [docs/engine/REPO_AUDIT.md](docs/engine/REPO_AUDIT.md) for what is needed and
  which files are cleanup candidates.
- [docs/engine/ASSETS_PLAN.md](docs/engine/ASSETS_PLAN.md) for the ignored
  runtime inputs and the private Hugging Face asset dataset.

## Working agreement

- `main` is the owner's engine line. Use a feature branch for a substantive or
  experimental engine change and leave it for the owner to review. Do not
  merge experiments into `main` merely because they compile. The owner checks
  what becomes source.
- Do not rewrite published history. Work in small, understandable commits.
  Keep licence headers and existing compatibility identifiers unless the
  change explicitly requires migration.
- Before deleting a "dead" candidate, check its includes and build-project
  references, delete one coherent group, and build. A file being optional,
  test-only, or excluded from one configuration does not make it dead.
- Build the runtime after engine changes. A clean compile is expected, but
  report a runtime smoke test separately from a configure or compile success.
- Do not commit generated `idlib/svnversion.h`, `build/`, local config, logs,
  saves, or downloaded dependency binaries.

## Local runnable inputs

- Official development assets belong in ignored `runtime/`. Never add them to
  the `darkmod-engine` Git history. They are archived in the private Hugging
  Face dataset `vecnode/darkmod-assets`.
- Prebuilt third-party libraries belong in ignored `thirdparty/artefacts/`.
  The same Hugging Face dataset carries the installed artefact tree; it is
  never committed here.
- The former public GitHub `darkmod-assets` list has been retired. The Hugging
  Face dataset keeps the package manifests, hashes, licences and provenance,
  and is private while the upstream redistribution terms are reviewed.

## Windows build

From the repository root, with CMake and Visual Studio 2022 installed:

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
```

`WITH_TOOLS=OFF` avoids the optional MFC-dependent tools. With MFC installed,
omit that flag only when the tools are actually wanted. A successful build
places `darkmod.x64.exe` and shaders in ignored `runtime/`.

For the Windows double-click path use `scripts/run-windows.bat`. Local build
and test runs never upload anything, and this repository deliberately has no
hosted checks. Upstream history is archived; do not add a remote or checker
back to the workflow.
