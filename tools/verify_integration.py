"""Static consistency checks over the patched kicad-source/ tree.

Catches the failure modes that actually bite this fork, without needing a toolchain:

  1. a .cpp listed in CMakeLists.txt that does not exist on disk
  2. a source file on disk that no CMakeLists.txt ever compiles
  3. a SCH_ACTIONS member used but never declared or never defined
  4. a SYNTHWAVE:: symbol used but not declared in the header
  5. a DIALOG_* class constructed but whose header is missing
  6. an #include of one of our own headers that does not resolve

    python tools/verify_integration.py
"""
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD = os.path.join(REPO, "kicad-source")

problems = []
notes = []


def read(path):
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        return fh.read()


# ---------------------------------------------------------------- 1 & 2: CMake
OUR_SOURCES = {
    "eeschema": [
        "ai/ai_context.cpp", "ai/ai_provider_claude.cpp", "ai/ai_provider_gemini.cpp",
        "ai/ai_provider_manager.cpp", "ai/ai_provider_ollama.cpp",
        "ai/ai_provider_openai.cpp", "ai/power_analyzer.cpp",
        "dialogs/dialog_ask_gemini.cpp", "dialogs/dialog_bom_optimizer.cpp",
        "dialogs/dialog_design_review.cpp", "dialogs/dialog_doc_generator.cpp",
        "dialogs/dialog_power_analysis.cpp", "dialogs/panel_ai_context.cpp",
        "dialogs/panel_ai_provider.cpp",
    ],
    "common": [
        "widgets/synthwave_checkbox.cpp",
        "widgets/synthwave_theme.cpp",
    ],
}

for subdir, sources in OUR_SOURCES.items():
    cmake_path = os.path.join(KICAD, subdir, "CMakeLists.txt")
    cmake = read(cmake_path) if os.path.exists(cmake_path) else ""

    for rel in sources:
        disk = os.path.join(KICAD, subdir, rel.replace("/", os.sep))

        if not os.path.exists(disk):
            problems.append("missing on disk: %s/%s" % (subdir, rel))
        if rel not in cmake:
            problems.append("not registered in %s/CMakeLists.txt: %s" % (subdir, rel))

# every additive .cpp we ship must be in one of the lists above
shipped = set()
files_root = os.path.join(REPO, "integration", "files")
for root, _dirs, names in os.walk(files_root):
    for name in names:
        if name.endswith(".cpp"):
            rel = os.path.relpath(os.path.join(root, name), files_root)
            shipped.add(rel.replace(os.sep, "/"))

declared = set()
for subdir, sources in OUR_SOURCES.items():
    for rel in sources:
        declared.add("%s/%s" % (subdir, rel))

for rel in sorted(shipped - declared):
    problems.append("shipped but never compiled by any CMakeLists: %s" % rel)


# ------------------------------------------------------- 3: SCH_ACTIONS wiring
actions_h = read(os.path.join(KICAD, "eeschema", "tools", "sch_actions.h"))
actions_cpp = read(os.path.join(KICAD, "eeschema", "tools", "sch_actions.cpp"))

OUR_ACTIONS = ["aiAssistant", "generateDocumentation", "bomOptimizer",
               "powerAnalysis", "designReview"]

for act in OUR_ACTIONS:
    if not re.search(r"static\s+TOOL_ACTION\s+%s\s*;" % act, actions_h):
        problems.append("SCH_ACTIONS::%s not declared in sch_actions.h" % act)
    if not re.search(r"SCH_ACTIONS::%s\s*\(" % act, actions_cpp):
        problems.append("SCH_ACTIONS::%s not defined in sch_actions.cpp" % act)

ctrl_h = read(os.path.join(KICAD, "eeschema", "tools", "sch_editor_control.h"))
ctrl_cpp = read(os.path.join(KICAD, "eeschema", "tools", "sch_editor_control.cpp"))

OUR_HANDLERS = ["AiAssistant", "GenerateDocumentation", "BomOptimizer",
                "PowerAnalysis", "DesignReview"]

