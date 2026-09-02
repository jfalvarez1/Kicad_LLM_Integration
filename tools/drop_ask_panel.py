"""Finish the panel unification in the Ask dialog.

Unlike the other four, the Ask dialog declared its SYNTHWAVE_PANEL in the header and
implemented it in the .cpp, so repointing the constructor left m_mainPanel still typed as
SYNTHWAVE_PANEL* (which no longer compiles) plus a dead implementation.

Retypes the member, drops the class declaration and its now-orphaned methods.
Asserts each edit; writes nothing unless all apply.
"""
import io
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLG = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")
HDR = os.path.join(DLG, "dialog_ask_gemini.h")
CPP = os.path.join(DLG, "dialog_ask_gemini.cpp")


def read(p):
    with io.open(p, encoding="utf-8", newline="") as fh:
        raw = fh.read()
    return raw, ("\r\n" in raw), raw.replace("\r\n", "\n")


def write(p, text, crlf):
    with io.open(p, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)


def brace_span(text, start):
    brace = text.find("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                j = text.find(";", i)
                return start, (j + 1 if j != -1 and j - i < 4 else i + 1)
    return None


def func_span(text, start):
    """Span of a free function definition beginning at `start`."""
    brace = text.find("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return start, i + 1
    return None


def main():
    problems = []
    staged = {}

    # ---- header: retype the member, drop the class
    raw, crlf, text = read(HDR)

    if "AI_GLOW_PANEL*  m_mainPanel" in text:
        print("  --   header already updated")
    else:
        n = text.count("SYNTHWAVE_PANEL*  m_mainPanel;")
        if n != 1:
            problems.append("header: expected 1 m_mainPanel declaration, found %d" % n)
        else:
            text = text.replace("SYNTHWAVE_PANEL*  m_mainPanel;",
                                "AI_GLOW_PANEL*  m_mainPanel;")

            i = text.find("class SYNTHWAVE_PANEL : public wxPanel")
            if i == -1:
                problems.append("header: SYNTHWAVE_PANEL class not found")
            else:
                span = brace_span(text, i)
                if not span:
                    problems.append("header: could not brace-match SYNTHWAVE_PANEL")
                else:
                    text = text[:span[0]] + text[span[1]:]
                    staged[HDR] = (text, crlf)
                    print("  ok   header: m_mainPanel retyped, class removed")

    # ---- cpp: drop the orphaned method definitions
    raw, crlf, text = read(CPP)

    if "SYNTHWAVE_PANEL::" not in text:
        print("  --   cpp already clean")
    else:
        removed = 0
        while True:
            # The return type may sit on the previous line or the same one, so allow both.
            m = re.search(r"^[\w:&<>*\s]*?\bSYNTHWAVE_PANEL::[\w~]+\s*\(", text, re.M)
            if not m:
                break
            span = func_span(text, m.start())
            if not span:
                problems.append("cpp: could not brace-match a SYNTHWAVE_PANEL method")
                break
            text = text[:span[0]] + text[span[1]:]
            removed += 1
            if removed > 10:
                problems.append("cpp: removal loop ran away")
                break

        if removed:
            staged[CPP] = (text, crlf)
            print("  ok   cpp: removed %d orphaned SYNTHWAVE_PANEL method(s)" % removed)

    if problems:
        print()
        print("NOT WRITING - %d problem(s):" % len(problems))
        for p in problems:
            print("  ! %s" % p)
        return 1

    for path, (text, crlf) in staged.items():
        write(path, text, crlf)

    print()
    print("rewrote %d file(s)" % len(staged))
    return 0


if __name__ == "__main__":
    sys.exit(main())
