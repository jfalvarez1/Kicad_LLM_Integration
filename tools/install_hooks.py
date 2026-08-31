"""Install the pre-commit secret scanner.

Git hooks live in .git/hooks, which is not versioned, so cloning this repo does not
install them. Run this once per clone.

    python tools/install_hooks.py
"""
import io
import os
import stat
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOK = os.path.join(REPO, ".git", "hooks", "pre-commit")

BODY = """#!/bin/sh
# Installed by tools/install_hooks.py - blocks commits containing credentials.
# Bypass a genuine false positive with: git commit --no-verify
python "$(git rev-parse --show-toplevel)/tools/check_secrets.py" || exit 1
"""


def main():
    hooks_dir = os.path.dirname(HOOK)
    if not os.path.isdir(hooks_dir):
        print("no .git/hooks directory - is this a git checkout?")
        return 1

    if os.path.exists(HOOK):
        with io.open(HOOK, encoding="utf-8", errors="replace") as fh:
            if "check_secrets.py" in fh.read():
                print("pre-commit hook already installed")
                return 0
        print("a different pre-commit hook already exists at %s" % HOOK)
        print("merge them by hand rather than losing the existing one")
        return 1

    with io.open(HOOK, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(BODY)

    os.chmod(HOOK, os.stat(HOOK).st_mode | stat.S_IEXEC | stat.S_IXGRP | stat.S_IXOTH)

    print("installed %s" % os.path.relpath(HOOK, REPO))
    print("commits are now scanned for API keys and private keys first")
    return 0


if __name__ == "__main__":
    sys.exit(main())