for fn in OUR_HANDLERS:
    if not re.search(r"int\s+%s\s*\(\s*const\s+TOOL_EVENT" % fn, ctrl_h):
        problems.append("SCH_EDITOR_CONTROL::%s not declared in the header" % fn)
    if not re.search(r"SCH_EDITOR_CONTROL::%s\s*\(" % fn, ctrl_cpp):
        problems.append("SCH_EDITOR_CONTROL::%s not defined" % fn)
    if not re.search(r"Go\(\s*&SCH_EDITOR_CONTROL::%s\b" % fn, ctrl_cpp):
        problems.append("SCH_EDITOR_CONTROL::%s never registered via Go()" % fn)

# every action must be reachable from the menu
menubar = read(os.path.join(KICAD, "eeschema", "menubar.cpp"))
for act in OUR_ACTIONS:
    if "SCH_ACTIONS::%s" % act not in menubar:
        notes.append("SCH_ACTIONS::%s is not in any menu" % act)


# ------------------------------------------------------------- 4: SYNTHWAVE ns
theme_h = read(os.path.join(KICAD, "include", "widgets", "synthwave_theme.h"))
theme_cpp = read(os.path.join(KICAD, "common", "widgets", "synthwave_theme.cpp"))

used = set()
for root, _dirs, names in os.walk(KICAD):
    if os.sep + ".git" in root:
        continue
    for name in names:
        if not name.endswith((".cpp", ".h")):
            continue
        for m in re.finditer(r"SYNTHWAVE::(\w+)", read(os.path.join(root, name))):
            used.add(m.group(1))

for sym in sorted(used):
    if not re.search(r"\b%s\s*\(" % sym, theme_h):
        problems.append("SYNTHWAVE::%s used but not declared in synthwave_theme.h" % sym)
    if not re.search(r"\b%s\s*\(" % sym, theme_cpp):
        problems.append("SYNTHWAVE::%s declared but not defined in synthwave_theme.cpp" % sym)


# --------------------------------------------------- 5 & 6: dialogs / includes
DIALOGS = {
    "DIALOG_ASK_GEMINI": "dialogs/dialog_ask_gemini.h",
    "DIALOG_DOC_GENERATOR": "dialogs/dialog_doc_generator.h",
    "DIALOG_BOM_OPTIMIZER": "dialogs/dialog_bom_optimizer.h",
    "DIALOG_POWER_ANALYSIS": "dialogs/dialog_power_analysis.h",
    "DIALOG_DESIGN_REVIEW": "dialogs/dialog_design_review.h",
}

for cls, header in DIALOGS.items():
    path = os.path.join(KICAD, "eeschema", header.replace("/", os.sep))

    if not os.path.exists(path):
        problems.append("%s header missing: eeschema/%s" % (cls, header))
        continue

    text = read(path)
    if not re.search(r"class\s+%s\b" % cls, text):
        problems.append("%s not declared in %s" % (cls, header))
    # the call sites construct it with just the frame
    if not re.search(r"%s\s*\(\s*(?:SCH_EDIT_FRAME|wxWindow)" % cls, text):
        notes.append("%s: could not confirm a single-argument constructor" % cls)

    if "#include <%s>" % header not in ctrl_cpp:
        problems.append("%s used in sch_editor_control.cpp without including %s"
                        % (cls, header))


# ------------------------------------------------------------------- report
print("=" * 70)
if problems:
    print("PROBLEMS (%d)" % len(problems))
    print("=" * 70)
    for p in problems:
        print("  ! %s" % p)
else:
    print("no problems found")
print()

if notes:
    print("notes (%d)" % len(notes))
    for n in notes:
        print("  - %s" % n)
    print()

print("checked %d SYNTHWAVE symbols, %d actions, %d dialogs"
      % (len(used), len(OUR_ACTIONS), len(DIALOGS)))

sys.exit(1 if problems else 0)
