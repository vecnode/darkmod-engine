# Upstream sync

Upstream is the official GitHub mirror of The Dark Mod's SVN source:
<https://github.com/stgatilov/darkmod_src>. Its branch is `trunk`. Each
upstream commit carries a `git-svn-id` trailer, for example
`.../trunk@11443 ...`, which maps a Git commit back to an SVN revision.

## The invariant

- `upstream/trunk` is what the official mirror says.
- Local `trunk` is exactly `upstream/trunk`, never a place for own commits.
- `origin/trunk` is the same exact copy on this fork.
- `origin/main` is the default branch and the fork's engine line.

`main` starts at the same commit as `trunk`. It then contains both own commits
and merge commits that integrate upstream. Keeping the mirror branch separate
means upstream can be tracked even while `main` is being developed or is
waiting for review.

Never force-push `trunk`, and never choose a "discard commits" option on
`main`. If local `trunk` somehow has commits not in upstream, the sync script
refuses to update it. Move those commits to a feature branch first.
On GitHub, a ruleset on `trunk` also blocks branch deletion and
non-fast-forward updates.

## Remotes and branches

The expected setup is:

```text
origin    https://github.com/vecnode/darkmod-engine.git  (this fork)
upstream  https://github.com/stgatilov/darkmod_src.git   (fetch-only)
```

The push URL of `upstream` is deliberately set to `no_push`, so a mistyped
push fails rather than targeting someone else's repository. Only `trunk` is
fetched from upstream.

To recreate the branch setup in a clone:

```powershell
git clone https://github.com/vecnode/darkmod-engine.git
cd darkmod-engine
git remote add upstream https://github.com/stgatilov/darkmod_src.git
git remote set-url --push upstream no_push
git config --replace-all remote.upstream.fetch "+refs/heads/trunk:refs/remotes/upstream/trunk"
git fetch upstream
git switch -c main origin/trunk
git push -u origin main
git branch --set-upstream-to=upstream/trunk trunk
```

The fork's GitHub default branch is `main`, not `trunk`.

## Routine check

Python 3 is the only extra tool the sync script needs. It uses Git for all
repository work.

```powershell
python scripts/sync_upstream.py --check
```

This fetches `upstream/trunk`, prints whether the mirror moved, and gives the
digest. It does not change local `trunk` or push anything.

To maintain the mirror branch:

```powershell
python scripts/sync_upstream.py
```

With a clean work tree, this fast-forwards local `trunk` to the new upstream
tip and pushes only `origin/trunk`. It returns to the branch you started on.
It does not touch `main`, does not create a merge commit, and does not push
any other branch. `--no-push` updates only the local `trunk`;
`--write-report PATH` also saves the printed report as Markdown.

The digest is deliberately relative to `main`:

- `main..trunk` - upstream commits not yet integrated into the engine line;
- `trunk..main` - own commits not present upstream;
- `git merge-base main trunk` - the last upstream commit already reached by
  `main`, i.e. the last integration point.

The report includes dates, authors, subjects, changed top-level areas, and
SVN revision numbers when the upstream trailer supplies them.

## Weekly GitHub check

`.github/workflows/fork-upstream-watch.yml` runs the same script on a schedule
and on manual dispatch. It updates only the fork's `trunk` branch and writes
the digest to the workflow run's summary. It never pushes `main`. If fork
workflows are disabled, enable them in the repository's Actions settings.

The workflow uses the repository's `GITHUB_TOKEN` with `contents: write`.
GitHub may pause scheduled workflows in a long-inactive repository; a manual
run from the Actions tab still works. A normal local run is always available
and does not depend on Actions.

## Integrating an upstream update

After reviewing the digest:

```powershell
git switch main
git pull --ff-only origin main
git switch -c sync/upstream-rNNNN
git merge --no-ff trunk
```

Resolve conflicts on the sync branch, build, and run the relevant tests.
Open a pull request into `main`, record the upstream SVN revision and any
decision about conflicts, then merge after review. The upstream commits keep
their original identities; the merge commit records your integration.

Use merge, not rebase. Rebasing `main` would rewrite published own history
and make the next upstream sync harder. Do not merge an upstream change
straight into an unrelated feature branch: integrate it on a sync branch,
review it, then update the feature branch normally.

The sync script never performs this step for you. If upstream changes a file
you also changed, stopping for a human decision is the intended behaviour.
