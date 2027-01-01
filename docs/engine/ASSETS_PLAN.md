# Assets plan: ignored runtime inputs plus a public Hugging Face dataset

Status: active on 2027-01-01. This replaces the earlier list-only GitHub
`darkmod-assets` arrangement.

## Chosen arrangement

```text
vecnode/darkmod-engine (GitHub)
  source, build files, documentation
  runtime/                  ignored: official development packages + local test state
  thirdparty/artefacts/     ignored: prebuilt third-party build inputs

vecnode/darkmod-assets (Hugging Face Dataset, public)
  runtime/                  the installed .pk4 packages
  thirdparty/artefacts/     the installed prebuilt third-party inputs
  manifest/                 package/artefact hashes and snapshot facts
  catalog/                  files, props and entity definitions index
  previews/meshes/          rendered 512 px mesh thumbnails
  viewer/meshes.parquet     image table for the Hugging Face Dataset Viewer
  licenses/                 upstream licence text
  README.md, CHANGELOG.md   dataset card, usage and version history
```

The engine source stays on GitHub. The asset dataset is the content store; it
is not a second source-code repository. The former lightweight GitHub
`darkmod-assets` index has been retired because the Hugging Face dataset keeps
its CSV under `manifest/assets.csv` and replaces it as the single source of
downloadable assets.

## Current snapshot

The initial dataset was imported from the installed development set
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

The `catalog/` folder indexes the contents without extracting any asset:

- `catalog/files.csv` — all 26,162 archive rows (`file_type`, `format`,
  `category`, `package`, `path`, `bytes`);
- `catalog/props.csv` — the 3,364 mesh rows with a practical `category` and
  `subject` (characters, furniture, stairs, tables, ...);
- `catalog/entities.csv` — 2,428 parsed `entityDef` entries with editor folder,
  usage text, direct model and inheritance name;
- `catalog/summary.json` and `catalog/README.md` — totals, column definitions
  and filter examples.

The catalog is derived read-only from the installed packages. The asset
archives were not changed; `package` + `path` is the row key in `files.csv`.

Every staged file was hashed locally and checked against the installed package
inventory before upload. A restore should compare the downloaded file's SHA-256
with the manifest before the file is used. This is an integrity record, not a
trust-on-first-use signature.

## Mesh preview atlas

The public preview layer shows what the catalog describes. Open the interactive
[Dark Mod Asset Atlas](https://huggingface.co/spaces/vecnode/darkmod-asset-atlas)
to search names, categories, subjects, entity descriptions and paths, and to
filter by category, subject or format. The
[Dataset Viewer table](https://huggingface.co/datasets/vecnode/darkmod-assets/viewer/meshes/train)
shows the same rows with an image column.

The preview release adds:

- `previews/meshes/**` — 3,360 PNG previews, 512×512 RGBA, 463,045,057 bytes
  in total. The `preview` column of the CSV is authoritative. Normally a
  preview path is the archive mesh path with its extension changed to `.png`;
  five basenames that exist as both `.ase` and `.lwo` keep the source extension
  in the preview filename so the two pictures do not overwrite each other.
- `catalog/mesh-previews.csv` — 3,364 rows: the `props.csv` columns plus
  `preview`, `preview_status`, `view`, `mode` and `triangles`.
- `catalog/preview-summary.json` — counts, renderer facts and limits.
- `viewer/meshes.parquet` — 3,360 rows with an embedded 384 px JPEG `image`
  column and the same metadata.

The previews are derived read-only from the installed `dev17649-11412`
packages by an off-screen OpenGL renderer; no asset was extracted into, or
modified in, the packages. The renderer uses each material's diffusemap (or
its staged diffusemap, falling back to the editor image), applies no normal or
specular maps, and scales each model to its own frame. Collision, shadow-volume
and nodraw surfaces are excluded when the mesh has visible surfaces; the 83
meshes with only hidden surfaces appear as neutral clay proxies. MD5 parts use
the bind pose. Of the 3,360 unique previews, 3,277 are visible-surface renders
and 83 are collision proxies; there are no placeholder images in this release.
The previews are derivative of the upstream assets and carry the same licence
terms. `dev17649-11412-previews` marks this dataset snapshot.

## Restoring a build environment

From the engine repository root (the dataset is public, so no account is
required):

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

When mesh content changes, regenerate the previews, `catalog/mesh-previews.csv`,
`catalog/preview-summary.json` and `viewer/meshes.parquet` together, and update
the viewer Space's `data.json`. The runtime packages remain the source of truth;
the previews and their CSV derive from them.

The dataset is public. Upstream asset terms still apply: The Dark Mod content
is generally CC BY-NC-SA 3.0, mission packages may have their own author terms,
and third-party licences travel with their artefacts. Making content
downloadable does not change its licence; future assets should be reviewed
before publication. The dataset does not claim ownership or a relicense.

## Boundaries

- Assets and prebuilt artefacts are never committed to `darkmod-engine`.
- Asset downloads and build caches are not part of engine source history.
- The engine repository has no asset submodule and no GitHub content mirror.
- The dataset does not include local state or claim ownership or a relicense of
  upstream content.
