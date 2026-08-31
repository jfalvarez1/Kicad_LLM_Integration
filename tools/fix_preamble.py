r"""Rewrite AI_CONTEXT::EngineeringPreamble() with a correctly escaped string literal.

The first attempt was generated through `python -c "..."`, where the shell collapsed the
backslash escapes before Python saw them, so every intended \n became a real newline and
split the C string across lines:

    "editor. Follow these rules:
    "

which the compiler reported as `missing terminating " character`. This script is a file,
so nothing rewrites its escapes, and the raw docstring/raw literals keep \n as two
characters all the way to disk.
"""
import io
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGET = os.path.join(REPO, "integration", "files", "eeschema", "ai", "ai_context.cpp")

# Each element is one C++ source line inside the wxT( ... ) literal. Written with \\n so
# the file on disk contains a backslash followed by n.
LINES = [
    r'        "You are an electronics engineering assistant working inside KiCad\'s "',
    r'        "schematic editor. Follow these rules:\n"',
    r'        "1. Ground every statement about this board in the component list and "',
    r'        "image you were given. Never invent a reference designator or a value that "',
    r'        "is not there. If something cannot be determined from what you were shown, "',
    r'        "say so plainly.\n"',
    r'        "2. For any quantitative answer, show the governing equation, substitute "',
    r'        "the numbers, and give the result with units. A value stated without the "',
    r'        "expression that produced it is not an acceptable answer.\n"',
    r'        "3. Sanity-check what you compute before presenting it. Inductor ripple "',
    r'        "current should be a fraction of the load current, never a multiple of it; "',
    r'        "a linear regulator\'s efficiency is Vout/Vin; dissipation and junction "',
    r'        "temperature must be physically plausible. If a check fails, correct the "',
    r'        "answer rather than presenting it.\n"',
    r'        "4. Distinguish what a part cannot do from what this circuit does not use. "',
    r'        "State a device limit only when you are confident of the number, and give "',
    r'        "the range when the datasheet specifies one.\n"',
    r'        "5. Treat suggested component values as starting points to verify against a "',
    r'        "datasheet, and name the parameter that dominates the choice - switching "',
    r'        "frequency and allowed ripple for an inductor, ESR and ripple for a "',
    r'        "capacitor - so the value can be rechecked.\n"',
    r'        "6. Be concise. A short correct answer beats a long one, and do not read "',
    r'        "the component list back.\n\n" );',
]

NEW_FUNC = (
    "wxString AI_CONTEXT::EngineeringPreamble()\n"
    "{\n"
    "    // One shared block so every dialog asks for the same engineering discipline.\n"
    "    return wxT(\n"
    + "\n".join(LINES) + "\n"
    "}\n"
)


def main():
    with io.open(TARGET, encoding="utf-8", newline="") as fh:
        raw = fh.read()

    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")

    # Drop everything from the function header to end of file, then re-append.
    idx = text.find("wxString AI_CONTEXT::EngineeringPreamble()")
    if idx == -1:
        print("EngineeringPreamble() not found - nothing to fix")
        return 1

    text = text[:idx].rstrip("\n") + "\n\n\n" + NEW_FUNC

    # The literal must contain no raw newline between quotes.
    body = text[idx:]
    for line in body.splitlines():
        if line.count('"') % 2 == 1:
            print("unbalanced quotes on: %s" % line)
            return 1

    with io.open(TARGET, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)

    n = len(re.findall(r"\\n", NEW_FUNC))
    print("rewrote EngineeringPreamble(); %d escaped newlines kept as two characters" % n)
    return 0


if __name__ == "__main__":
    sys.exit(main())
