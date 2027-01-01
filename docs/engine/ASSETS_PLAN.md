# Assets plan: ignored runtime inputs plus a private Hugging Face dataset

Status: active on 2027-01-01. This replaces the earlier list-only GitHub
`darkmod-assets` arrangement.

## Chosen arrangement

```text
vecnode/darkmod-engine (GitHub)
  source, build files, documentation
  runtime/                  ignored: official development packages + local test state
  thirdparty/artefacts/     ignored: prebuilt third-party build inputs

vecnode/darkmod-assets (Hugging Face Dataset, private for now)
  runtime/                  the installed .pk4 packages
  thirdparty/artefacts/     the installed prebuilt third-party inputs
  manifest/                 package/artefact hashes and snapshot facts
  licenses/                 upstream licence text
  README.md, CHANGELOG.md   dataset card, usage and version history
```

The engine source stays on GitHub. The asset dataset is the content store; it
is not a second source-code repository. The former lightweight GitHub
`darkmod-assets` index has been retired because the Hugging Face dataset keeps
its CSV under `manifest/assets.csv` and replaces it as the single source of
downloadable assets.

## Current snapshot

The initial private dataset was imported from the installed development set
`dev17649-11412` on 2027-01-01:

| Part | Files | Bytes |
|---|---:|---:|
| `runtime/**/*.pk4` | 67 | 5,118,148,120 |
| `thirdparty/artefacts/**` | 1,203 | 134,625,077 |
| **Total** | **1,270** | **5,252,773,197** |

The runtime count includes 64 core packages and the three mission packages
`fms/newjob`, `fms/stlucia`, and `fms/training_mission`. The package set
contains 26,162 zip entries. Local configuration, saves, logs, screenshots,
built engine output and the game executable are excluded.

## Manifests and verification

The dataset keeps:

- `manifest/assets.csv` — the original list schema:
  `set,path,bytes,entries,sha256` for every runtime package;
- `manifest/thirdparty-artefacts.csv` — `path,bytes,sha256` for every artefact;
- `manifest/build-inputs.csv` — combined `component,path,bytes,sha256` rows
  with paths relative to the engine repository root;
- `manifest/snapshot.json` — counts, byte totals and provenance.

Every staged file was hashed locally and checked against the installed package
inventory before upload. A restore should compare the downloaded file's SHA-256
with the manifest before the file is used. This is an integrity record, not a
trust-on-first-use signature.

## Restoring a build environment

From the engine repository root, on a machine signed in to a Hugging Face
account that can read the private dataset:

```powershell
hf download vecnode/darkmod-assets --repo-type dataset --local-dir .\darkmod-deps
```

Copy `darkmod-deps/runtime/` into the engine's ignored `runtime/`, and
`darkmod-deps/thirdparty/artefacts/` into the ignored `thirdparty/artefacts/`.
Do not copy the dataset README, manifest or licence folder into the engine
source tree. The normal local Windows build then applies:

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
cmake --build build/windows --config Release --parallel
```

The bundled artefact tree contains headers and libraries for several targets;
the verification recorded here was the Windows x64 build. Other platforms still
need their normal toolchain and upstream platform artefacts. The engine source
and CMake files define the supported build matrix.

## Updating and replacing assets

1. Install or stage a new official asset set in a local staging directory.
2. Recompute bytes, zip entry counts and SHA-256 for each package; add rows
   with the new set identifier. Recompute hashes for changed third-party files.
3. Update `manifest/`, `manifest/snapshot.json` and `CHANGELOG.md`.
4. Upload to the dataset with Hugging Face's large-folder path so unchanged
   content is not re-transferred, then verify a clean download by hash.
5. Tag the snapshot with its asset-set identifier (for example
   `dev17649-11412`). Never rewrite published history. Roll back by checking
   out the previous tag or commit.
6. Only then copy verified files into local ignored build directories.

The dataset is **private** at present. Upstream asset terms still apply:
The Dark Mod content is generally CC BY-NC-SA 3.0, mission packages may have
their own author terms, and third-party licences travel with their artefacts.
Publishing a later dataset or making this one public requires checking those
terms first; being publicly downloadable is not an open-source licence.

## Boundaries

- Assets and prebuilt artefacts are never committed to `darkmod-engine`.
- Asset downloads and build caches are not part of engine source history.
- The engine repository has no asset submodule and no GitHub content mirror.
- The dataset does not include local state or claim ownership or a relicense of
  upstream content.
