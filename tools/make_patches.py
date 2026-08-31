"""Capture the fork's core-file edits from kicad-source/ into integration/patches/.

Additive files (those git reports as untracked) are copied into integration/files/
instead - they need no patch. Run this after editing anything inside kicad-source/.

    python tools/make_patches.py
"""
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD = os.path.join(REPO, "kicad-source")
PATCHES = os.path.join(REPO, "integration", "patches")
FILES = os.path.join(REPO, "integration", "files")


def git(*args):
    out = subprocess.run(["git", "-C", KICAD] + list(args),
                         capture_output=True, text=True, encoding="utf-8",
                         errors="replace")
    if out.returncode != 0:
        raise SystemExit("git %s failed:\n%s" % (" ".join(args), out.stderr))
    return out.stdout


def main():
    if not os.path.isdir(os.path.join(KICAD, ".git")):
        raise SystemExit("kicad-source/ is not a git checkout")

    base = git("rev-parse", "HEAD").strip()

    # --- tracked, modified files become patches ---
    changed = [p for p in git("diff", "--name-only").splitlines() if p.strip()]

    if os.path.isdir(PATCHES):
        shutil.rmtree(PATCHES)
    os.makedirs(PATCHES)

    for i, path in enumerate(sorted(changed), start=1):
        diff = git("diff", "--", path)
        name = "%04d-%s.patch" % (i, path.replace("/", "__").replace("\\", "__"))
        with open(os.path.join(PATCHES, name), "w", encoding="utf-8",
                  newline="\n") as fh:
            fh.write(diff)
        added = sum(1 for l in diff.splitlines()
                    if l.startswith("+") and not l.startswith("+++"))
        removed = sum(1 for l in diff.splitlines()
                      if l.startswith("-") and not l.startswith("---"))
        print("patch  %-52s +%-4d -%d" % (path, added, removed))

    # --- untracked files are additive; mirror them into integration/files/ ---
    untracked = [p for p in git("ls-files", "--others", "--exclude-standard").splitlines()
                 if p.strip()]
    for path in sorted(untracked):
        src = os.path.join(KICAD, path.replace("/", os.sep))
        dst = os.path.join(FILES, path.replace("/", os.sep))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)

    with open(os.path.join(PATCHES, "BASE"), "w", encoding="utf-8",
              newline="\n") as fh:
        fh.write(base + "\n")

    print()
    print("base commit      : %s" % base)
    print("patched files    : %d" % len(changed))
    print("additive files   : %d" % len(untracked))
    print("patches written  : %s" % os.path.relpath(PATCHES, REPO))
    return 0


if __name__ == "__main__":
    sys.exit(main())
