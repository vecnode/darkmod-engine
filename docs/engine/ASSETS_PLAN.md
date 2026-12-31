# Assets plan: local dev runtime plus a public list

Status: active on 2026-12-31. The earlier idea of an original-art content
repository is withdrawn.

## Chosen arrangement

```text
C:\Users\luisarandas\Desktop\github\
  darkmod-engine\
    runtime\             official dev assets, local engine binaries, test configs
    build\               compiler output
    ...
  darkmod-assets\        public tracking repository: a list only
```

There are only two repositories in this arrangement:

1. **`darkmod-engine`** owns the engine source and all local build/test
   machinery. Its ignored `runtime/` directory holds the official game
   development assets and can also hold the built executable and local test
   settings.
2. **`darkmod-assets`** is a public, lightweight index. It records what the
   official asset set contains so changes can be noticed and reviewed. It does
   not need to store the asset binaries and is not a second content-development
   repository.

The assets themselves stay local, for development and testing only. They are
not committed to `darkmod-engine`, and the public list repository contains no
asset files.

## Local runtime

The runtime directory is ignored by Git. It is an installation of the
official development asset set, downloaded with the official installer. It is
disposable and can be recreated from that installer. The first test runtime
was installed on 2026-12-31 as the 2.15 dev set `dev17649-11412`.

Expected contents include the game's `.pk4` archives, installed helper files,
local configuration, logs, and the official executable. Later, the fork's own
build is copied there for a real smoke test. Local saves, downloaded
configuration, and logs must never enter either repository.

The engine's default game directory will point at `darkmod-engine/runtime`, not
at a sibling `darkmod` directory. The build-system change belongs with the
root-layout work. Until that work is applied, the upstream default is still
`../darkmod`.

## Public list repository

The public repository is [vecnode/darkmod-assets](https://github.com/vecnode/darkmod-assets).
Its initial form is intentionally small:

```text
darkmod-assets\
  readme.md
  assets.csv
```

`assets.csv` is a machine-readable inventory derived from the installed
development packages. The initial snapshot contains 67 packages, 5,118,148,120
bytes on disk, and 26,162 package entries. A row records:

- the package filename relative to the runtime;
- its byte size;
- the number of entries inside it;
- its SHA-256, computed from the installed package;
- the official version or asset-set identifier the row describes.

It must not include developer names, email addresses, authorship fields,
credits, contributor histories, or other personal information. The list is
about assets, not people. No binary asset, extracted art, map, sound, mission
archive, or configuration file is published there.

The readme should say plainly that the repository is an inventory only, that
the asset files remain governed by their official upstream terms, and that
the list is not a relicense. A factual list of names and sizes is not a
substitute for any attribution or other obligation that applies to the assets
themselves.

## Keeping the list current

1. Install or update the official development build in the local
   `darkmod-engine/runtime`.
2. Regenerate the inventory from the installed top-level `.pk4` packages.
3. Commit the changed list to `darkmod-assets`; do not copy packages into its
   working tree.
4. Treat a changed package, size, or hash as a prompt to look at the
   corresponding upstream change in the engine's sync digest.

The list is independent of the engine's `main` branch. It can be refreshed
after either an upstream asset update or a deliberate local test-runtime
refresh. It should never be used as a source from which the engine silently
installs or trusts binaries.

## Boundaries

- `darkmod-engine/runtime/` is local test data, not a publishing area.
- `darkmod-assets/` is a list and provenance summary, not an artifact store.
- The engine repository has no content repository, no submodule, and no asset
  binaries.
- An asset is never copied into `main`; the earlier source-review gate now
  applies only to engine code.
