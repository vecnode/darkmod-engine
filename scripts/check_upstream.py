#!/usr/bin/env python3
"""Read-only checker for new upstream Dark Mod source commits.

This fetches the official mirror's trunk branch into a remote-tracking ref and
prints the commits added since the recorded upstream snapshot. It never
changes a local branch, never merges, never cherry-picks, and never pushes.
Taking a change is a separate, deliberate action on a branch of your choice.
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
BASELINE_PREFIX = "upstream-r"
UPSTREAM_REF = "refs/remotes/upstream/trunk"
SVN_REVISION_RE = re.compile(r"(?m)^git-svn-id:\s+\S+@(\d+)\b")


class UserError(RuntimeError):
    """An actionable problem with the repository or arguments."""


def run_git(repo: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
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
            "git " + " ".join(args) + " failed" + (f":\n{detail}" if detail else ".")
        )
    return completed


def output(repo: Path, *args: str) -> str:
    return run_git(repo, *args).stdout.strip()


def ensure_repository(repo: Path) -> None:
    if not repo.is_dir():
        raise UserError(f"Repository folder not found: {repo}")
    if output(repo, "rev-parse", "--is-inside-work-tree") != "true":
        raise UserError(f"Not a Git work tree: {repo}")
    if run_git(repo, "remote", "get-url", UPSTREAM_REMOTE, check=False).returncode != 0:
        run_git(repo, "remote", "add", UPSTREAM_REMOTE, UPSTREAM_URL)
    # This checker only fetches. Make an accidental push to upstream fail.
    run_git(repo, "remote", "set-url", "--push", UPSTREAM_REMOTE, "no_push")


def latest_baseline(repo: Path) -> str:
    """Return the highest-numbered upstream-rNNNN snapshot tag."""
    tags = output(
        repo, "for-each-ref", "--format=%(refname:short)", f"refs/tags/{BASELINE_PREFIX}*"
    ).splitlines()
    numbered: list[tuple[int, str]] = []
    for tag in tags:
        match = re.fullmatch(re.escape(BASELINE_PREFIX) + r"(\d+)", tag.strip())
        if match:
            numbered.append((int(match.group(1)), tag.strip()))
    if not numbered:
        raise UserError(
            "No upstream-rNNNN snapshot tag exists. Pass --since REF to choose "
            "the commit to compare from."
        )
    return "refs/tags/" + max(numbered)[1]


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


def commits_since(repo: Path, since_ref: str) -> list[dict[str, str]]:
    fmt = "%H%x1f%h%x1f%an%x1f%ad%x1f%s%x1f%b%x1e"
    text = run_git(
        repo, "log", "--reverse", "--date=short", f"--format={fmt}",
        f"{since_ref}..{UPSTREAM_REF}",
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


def build_report(repo: Path, since_ref: str, baseline_label: str) -> str:
    tip = output(repo, "rev-parse", UPSTREAM_REF)
    commits = commits_since(repo, since_ref)
    lines = [
        "The Dark Mod upstream checker (read-only)",
        f"  upstream mirror: {output(repo, 'remote', 'get-url', UPSTREAM_REMOTE)} (trunk)",
        f"  upstream tip:    {tip[:12]}",
        f"  comparing from:  {baseline_label}",
        "",
    ]
    if not commits:
        lines.append("No new upstream commits since the comparison point.")
        return "\n".join(lines)

    revisions = [int(c["svn"]) for c in commits if c["svn"]]
    revision_text = ""
    if revisions:
        revision_text = (
            f", SVN r{min(revisions)}..r{max(revisions)}"
            if len(revisions) > 1 else f", SVN r{revisions[0]}"
        )
    lines.append(f"Upstream commits since the comparison point: {len(commits)}{revision_text}.")
    area_counts: dict[str, int] = {}
    for commit in commits:
        for area in commit["areas"].split(", "):
            area_counts[area] = area_counts.get(area, 0) + 1
    top_areas = sorted(area_counts.items(), key=lambda item: (-item[1], item[0]))
    lines.append("Areas touched: " + ", ".join(f"{name} ({count})" for name, count in top_areas))
    lines.append("Oldest first:")
    for commit in commits:
        revision = f"r{commit['svn']} " if commit["svn"] else "r? "
        lines.append(f"- {revision}{commit['date']} {commit['author']}: {commit['subject']}")
        lines.append(f"  {commit['short']} - {commit['areas']}")
    lines.extend([
        "",
        "Nothing was merged, cherry-picked, or pushed.",
        "Inspect one with: git show <commit>",
        "To take one deliberately: create a branch from main, then use git cherry-pick <commit> or reimplement it.",
    ])
    return "\n".join(lines)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--since",
        metavar="REF",
        help="Compare from this commit/tag instead of the latest upstream-rNNNN snapshot tag.",
    )
    parser.add_argument(
        "--write-report",
        type=Path,
        metavar="PATH",
        help="Also write the human-readable report to PATH.",
    )
    parser.add_argument(
        "--repo",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository to check (default: the repository containing this script).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo = args.repo.resolve()
    ensure_repository(repo)

    # The only ref update this tool makes: fetch official trunk into a
    # remote-tracking ref. No local branch or fork branch is touched.
    run_git(
        repo, "fetch", "--no-tags", "--prune", UPSTREAM_REMOTE,
        f"+refs/heads/trunk:{UPSTREAM_REF}",
    )
    if args.since:
        since_ref = args.since
        baseline_label = args.since
        run_git(repo, "rev-parse", "--verify", f"{since_ref}^{{commit}}")
    else:
        since_ref = latest_baseline(repo)
        baseline_label = since_ref.removeprefix("refs/tags/")

    report = build_report(repo, since_ref, baseline_label)
    print(report)
    if args.write_report:
        path = args.write_report.resolve()
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(report + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except UserError as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(1)
