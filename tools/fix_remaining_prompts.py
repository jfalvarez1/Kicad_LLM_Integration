"""Apply the engineering preamble to the Ask dialog's two remaining prompt sites.

The first pass caught only OnAskButtonClick. QueryGeminiWithImage and the provider path
build the same prompt independently, so they kept the old "provide a detailed, helpful
response" wording - which is the phrasing that produced the confidently-wrong component
values in docs/local-model-validation.md.

Both sites are byte-identical, so one replacement with an asserted count of 2 covers them.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGET = os.path.join(REPO, "integration", "files", "eeschema", "dialogs",
                      "dialog_ask_gemini.cpp")

OLD = (
    '    wxString fullPrompt = wxT( "You are an expert electronics engineer and circuit '
    'designer assistant integrated into KiCad schematic editor. " );\n'
    '    fullPrompt += wxT( "I am showing you an image of my schematic along with '
    'detailed component information.\\n\\n" );\n'
    '    fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along '
    'with this text context:\\n\\n" );\n'
    '    fullPrompt += schematicContext;\n'
    '    fullPrompt += wxT( "\\n\\nUSER QUESTION:\\n" );\n'
    '    fullPrompt += aQuestion;\n'
    '    fullPrompt += wxT( "\\n\\nPlease provide a detailed, helpful response based on '
    'what you see in the schematic image and the component information provided." );\n'
)

NEW = (
    '    wxString fullPrompt = AI_CONTEXT::EngineeringPreamble();\n'
    '    fullPrompt += wxT( "You are given an image of the schematic and the component "\n'
    '                       "data extracted from it. Use both.\\n\\n" );\n'
    '    fullPrompt += schematicContext;\n'
    '    fullPrompt += wxT( "\\n\\nUSER QUESTION:\\n" );\n'
    '    fullPrompt += aQuestion;\n'
)

EXPECT = 2


def main():
    with io.open(TARGET, encoding="utf-8", newline="") as fh:
        raw = fh.read()

    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")

    n = text.count(OLD)
    if n == 0 and "detailed, helpful response" not in text:
        print("already applied")
        return 0

    if n != EXPECT:
        print("expected %d identical prompt sites, found %d - not writing" % (EXPECT, n))
        return 1

    text = text.replace(OLD, NEW)

    if "detailed, helpful response" in text:
        print("stale wording still present after replacement - not writing")
        return 1

    with io.open(TARGET, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)

    print("rewrote %d remaining prompt site(s) in dialog_ask_gemini.cpp" % n)
    return 0


if __name__ == "__main__":
    sys.exit(main())
