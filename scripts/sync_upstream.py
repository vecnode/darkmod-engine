#!/usr/bin/env python3
"""Track the official Dark Mod mirror without touching the engine branch.

The only branch this script can update is ``trunk``: first locally, then on
``origin``. It never merges, rebases, or pushes ``main``. A report is printed
showing the upstream commits that have not yet been merged into ``main``.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path


UPSTREAM_REMOTE = "upstream"
UPSTREAM_URL = "https://github.com/stgatilov/darkmod_src.git"
UPSTREAM_BRANCH = "trunk"
ORIGIN_REMOTE = "origin"
SVN_REVISION_RE = re.compile(r"(?m)^git-svn-id:\s+\S+@(\d+)\b")


class UserError(RuntimeError):
    """An actionable problem with the repository or arguments."""


def run_git(repo: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    # Fail promptly when credentials or the network are unavailable.
    env.setdefault("GIT_TERMINAL_PROMPT", "0")
    completed = subprocess.run(
        ["git", "-C", str(repo), *args],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
        env=env,
    )
    if check and completed.returncode != 0:
        detail = (completed.stderr or completed.stdout).strip()
        raise UserError(
            "git " + " ".join(args) + " failed"
            + (f":\n{detail}" if detail else ".")
        )
    return completed


def output(repo: Path, *args: str) -> str:
    return run_git(repo, *args).stdout.strip()


def ref_exists(repo: Path, ref: str) -> bool:
    return run_git(repo, "rev-parse", "--verify", "--quiet", ref, check=False).returncode == 0


def ensure_repository(repo: Path) -> None:
    if not repo.is_dir():
        raise UserError(f"Repository folder not found: {repo}")
    if output(repo, "rev-parse", "--is-inside-work-tree") != "true":
        raise UserError(f"Not a Git work tree: {repo}")
    if not ref_exists(repo, "refs/heads/main"):
        raise UserError("The local 'main' branch is missing. Check out or create it first.")

    if not ref_exists(repo, "refs/heads/trunk"):
        # A fresh clone may have fetched only main. Recreate trunk from the
        # fork's own remote branch; this is a local branch, not a new commit.
        run_git(repo, "fetch", "--no-tags", ORIGIN_REMOTE,
                "+refs/heads/trunk:refs/remotes/origin/trunk")
        run_git(repo, "branch", "trunk", "refs/remotes/origin/trunk")

    if run_git(repo, "remote", "get-url", UPSTREAM_REMOTE, check=False).returncode != 0:
        run_git(repo, "remote", "add", UPSTREAM_REMOTE, UPSTREAM_URL)
    # Fetch only the upstream trunk into a remote-tracking branch. Setting the
    # push URL to a non-repository makes accidental pushes to upstream fail.
    run_git(repo, "remote", "set-url", "--push", UPSTREAM_REMOTE, "no_push")


def current_branch(repo: Path) -> str | None:
    result = run_git(repo, "symbolic-ref", "--quiet", "--short", "HEAD", check=False)
    return result.stdout.strip() or None


def worktree_is_clean(repo: Path) -> bool:
    return output(repo, "status", "--porcelain", "--untracked-files=normal") == ""


def remote_branch_tip(repo: Path, remote: str, branch: str) -> str:
    text = output(repo, "ls-remote", remote, f"refs/heads/{branch}")
    if not text:
        raise UserError(f"{remote} has no branch named {branch}.")
    return text.splitlines()[0].split()[0]


def changed_areas(repo: Path, commit: str) -> list[str]:
    changed = output(
        repo,
        "-c", "core.quotepath=false",
        "diff-tree", "--no-commit-id", "--name-only", "-r", "--root", commit,
    )
    areas = set()
    for path in changed.splitlines():
        path = path.strip()
        if not path:
            continue
        areas.add(path.split("/", 1)[0] if "/" in path else "(root)")
    return sorted(areas)


def upstream_commits(repo: Path, revision_range: str) -> list[dict[str, str]]:
    # Unit and record separators keep multi-line commit messages parseable.
    fmt = "%H%x1f%h%x1f%an%x1f%ad%x1f%s%x1f%b%x1e"
    text = run_git(
        repo, "log", "--reverse", "--date=short", f"--format={fmt}", revision_range,
    ).stdout
    commits: list[dict[str, str]] = []
    for record in text.split("\x1e"):
        record = record.strip("\r\n")
        if not record:
            continue
        fields = record.split("\x1f", 5)
        if len(fields) != 6:
            continue
        sha, short_sha, author, date, subject, body = fields
        match = SVN_REVISION_RE.search(body)
        commits.append({
            "sha": sha,
            "short": short_sha,
            "author": author,
            "date": date,
            "subject": subject,
            "svn": match.group(1) if match else "",
            "areas": ", ".join(changed_areas(repo, sha)) or "(no files)",
        })
    return commits


def build_report(repo: Path) -> str:
    """Summarize upstream work not in main and the local integration point."""
    upstream_ref = "refs/remotes/upstream/trunk"
    commits = upstream_commits(repo, f"refs/heads/main..{upstream_ref}")
    lines: list[str] = []

    if not commits:
        lines.append("Upstream changes not yet in main: none.")
    else:
        revisions = [int(c["svn"]) for c in commits if c["svn"]]
        revision_text = ""
        if revisions:
            revision_text = f", SVN r{min(revisions)}..r{max(revisions)}" if len(revisions) > 1 else f", SVN r{revisions[0]}"
        lines.append(f"Upstream changes not yet in main: {len(commits)} commit(s){revision_text}.")
        area_counts: dict[str, int] = {}
        for commit in commits:
            for area in commit["areas"].split(", "):
                area_counts[area] = area_counts.get(area, 0) + 1
        top_areas = sorted(area_counts.items(), key=lambda item: (-item[1], item[0]))
        lines.append("Areas touched: " + ", ".join(f"{name} ({count})" for name, count in top_areas))
        lines.append("Oldest first:")
        for commit in commits:
            revision = f"r{commit['svn']} " if commit["svn"] else "r? "
            lines.append(
                f"- {revision}{commit['date']} {commit['author']}: {commit['subject']}"
            )
            lines.append(f"  {commit['short']} - {commit['areas']}")

    own_count = output(repo, "rev-list", "--count", "refs/heads/trunk..refs/heads/main")
    lines.append(f"Own commits on main not in upstream: {own_count}.")
    common = output(repo, "merge-base", "refs/heads/main", upstream_ref)
    if common:
        description = output(repo, "log", "-1", "--date=short", "--format=%h %ad %s", common)
        lines.append(f"Last common commit (last upstream integration point): {description}")
    return "\n".join(lines)


def write_report(report: str, path: Path | None) -> None:
    if path is None:
        return
    path = path.resolve()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(report + "\n", encoding="utf-8")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--check",
        action="store_true",
        help="Fetch and report only; do not update local trunk or origin.",
    )
    parser.add_argument(
        "--no-push",
        action="store_true",
        help="Allow a local trunk fast-forward but do not push origin/trunk.",
    )
    parser.add_argument(
        "--write-report",
        type=Path,
        metavar="PATH",
        help="Also write the human-readable upstream report to PATH.",
    )
    parser.add_argument(
        "--repo",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Engine repository to operate on (default: the repository containing this script).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo = args.repo.resolve()
    ensure_repository(repo)

    run_git(
        repo, "fetch", "--no-tags", "--prune", UPSTREAM_REMOTE,
        f"+refs/heads/{UPSTREAM_BRANCH}:refs/remotes/{UPSTREAM_REMOTE}/{UPSTREAM_BRANCH}",
    )
    old_tip = output(repo, "rev-parse", "refs/heads/trunk")
    upstream_tip = output(repo, "rev-parse", f"refs/remotes/{UPSTREAM_REMOTE}/{UPSTREAM_BRANCH}")
    counts = output(
        repo, "rev-list", "--left-right", "--count",
        f"refs/heads/trunk...refs/remotes/{UPSTREAM_REMOTE}/{UPSTREAM_BRANCH}",
    )
    ahead_text, behind_text = counts.split()
    ahead, behind = int(ahead_text), int(behind_text)
    if ahead:
        raise UserError(
            f"Local trunk has {ahead} commit(s) that are not in upstream. "
            "trunk must stay identical to upstream; refusing to update or force-push. "
            "Move those commits to a feature branch, then reset trunk only after checking the diff."
        )

    upstream_url = output(repo, "remote", "get-url", UPSTREAM_REMOTE)
    print("The Dark Mod upstream sync")
    print(f"  upstream: {upstream_url} ({UPSTREAM_BRANCH})")
    print(f"  fork:     {output(repo, 'remote', 'get-url', ORIGIN_REMOTE)}")
    print(f"  upstream tip: {upstream_tip[:12]}")
    if upstream_tip == old_tip:
        print("  trunk: already at the upstream tip.")
    else:
        print(f"  trunk: {old_tip[:12]} -> {upstream_tip[:12]} ({behind} new commit(s)).")

    if args.check:
        print("  mode: check only; no local or remote branch was changed.")
    elif behind:
        if not worktree_is_clean(repo):
            raise UserError(
                "The work tree has uncommitted or untracked changes. "
                "Commit them, stash them, or rerun with --check."
            )
        previous_branch = current_branch(repo)
        switched = previous_branch != "trunk"
        if previous_branch is None:
            raise UserError("HEAD is detached. Check out a branch and rerun.")
        try:
            if switched:
                run_git(repo, "switch", "trunk")
            run_git(repo, "merge", "--ff-only", f"refs/remotes/{UPSTREAM_REMOTE}/{UPSTREAM_BRANCH}")
            print("  trunk was fast-forwarded locally.")
            if args.no_push:
                print("  origin/trunk not updated (--no-push).")
            else:
                run_git(repo, "push", ORIGIN_REMOTE, "refs/heads/trunk:refs/heads/trunk")
                print("  origin/trunk was updated. main was not touched.")
        finally:
            if switched:
                run_git(repo, "switch", previous_branch)
    elif not args.no_push:
        remote_tip = remote_branch_tip(repo, ORIGIN_REMOTE, UPSTREAM_BRANCH)
        if remote_tip != upstream_tip:
            run_git(repo, "push", ORIGIN_REMOTE, "refs/heads/trunk:refs/heads/trunk")
            print("  origin/trunk was behind; it was updated. main was not touched.")
        else:
            print("  Nothing to update. main was not touched.")
    else:
        print("  Nothing to update locally (--no-push).")

    print()
    report = build_report(repo)
    print(report)
    write_report(report, args.write_report)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except UserError as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(1)
