"""One-shot migration: src_overlay/ -> integration/files/ + integration/patches/.

Splits the old whole-file overlay into:
  integration/files/   additive sources that do not exist upstream (copied verbatim)
  (core-file hooks become patches, generated later by make_patches.py)

Generated build artifacts and the dead dialog_ask_gemini_part1.cpp fragment are dropped.
Run once from the repository root.
"""
import os
import shutil
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OVERLAY = os.path.join(REPO, "src_overlay")
KICAD = os.path.join(REPO, "kicad-source")
FILES = os.path.join(REPO, "integration", "files")

# Build-time artifacts generated from markdown; they were swept in by accident.
GENERATED_MARKERS = (
    "pcb_calculator" + os.sep,
    os.path.join("pcbnew", "dialogs", "panel_setup_rules_help_"),
)

# Dead fragment: redefines the same static members as dialog_ask_gemini.cpp,
# never referenced by any CMakeLists -> duplicate symbols if ever compiled.
DEAD = {os.path.join("eeschema", "dialogs", "dialog_ask_gemini_part1.cpp")}


def classify(rel):
    if rel in DEAD:
        return "dead"
    if any(m in rel for m in GENERATED_MARKERS):
        return "generated"
    if os.path.exists(os.path.join(KICAD, rel)):
        return "core"
    return "additive"


def main():
    if not os.path.isdir(OVERLAY):
        print("no src_overlay/ - already migrated?")
        return 1
    if not os.path.isdir(KICAD):
        print("kicad-source/ missing - clone KiCad first")
        return 1

    buckets = {"additive": [], "core": [], "generated": [], "dead": []}
    for root, _dirs, names in os.walk(OVERLAY):
        for name in names:
            rel = os.path.relpath(os.path.join(root, name), OVERLAY)
            buckets[classify(rel)].append(rel)

    for rel in sorted(buckets["additive"]):
        dest = os.path.join(FILES, rel)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy2(os.path.join(OVERLAY, rel), dest)
        print("files/  %s" % rel.replace(os.sep, "/"))

    print()
    print("additive copied to integration/files/ : %d" % len(buckets["additive"]))
    print("core files (become patches)           : %d" % len(buckets["core"]))
    print("generated artifacts dropped           : %d" % len(buckets["generated"]))
    print("dead fragments dropped                : %d" % len(buckets["dead"]))
    for rel in sorted(buckets["core"]):
        print("   core: %s" % rel.replace(os.sep, "/"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
