"""Apply the fork onto a pristine kicad-source/ checkout.

Copies integration/files/ over the tree, then applies integration/patches/ in order.
This replaces the old restore_changes.py, which copied whole KiCad 9 files over the
tree and silently reverted upstream work.

    python tools/apply_integration.py            # apply
    python tools/apply_integration.py --check    # dry run, change nothing
"""
import argparse
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD = os.path.join(REPO, "kicad-source")
PATCHES = os.path.join(REPO, "integration", "patches")
FILES = os.path.join(REPO, "integration", "files")


def git(*args, **kw):
    return subprocess.run(["git", "-C", KICAD] + list(args),
                          capture_output=True, text=True, encoding="utf-8",
                          errors="replace", **kw)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true",
                    help="verify the patches apply; do not modify anything")
    args = ap.parse_args()

    if not os.path.isdir(KICAD):
        raise SystemExit("kicad-source/ missing - clone KiCad there first")

    expected = None
    base_file = os.path.join(PATCHES, "BASE")
    if os.path.exists(base_file):
        with open(base_file, encoding="utf-8") as fh:
            expected = fh.read().strip()

    head = git("rev-parse", "HEAD").stdout.strip()
    if expected and head != expected:
        print("WARNING: kicad-source is at %s but the patches were made against %s."
              % (head[:12], expected[:12]))
        print("         Patches may need refreshing - see tools/make_patches.py.")
        print()

    # --- additive files ---
    copied = 0
    for root, _dirs, names in os.walk(FILES):
        for name in names:
            rel = os.path.relpath(os.path.join(root, name), FILES)
            dst = os.path.join(KICAD, rel)
            if not args.check:
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(os.path.join(FILES, rel), dst)
            copied += 1
    print("%s %d additive files" % ("would copy" if args.check else "copied", copied))

    # --- patches ---
    patches = sorted(p for p in os.listdir(PATCHES) if p.endswith(".patch"))
    failed = []
    already = 0

    for name in patches:
        path = os.path.join(PATCHES, name)

        # A patch that is already in the tree cannot be applied again. Reverse-checking
        # first tells "already applied" apart from a genuine conflict, so re-running this
        # on a patched tree is a no-op instead of a wall of false failures.
        if git("apply", "--reverse", "--check", path).returncode == 0:
            already += 1
            print("  --    %s (already applied)" % name)
            continue

        cmd = ["apply", "--check"] if args.check else ["apply"]
        res = git(*(cmd + [path]))

        if res.returncode == 0:
            print("  ok    %s" % name)
        else:
            failed.append(name)
            print("  FAIL  %s" % name)
            print("        %s" % res.stderr.strip().replace("\n", "\n        "))

    print()
    if failed:
        print("%d of %d patches did not apply (%d were already in the tree)."
              % (len(failed), len(patches), already))
        print("Fix those files by hand in kicad-source/, then run tools/make_patches.py.")
        print("To start clean instead: python tools/bootstrap.py --reset")
        return 1

    applied = len(patches) - already
    print("%d patch(es) applied, %d already present - tree is up to date"
          % (applied, already))
    return 0


if __name__ == "__main__":
    sys.exit(main())
