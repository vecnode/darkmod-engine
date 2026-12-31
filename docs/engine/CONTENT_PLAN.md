# Separate game-content plan

Status: **plan only** as of 2026-12-31. No content repository, game assets,
or runtime directory has been created by this document.

The point of this split is to let maps, art, audio, and missions evolve
without making the engine repository large or making every upstream merge
harder. The engine remains in this repository. A separate repository owns the
game's original content and its own licensing decisions.

## Proposed local layout

```text
C:\Users\luisarandas\Desktop\github\
  darkmod-engine\        this repository; engine code and engine-only docs/tools
  darkmod-game\          proposed separate content repository (not created yet)
  darkmod\               upstream-default game/runtime directory, not a repo
  game-runtime\          proposed assembled test runtime for the own game, not a repo
```

`darkmod-game` is a working name until the game has its own title. It would be
its own Git repository, with its own README, licence, ignores, and Git LFS
configuration. It would not be a folder inside `darkmod-engine`, and it would
not be a submodule at first. The two repositories stay siblings.

The upstream build expects assets in `../darkmod` (see `COMPILING.txt`). That
directory is for running/testing and may hold an official development asset
install while validating unmodified upstream behaviour. It is not a content
source and must never be committed. For the own game, point the build's
`GAME_DIR` at a separate assembled runtime, such as `game-runtime`, once that
build path has been checked. The runtime can always be rebuilt from the
content repository plus an engine build.

## Proposed content repository

```text
darkmod-game\
  README.md
  LICENSE.md             licence chosen for the original game content
  LICENSES.md            ledger: file/package, creator, origin, licence, changes
  .gitattributes         selective Git LFS rules for large source files
  .gitignore             generated exports, caches, saves, logs, staging
  docs\                  style guide, mission conventions, asset pipeline notes
  source\
    maps\                editable maps and level sources
    art\                 editable textures, models, UI, concept art
    audio\               music, sound-effect sources and project files
    missions\<slug>\     original mission definitions, text, scripts, local assets
  licenses\              copied third-party licence texts
  tools\                 content-only checks/export helpers, if needed
  staging\               generated game-ready output; ignored, not versioned
```

Formats are deliberately unspecified here. The first small vertical slice
should decide which authored/source formats are kept, which exports are
generated, and what needs LFS. Prefer versioning original/edit-friendly
sources and regenerating bulky engine-ready exports. Never use the engine
repository as a backup for content binaries.

A private content repository is a reasonable default while the game and asset
licensing are still being decided. It can be published later without changing
the split.

## What belongs where

| Change | Location |
|---|---|
| Renderer, game code, UI, physics, CMake, engine tests, C/C++/Rust engine tooling | `darkmod-engine`, via a feature branch |
| Engine-only documentation and upstream-sync tooling | `darkmod-engine` |
| Original maps, textures, models, UI art, audio, missions, voice, level scripts | `darkmod-game` |
| Small content-specific scripts that test or export your own content | `darkmod-game/tools` until they clearly need engine access |
| TDM maps/assets from an installed game or downloaded mission | Not in either repository; local testing only unless its licence and permission clearly allow reuse |
| Third-party binaries under `ThirdParty/artefacts`, build trees, saves, logs, caches | Local only, never committed |
| A generic engine fix that could be offered upstream | Feature branch from a suitable base; later a clean, minimal upstream candidate |
| Secrets, credentials, machine paths, personal config | Never committed |

The practical test: if the content were replaced, would this still be engine
work? Engine code goes in the engine repository. If only your game needs it,
it belongs in the content repository unless it changes engine behaviour.

## Licensing guardrails

- The engine repository's licence does not automatically license your art or
  missions. Choose and state a licence for original content in
  `darkmod-game/LICENSE.md`.
- Do not copy TDM assets or missions into the own-game repository merely
  because they are available locally. The source licence file lists
  CC BY-NC-SA terms for many assets and separate author terms for missions.
- For any third-party asset that is permitted, record where it came from,
  its licence, whether it was modified, and where required its attribution
  and licence text. Keep that evidence in the content repository.
- Generated exports inherit the terms of their sources. A staged file in a
  runtime directory is not a licence exemption.
- Before any public release, audit the ledger and confirm every shipped file's
  origin. This plan is not a substitute for legal advice.

## Keeping the split practical locally

1. Create `darkmod-game` as its own repository only after choosing a working
   name and an initial licence for original material. Start with a README,
   ignore file, licence ledger, and empty source categories.
2. Keep an official TDM development install in `darkmod` solely as a
   reference/test runtime. Do not stage from it into the own-game runtime.
3. In `darkmod-game`, add only original or cleared material. Record every
   external contribution in the ledger as it arrives, not at release time.
4. Build a very small original test mission with placeholder original art
   and sound. Use it to prove the content-to-runtime pipeline before
   producing a large amount of material.
5. Keep staging/export outputs out of Git. If a separate content repository
   and engine build are used together, an engine config or script may point
   at the runtime by a relative path; machine-specific paths stay local.
6. If deterministic CI later needs a pinned content snapshot, use a release
   artifact or a deliberate submodule at that point. Do not introduce one
   before it is needed.

## Review gate: what becomes engine source later

Nothing becomes engine source merely because it was useful while making
content. The following gate applies to future work after the initial fork
setup:

1. **Start outside `main`.** Work happens on a named `feat/`, `fix/`,
   `rust/`, or `lab/` branch of the engine repository, or in the content
   repository. `main` receives reviewed changes only.
2. **Classify the change.** Mark it as:
   - `candidate-upstream`: a generic fix/improvement that could apply to
     unmodified upstream; keep it small and free of own-game references;
   - `fork-specific`: engine behaviour intentionally unique to this game;
   - `content`: belongs in the separate content repository;
   - `generated`/`local`: never committed.
3. **Provide a review note.** State what changed, which existing upstream
   files are touched, build/test evidence, known risks, new licensing, and
   whether an upstream contribution is plausible.
4. **The owner reviews and merges.** I may prepare a branch, a pull request,
   and the note, but I should not merge an experiment into `main` or send
   anything to the official upstream repository unless explicitly asked.
5. **Upstream candidates stay minimal.** If a change is later offered
   upstream, create a clean branch from `trunk` containing only that change.
   Do not send our fork commits, game content, local tooling, or unrelated
   refactors upstream.

This is the "check what goes to source later" checkpoint: experiments can be
kept, examined, and discarded without committing the engine to them. A
content asset never moves into the engine repository through this gate; only
a genuinely reusable engine-side tool or feature could.
