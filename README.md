# darkmod-engine

This is my personal fork of **The Dark Mod** engine source, based on the
[official GitHub mirror](https://github.com/stgatilov/darkmod_src) of the
upstream SVN repository. It is an independent engine project, not an official
The Dark Mod release.

The fork was created on 2026-12-31 from upstream commit
`95f060e602ea5cda676eb045b77f88a39bec3c22` (SVN r11443).

## Branches

| Branch | What it is |
|---|---|
| `main` | My engine line. This is the default branch and where reviewed fork work lands. |
| `trunk` | An untouched, fast-forward-only copy of the official mirror's `trunk`. No own work goes here. |

`upstream` points to `https://github.com/stgatilov/darkmod_src.git` and is
fetch-only. `origin` points to this fork.

## Tracking upstream

Run from the repository root:

```powershell
python scripts/sync_upstream.py --check
python scripts/sync_upstream.py
```

The first form only fetches and reports. Without `--check`, the script
fast-forwards local `trunk`, pushes only `origin/trunk`, and prints a digest of
upstream commits that are not yet in `main`. It never merges into `main`.
Upstream integration is a separate, tested step described in
[docs/engine/UPSTREAM_SYNC.md](docs/engine/UPSTREAM_SYNC.md).

A scheduled workflow in
[.github/workflows/fork-upstream-watch.yml](.github/workflows/fork-upstream-watch.yml)
performs the same trunk-only sync on GitHub and puts the digest in the workflow
summary. A workflow can be run manually from the Actions tab.

## Building

The upstream [COMPILING.txt](COMPILING.txt) is the authority. On Windows the
project uses Visual Studio 2022 with C++ and MFC support; CMake builds require
C++17 and CMake 3.16 or newer. Upstream's default puts the game data/build
output directory next to the source tree as `../darkmod`. This fork's build
files point at the ignored `runtime/` directory inside the repository.

This is a source repository. The official mirror deliberately omits the
prebuilt third-party binaries under `ThirdParty/artefacts/`, and game assets
are not part of the repository. See the
[mirror README](.github/README.md) and
[ThirdParty/readme.md](ThirdParty/readme.md) for how to supply those locally.
Upstream's CMake version stamp calls `svnversion`; a plain Git checkout does
not provide a reliable SVN stamp. Replacing that build-time stamp is a known
fork follow-up.

Fork direction: the own engine name is `darkmod`. The product-boundary rename
is on the `feat/darkmod-identity` review branch. The fixed lowercase root
layout has been specified but not applied yet; the current source tree is
still the upstream layout while the baseline is being made buildable and
testable. Local official development assets belong only in ignored `runtime/`.

## Planning documents

- [Upstream sync](docs/engine/UPSTREAM_SYNC.md) - branch rules, recovery, and
  how to integrate and review an upstream update.
- [Naming](docs/engine/NAMING.md) - the `darkmod` identity and the staged
  product-boundary rename.
- [Root layout](docs/engine/ROOT_LAYOUT.md) - the fixed lowercase target
  structure, mapping from the current tree, and migration order.
- [Repository audit](docs/engine/REPO_AUDIT.md) - what is needed, what is
  optional, and the evidence-backed dead-file candidates.
- [Assets plan](docs/engine/ASSETS_PLAN.md) - local official dev assets in the
  ignored `runtime/`, plus the public `darkmod-assets` list-only repository.

## Licensing

The upstream source has a composite licence: GPLv3-or-later with additional
Doom 3 terms and BSD notices, plus separately licensed third-party
components. Read [LICENSE.txt](LICENSE.txt) in full. Keep all existing
copyright and licence notices. Game assets are not covered by the source
licence and have their own terms. See [NOTICE.md](NOTICE.md).
