"""Refuse to commit credentials.

Written after a live Google API key was found already committed to this public
repository, in GEMINI_INTEGRATION_PLAN.md and an old patcher script. Scrubbing that
required deleting and recreating the repo, and the key still had to be revoked - a
public key is compromised whatever git says afterwards.

    python tools/check_secrets.py            # scan staged changes (what the hook runs)
    python tools/check_secrets.py --all      # scan the whole working tree
    python tools/install_hooks.py            # wire it into pre-commit
"""
import argparse
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Provider key formats. Deliberately narrow: a pattern that fires on ordinary code trains
# people to pass --no-verify, which is worse than no hook at all.
PATTERNS = [
    ("Anthropic API key",   re.compile(r"sk-ant-[A-Za-z0-9_\-]{20,}")),
    ("OpenAI API key",      re.compile(r"sk-(?:proj-)?[A-Za-z0-9]{32,}")),
    ("Google API key",      re.compile(r"AIza[0-9A-Za-z_\-]{35}")),
    ("GitHub token",        re.compile(r"gh[pousr]_[A-Za-z0-9]{36,}")),
    ("AWS access key id",   re.compile(r"AKIA[0-9A-Z]{16}")),
    ("Slack token",         re.compile(r"xox[baprs]-[A-Za-z0-9-]{10,}")),
    ("private key block",   re.compile(r"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----")),
]

# Our own redaction marker, and obvious placeholders, must not trip the scanner.
ALLOW = re.compile(r"REDACTED|EXAMPLE|YOUR[_-]?KEY|xxxx|<[^>]*key[^>]*>", re.I)

SKIP_DIRS = {".git", "kicad-source", "build", "out", "__pycache__", "node_modules"}


def staged_files():
    out = subprocess.run(["git", "diff", "--cached", "--name-only", "--diff-filter=ACM"],
                         capture_output=True, text=True, cwd=REPO).stdout
    return [p.strip() for p in out.splitlines() if p.strip()]


def all_files():
    found = []
    for root, dirs, names in os.walk(REPO):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for n in names:
            found.append(os.path.relpath(os.path.join(root, n), REPO))
    return found


def scan(paths):
    hits = []
    for rel in paths:
        path = os.path.join(REPO, rel)
        if not os.path.isfile(path):
            continue
        try:
            with open(path, "r", encoding="utf-8", errors="strict") as fh:
                text = fh.read()
        except (UnicodeDecodeError, OSError):
            continue                                  # binary or unreadable

        for lineno, line in enumerate(text.splitlines(), start=1):
            if ALLOW.search(line):
                continue
            for label, pat in PATTERNS:
                m = pat.search(line)
                if m:
                    secret = m.group(0)
                    shown = secret[:6] + "..." + secret[-4:] if len(secret) > 14 else "..."
                    hits.append((rel, lineno, label, shown))
    return hits


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--all", action="store_true", help="scan the working tree, not the index")
    args = ap.parse_args()

    paths = all_files() if args.all else staged_files()
    hits = scan(paths)

    if not hits:
        print("no credentials found in %d file(s)" % len(paths))
        return 0

    print()
    print("=" * 72)
    print("COMMIT BLOCKED - %d possible credential(s) found" % len(hits))
    print("=" * 72)
    for rel, lineno, label, shown in hits:
        print("  %s:%d" % (rel, lineno))
        print("      %s  %s" % (label, shown))
    print()
    print("Remove them and use an environment variable or the app's CONFIG dialog.")
    print("If one has already been pushed, REVOKE IT at the provider - deleting it")
    print("from git does not un-publish it.")
    print()
    print("To override for a genuine false positive:  git commit --no-verify")
    return 1


if __name__ == "__main__":
    sys.exit(main())
