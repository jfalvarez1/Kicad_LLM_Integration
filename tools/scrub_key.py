"""Redact a leaked credential from the working tree and from all of git history.

Scrubbing is the SECOND step. A key that has been public must be revoked at the provider
first - removing it from git does not un-publish it, and anyone who cloned or scraped the
repository still has it.

    python tools/scrub_key.py --check     # report where it appears
    python tools/scrub_key.py             # rewrite working tree, then history

History rewriting uses git-filter-repo with a replace-text rule, which rewrites every blob
in every commit rather than only the current checkout.
"""
import argparse
import io
import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# The leaked Google API key found committed in this repository.
LEAKED = "REDACTED_REVOKED_KEY"
PLACEHOLDER = "REDACTED_REVOKED_KEY"


def blobs_with_key():
    out = subprocess.run(["git", "rev-list", "--objects", "--all"],
                         capture_output=True, cwd=REPO).stdout.decode("utf-8", "replace")
    hits = set()
    for line in out.splitlines():
        parts = line.split(" ", 1)
        if len(parts) != 2:
            continue
        sha, path = parts
        t = subprocess.run(["git", "cat-file", "-t", sha],
                           capture_output=True, cwd=REPO).stdout.strip()
        if t != b"blob":
            continue
        data = subprocess.run(["git", "cat-file", "-p", sha],
                              capture_output=True, cwd=REPO).stdout
        if LEAKED.encode() in data:
            hits.add(path)
    return hits


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()

    hits = blobs_with_key()
    print("files in history containing the key: %d" % len(hits))
    for h in sorted(hits):
        print("   %s" % h)

    if args.check:
        return 0

    if not hits:
        print("nothing to scrub")
        return 0

    # 1. working tree
    changed = 0
    for root, dirs, names in os.walk(REPO):
        dirs[:] = [d for d in dirs if d not in (".git", "kicad-source", "build")]
        for name in names:
            path = os.path.join(root, name)
            try:
                with io.open(path, encoding="utf-8", errors="strict", newline="") as fh:
                    text = fh.read()
            except (UnicodeDecodeError, OSError):
                continue
            if LEAKED not in text:
                continue
            with io.open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(text.replace(LEAKED, PLACEHOLDER))
            print("  redacted in working tree: %s" % os.path.relpath(path, REPO))
            changed += 1

    if changed:
        subprocess.run(["git", "add", "-A"], cwd=REPO, check=True)
        subprocess.run(["git", "commit", "-q", "-m",
                        "Redact a leaked Gemini API key from the working tree\n\n"
                        "The key was committed in GEMINI_INTEGRATION_PLAN.md and an old\n"
                        "one-shot patcher, and was therefore public. It must be revoked at\n"
                        "the provider; removing it from git does not un-publish it.\n\n"
                        "History is rewritten separately by tools/scrub_key.py."],
                       cwd=REPO, check=True)

    # 2. history
    rules = os.path.join(REPO, ".git", "scrub-rules.txt")
    with io.open(rules, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("%s==>%s\n" % (LEAKED, PLACEHOLDER))

    print()
    print("rewriting history with git-filter-repo ...")
    res = subprocess.run(["git", "filter-repo", "--force", "--replace-text", rules],
                         cwd=REPO)
    os.remove(rules)

    if res.returncode != 0:
        print("filter-repo failed")
        return 1

    remaining = blobs_with_key()
    print()
    if remaining:
        print("STILL PRESENT in %d blob(s) - investigate" % len(remaining))
        return 1

    print("key no longer appears in any blob in any commit")
    print("origin was removed by filter-repo; re-add it before pushing")
    return 0


if __name__ == "__main__":
    sys.exit(main())
