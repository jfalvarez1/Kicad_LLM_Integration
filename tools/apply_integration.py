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
    for name in patches:
        path = os.path.join(PATCHES, name)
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
        print("%d/%d patches failed to apply." % (len(failed), len(patches)))
        print("Refresh them against the current KiCad: apply what still fits, fix the")
        print("rest by hand in kicad-source/, then run tools/make_patches.py.")
        return 1

    print("all %d patches applied cleanly" % len(patches))
    return 0


if __name__ == "__main__":
    sys.exit(main())
