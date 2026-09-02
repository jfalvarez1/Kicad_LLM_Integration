"""Reserve the scene band at the top of the four remaining AI dialogs.

They now share AI_GLOW_PANEL, which paints its scenery in a band across the top. Without
reserving that height the first controls are laid out over the sun and the grid, which is
the exact problem the redesign set out to remove.

Also verifies each file includes ai_ui_components.h, since they reference AI_GLOW_PANEL.
Asserts every edit; writes nothing unless all of them apply.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLG = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")

TARGETS = [
    "dialog_bom_optimizer.cpp",
    "dialog_design_review.cpp",
    "dialog_doc_generator.cpp",
    "dialog_power_analysis.cpp",
]

ANCHOR = "    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );\n"

INSERT = (ANCHOR +
          "\n"
          "    // Reserve the decorative band AI_GLOW_PANEL paints across the top, so no\n"
          "    // control is laid out over the sun or the grid.\n"
          "    mainSizer->AddSpacer( AI_GLOW_PANEL::SceneBandHeight() );\n")


def main():
    staged = {}
    problems = []

    for name in TARGETS:
        path = os.path.join(DLG, name)

        with io.open(path, encoding="utf-8", newline="") as fh:
            raw = fh.read()

        crlf = "\r\n" in raw
        text = raw.replace("\r\n", "\n")

        if "SceneBandHeight()" in text:
            print("  --   %-28s already reserved" % name)
            continue

        # These reference AI_GLOW_PANEL but only picked the header up transitively through
        # panel_ai_provider.h. That compiles today and breaks the moment that include
        # changes, so depend on it directly.
        if "ai_ui_components.h" not in text:
            anchor = "#include <dialogs/panel_ai_provider.h>\n"
            if anchor not in text:
                problems.append("%s: no anchor to add the include after" % name)
                continue
            text = text.replace(anchor, anchor + "#include <dialogs/ai_ui_components.h>\n", 1)
            print("       %s: added the missing ai_ui_components.h include" % name)

        n = text.count(ANCHOR)
        if n != 1:
            problems.append("%s: expected 1 mainSizer creation, found %d" % (name, n))
            continue

        text = text.replace(ANCHOR, INSERT)
        staged[path] = (text, crlf)
        print("  ok   %-28s band reserved" % name)

    if problems:
        print()
        print("NOT WRITING - %d problem(s):" % len(problems))
        for p in problems:
            print("  ! %s" % p)
        return 1

    for path, (text, crlf) in staged.items():
        with io.open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(text.replace("\n", "\r\n") if crlf else text)

    print()
    print("rewrote %d file(s)" % len(staged))
    return 0


if __name__ == "__main__":
    sys.exit(main())
