"""Prepend AI_CONTEXT::EngineeringPreamble() to the other four AI dialogs' prompts.

The Ask dialog already uses it. BOM Optimizer, Design Review, Power Analysis and Doc
Generator each build their own prompt starting with a task-specific role line, which is
worth keeping - so the shared discipline rules are prepended rather than substituted.

Every replacement asserts its expected count, and nothing is written unless all of them
match, so a partial edit is never left behind.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLG = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")

PREFIX = "AI_CONTEXT::EngineeringPreamble() + "

# file -> (exact text to find, expected occurrences)
EDITS = {
    "dialog_bom_optimizer.cpp": (
        'wxString prompt = wxT( "You are an expert electronics engineer and procurement specialist. "', 2),
    "dialog_design_review.cpp": (
        'wxString prompt = wxT( "You are an expert electronics design engineer performing a design review. "', 2),
    "dialog_power_analysis.cpp": (
        'wxString prompt = wxT( "You are an expert power electronics engineer. "', 2),
    "dialog_doc_generator.cpp": (
        "wxString prompt = GetDocTypePrompt( ", 2),
}


def main():
    staged = {}
    problems = []

    for name, (needle, expect) in EDITS.items():
        path = os.path.join(DLG, name)

        with io.open(path, encoding="utf-8", newline="") as fh:
            raw = fh.read()

        crlf = "\r\n" in raw
        text = raw.replace("\r\n", "\n")

        if PREFIX in text:
            print("  --   %-30s already applied" % name)
            continue

        n = text.count(needle)
        if n != expect:
            problems.append("%s: expected %d occurrence(s) of the prompt init, found %d"
                            % (name, expect, n))
            continue

        replacement = needle.replace("wxString prompt = ", "wxString prompt = " + PREFIX)
        text = text.replace(needle, replacement)

        staged[path] = text.replace("\n", "\r\n") if crlf else text
        print("  ok   %-30s %d site(s)" % (name, n))

    if problems:
        print()
        print("NOT WRITING - %d problem(s):" % len(problems))
        for p in problems:
            print("  ! %s" % p)
        return 1

    for path, text in staged.items():
        with io.open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(text)

    print()
    print("rewrote %d file(s)" % len(staged))
    return 0


if __name__ == "__main__":
    sys.exit(main())
