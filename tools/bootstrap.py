"""Fetch the KiCad release this fork targets and apply the integration onto it.

kicad-source/ is a build input, not part of this repository - it is cloned on demand at
the tag named in integration/KICAD_VERSION, then patched.

    python tools/bootstrap.py                 # clone (if needed) + apply
    python tools/bootstrap.py --reset         # discard local KiCad edits first
    python tools/bootstrap.py --tag 10.0.7    # target a different KiCad release
"""
import argparse
import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD = os.path.join(REPO, "kicad-source")
VERSION_FILE = os.path.join(REPO, "integration", "KICAD_VERSION")
UPSTREAM = "https://gitlab.com/kicad/code/kicad.git"


def run(cmd, **kw):
    print("  $ %s" % " ".join(cmd))
    return subprocess.run(cmd, **kw)


def target_tag(override):
    if override:
        return override
    if os.path.exists(VERSION_FILE):
        with open(VERSION_FILE, encoding="utf-8") as fh:
            return fh.read().strip()
    raise SystemExit("no --tag given and integration/KICAD_VERSION is missing")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--tag", help="KiCad tag to target (default: integration/KICAD_VERSION)")
    ap.add_argument("--reset", action="store_true",
                    help="git checkout -- . in kicad-source before applying")
    args = ap.parse_args()

    tag = target_tag(args.tag)

    if not os.path.isdir(os.path.join(KICAD, ".git")):
        print("cloning KiCad %s (shallow) ..." % tag)
        res = run(["git", "clone", "--depth", "1", "--branch", tag,
                   "--single-branch", UPSTREAM, KICAD])
        if res.returncode != 0:
            raise SystemExit("clone failed")
    else:
        print("kicad-source/ already present")
        have = subprocess.run(["git", "-C", KICAD, "describe", "--tags"],
                              capture_output=True, text=True).stdout.strip()
        if have and have != tag:
            print("  WARNING: checkout is %s but this fork targets %s" % (have, tag))
            print("  Delete kicad-source/ and re-run to switch releases.")

    if args.reset:
        print("resetting tracked KiCad files ...")
        run(["git", "-C", KICAD, "checkout", "--", "."])

    print()
    print("applying integration ...")
    res = run([sys.executable, os.path.join(REPO, "tools", "apply_integration.py")])
    return res.returncode


if __name__ == "__main__":
    sys.exit(main())
