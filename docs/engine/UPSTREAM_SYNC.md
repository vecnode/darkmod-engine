# Upstream is now an optional reference

This repository has diverged from The Dark Mod. Upstream is the official
GitHub mirror at <https://github.com/stgatilov/darkmod_src>, branch `trunk`.
It is a source of ideas and occasional optional fixes, not a branch that is
kept merged into this engine.

There is no mirror-update workflow, no automatic merge, and no pull request
to the upstream project. Nothing in this fork is meant to be sent upstream.

## Frozen comparison point

The imported snapshot is recorded by the Git tag `upstream-r11443` at commit
`95f060e602ea5cda676eb045b77f88a39bec3c22` (SVN r11443).

The tag is an immutable bookmark. `upstream/trunk` is only the remote-tracking
ref refreshed by a check; it is not a local branch and is never merged.
The old `trunk` mirror branch and its push workflow were removed when the fork
began to diverge.

The `upstream` remote is fetch-only: its push URL is deliberately set to
`no_push`, so an accidental push fails instead of targeting the official
repository.

## Check what changed

From the repository root, run:

```powershell
python scripts/check_upstream.py
```

The checker:

1. fetches only upstream `trunk` into `refs/remotes/upstream/trunk`;
2. compares that tip with the latest `upstream-rNNNN` tag;
3. prints the new commits in chronological order, with date, subject, short
   hash, touched top-level areas, and SVN revision when the upstream commit
   has its `git-svn-id` trailer.

It does **not** modify local branches, merge, cherry-pick, push, open a pull
request, or rewrite history. Its only Git ref update is the remote-tracking
ref from the fetch.

Use `--since REF` to compare from another commit or tag:

```powershell
python scripts/check_upstream.py --since upstream-r11443
python scripts/check_upstream.py --write-report reports/upstream.md
```

The GitHub workflow `.github/workflows/upstream-check.yml` runs the same
checker on a schedule and writes the report to the workflow summary. It runs
with `contents: read`, has no write permission, and never changes a branch.
It can also be run manually from the Actions tab.

## If you decide to take a change

Reading the report does not change the engine. To adopt something:

```powershell
git switch -c take/upstream-<short-sha> main
git show <commit>
git cherry-pick <commit>
```

Prefer cherry-picking individual commits or reimplementing the useful idea in
`darkmod` style. A whole-history merge is unnecessary and would put the fork
back on the maintenance treadmill. Resolve conflicts normally, build, run the
smoke test, and merge the branch in this fork if you choose to keep it.

No upstream pull request is expected or planned. The upstream project does
not need to receive this fork's experiments, naming, layout, or assets.
