"""Make the per-dialog synth labels paint their own surface.

They were wxTRANSPARENT_WINDOW and relied on the parent repainting underneath first. That
is timing-dependent: the identical label rendered in the Ask dialog and was invisible in
the BOM Optimizer, taking the dialog title and the PROVIDER/MODEL captions with it.

The content area behind these labels is one flat colour now, so filling it is exact and
removes the dependency entirely.

Only touches label paint handlers, identified by the wxPaintDC + SetBackgroundMode pair
with no drawing between them. Asserts each edit; writes nothing unless all apply.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLG = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")

FILL = ("        // Paint the surface rather than relying on the parent showing through:\n"
        "        // a transparent window composites only if the parent repaints underneath\n"
        "        // first, which made this label vanish in some dialogs and not others.\n"
        "        dc.SetBackground( wxBrush( AI_COLORS::BG_DARK ) );\n"
        "        dc.Clear();\n\n")

# file -> (exact block to replace, expected count)
EDITS = {
    "dialog_ask_gemini.cpp": (
        "    wxPaintDC dc( this );\n"
        "\n"
        "    // Do NOT fill background - let parent show through\n"
        "    dc.SetBackgroundMode( wxTRANSPARENT );\n",
        1,
        "    wxPaintDC dc( this );\n"
        "\n"
        "    // Paint the surface rather than relying on the parent showing through: a\n"
        "    // transparent window composites only if the parent repaints underneath first,\n"
        "    // which made labels vanish in some dialogs and not others.\n"
        "    dc.SetBackground( wxBrush( AI_COLORS::BG_DARK ) );\n"
        "    dc.Clear();\n"
        "\n"
        "    dc.SetBackgroundMode( wxTRANSPARENT );\n"),
}

# The other dialogs share one indented form.
SHARED_OLD = ("        wxPaintDC dc( this );\n"
              "        dc.SetBackgroundMode( wxTRANSPARENT );\n")
SHARED_NEW = ("        wxPaintDC dc( this );\n"
              + FILL +
              "        dc.SetBackgroundMode( wxTRANSPARENT );\n")

# doc_generator has two: its label and its custom checkbox, which is the same kind of
# transparent window and would fail the same way.
for name, count in [("dialog_bom_optimizer.cpp", 1),
                    ("dialog_design_review.cpp", 1),
                    ("dialog_doc_generator.cpp", 2),
                    ("dialog_power_analysis.cpp", 1)]:
    EDITS[name] = (SHARED_OLD, count, SHARED_NEW)


def main():
    staged = {}
    problems = []

    for name, (old, expect, new) in EDITS.items():
        path = os.path.join(DLG, name)

        with io.open(path, encoding="utf-8", newline="") as fh:
            raw = fh.read()

        crlf = "\r\n" in raw
        text = raw.replace("\r\n", "\n")

        if "Paint the surface rather than relying" in text:
            print("  --   %-28s already fixed" % name)
            continue

        # ai_ui_components.h supplies AI_COLORS
        if "ai_ui_components.h" not in text:
            problems.append("%s: does not include ai_ui_components.h" % name)
            continue

        n = text.count(old)
        if n != expect:
            problems.append("%s: expected %d label paint block(s), found %d"
                            % (name, expect, n))
            continue

        text = text.replace(old, new)
        staged[path] = (text, crlf)
        print("  ok   %-28s %d label(s)" % (name, n))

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
