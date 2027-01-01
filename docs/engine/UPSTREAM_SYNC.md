# Archived upstream provenance

Status: **archived on 2027-01-01**. The upstream fork-network link and the
local `upstream` remote have been removed. This is the owner's independent
engine; upstream is retained only as historical provenance.

Nothing in the repository fetches, polls, merges or pushes upstream. The old
`scripts/check_upstream.py` checker was retired because it would add the
upstream remote back. Do not run or restore that workflow.

## Preserved history

- Tag `upstream-r11443` records the imported snapshot at commit
  `95f060e602ea5cda676eb045b77f88a39bec3c22` (SVN r11443).
- `refs/remotes/upstream/trunk` preserves the old trunk tip
  (`95f060e602ea5cda676eb045b77f88a39bec3c22`).

These are read-only refs kept for history and attribution. They are not a
remote to track and must not be deleted, rewritten or repointed.

## Licence and attribution

The imported source remains a composite work under GPLv3-or-later with the
original Doom 3 and third-party notices. See [license.txt](../../license.txt)
and [notice.md](../../notice.md). Removing the upstream remote does not
remove those obligations, and the copyright/licence headers stay intact.

To inspect the archived history, use local Git commands such as
`git show upstream-r11443` or `git log upstream-r11443 -- <path>`. No network
access is needed.
