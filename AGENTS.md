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

## Upstream policy

- Upstream is **reference only**. Do not merge upstream branches into `main`,
  do not create or update pull requests to the upstream project, and do not
  push to `upstream`. Its push URL is deliberately `no_push`.
- This repository has **no CI**. Do not add GitHub Actions, AppVeyor, or any
  scheduled/timed workflow. Do not trigger or call upstream CI either. Run
  builds and tests locally only when the owner asks, and report the results
  without uploading them.
- Use the read-only checker: `python scripts/check_upstream.py`. It reports
  commits since the snapshot tag and must not merge, cherry-pick, or push.
- If the owner decides to take an upstream change, do it deliberately on a
  separate branch from `main` (for example `take/upstream-<short-sha>`), with
  review and a fresh build. No upstream contribution is expected.

## Read before work

- [readme.md](readme.md) for the verified build/run path.
- [docs/engine/ROOT_LAYOUT.md](docs/engine/ROOT_LAYOUT.md) for the fixed
  lowercase root contract and migration status.
- [docs/engine/REPO_AUDIT.md](docs/engine/REPO_AUDIT.md) for what is needed and
  which files are cleanup candidates.
- [docs/engine/ASSETS_PLAN.md](docs/engine/ASSETS_PLAN.md) for the local runtime
  and public list repository.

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
  Git, and never publish their files from `darkmod-engine`.
- Prebuilt third-party libraries belong in ignored `thirdparty/artefacts/`.
  They are fetched from upstream's SVN, not from this repository.
- `darkmod-assets` is a public **list-only** repository: package paths, sizes,
  entry counts, hashes, and set identifiers. It must contain no asset files
  and no developer names, email addresses, authorship fields, credits,
  contributor histories, or other personal information.

## Windows build

From the repository root, with CMake and Visual Studio 2022 installed:

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
```

`WITH_TOOLS=OFF` avoids the optional MFC-dependent tools. With MFC installed,
omit that flag only when the tools are actually wanted. A successful build
places `darkmod.x64.exe` and shaders in ignored `runtime/`.

Run `python scripts/check_upstream.py` to see whether upstream has committed
anything new; it is a report, not an instruction to merge.

For the Windows double-click path use `scripts/run-windows.bat`. Local build
and test runs never upload anything, and this repository deliberately has no
hosted checks.
