"""Port the schematic-capture code in the AI dialogs from KiCad 9 to KiCad 10.

KiCad 10 removed SCH_EDIT_FRAME::PrintPage and moved single-page rendering onto
SCH_PRINTOUT (eeschema/printing/sch_printout.h). All five dialogs screenshot the
schematic with the identical KiCad 9 idiom, so this rewrites that one call and adds the
header, following SCH_EDIT_FRAME::DrawCurrentSheetToClipboard in eeschema/sheet.cpp.

Every replacement must match exactly once. Failures are collected and nothing is written
unless all of them succeed, so a partial edit is never left behind.

    python tools/fix_printpage.py            # apply
    python tools/fix_printpage.py --check    # report only
"""
import argparse
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIALOGS = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")

TARGETS = [
    "dialog_ask_gemini.cpp",
    "dialog_bom_optimizer.cpp",
    "dialog_design_review.cpp",
    "dialog_doc_generator.cpp",
    "dialog_power_analysis.cpp",
]

OLD_CALL = """    cfg->SetLayerColor( LAYER_DRAWINGSHEET, cfg->GetLayerColor( LAYER_SCHEMATIC_DRAWINGSHEET ) );
    m_parent->PrintPage( cfg );
"""

NEW_CALL = """    cfg->SetLayerColor( LAYER_DRAWINGSHEET, cfg->GetLayerColor( LAYER_SCHEMATIC_DRAWINGSHEET ) );

    // KiCad 10 removed SCH_EDIT_FRAME::PrintPage; single-page rendering now lives on
    // SCH_PRINTOUT. This mirrors SCH_EDIT_FRAME::DrawCurrentSheetToClipboard in
    // eeschema/sheet.cpp - the printout applies its own scaling, so reset the DC scale
    // first, and aForPrinting is false because we are drawing into a wxMemoryDC.
    dc.SetUserScale( 1.0, 1.0 );
    SCH_PRINTOUT printout( m_parent, wxEmptyString );
    printout.PrintPage( m_parent->GetScreen(), &dc, false );
"""

ANCHOR_INCLUDE = "#include <sch_edit_frame.h>\n"
NEW_INCLUDE = "#include <sch_edit_frame.h>\n#include <printing/sch_printout.h>\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true", help="report without writing")
    args = ap.parse_args()

    problems = []
    staged = {}

    for name in TARGETS:
        path = os.path.join(DIALOGS, name)

        if not os.path.exists(path):
            problems.append("%s: missing" % name)
            continue

        with open(path, "r", encoding="utf-8", errors="strict", newline="") as fh:
            raw = fh.read()

        # These files are CRLF. Match against a normalised copy, then restore the file's
        # own ending on write, so the edit does not rewrite every line in the diff.
        crlf = "\r\n" in raw
        text = raw.replace("\r\n", "\n")

        if "SCH_PRINTOUT printout(" in text:
            print("  --   %-30s already ported" % name)
            continue

        n_call = text.count(OLD_CALL)
        if n_call != 1:
            problems.append("%s: expected 1 PrintPage call site, found %d"
                            % (name, n_call))
            continue

        n_inc = text.count(ANCHOR_INCLUDE)
        if n_inc != 1:
            problems.append("%s: expected 1 sch_edit_frame.h include, found %d"
                            % (name, n_inc))
            continue

        if "printing/sch_printout.h" in text:
            new = text.replace(OLD_CALL, NEW_CALL)
        else:
            new = text.replace(ANCHOR_INCLUDE, NEW_INCLUDE)
            new = new.replace(OLD_CALL, NEW_CALL)

        staged[path] = new.replace("\n", "\r\n") if crlf else new
        print("  ok   %-30s call site + include" % name)

    if problems:
        print()
        print("NOT WRITING - %d problem(s):" % len(problems))
        for p in problems:
            print("  ! %s" % p)
        return 1

    if args.check:
        print()
        print("check only: %d file(s) would be rewritten" % len(staged))
        return 0

    for path, text in staged.items():
        with open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(text)

    print()
    print("rewrote %d file(s)" % len(staged))
    return 0


if __name__ == "__main__":
    sys.exit(main())
