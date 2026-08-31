"""Replace the Ask dialog's generic preamble with AI_CONTEXT::EngineeringPreamble().

The old text asked for "a detailed, helpful response", which is exactly what produced the
confidently-wrong component values recorded in docs/local-model-validation.md. The shared
preamble asks for the governing equation, a sanity check, and an explicit "cannot tell
from what I was shown" when that is the honest answer.

Exact-match, asserted to hit once; writes nothing unless the replacement applies.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGET = os.path.join(REPO, "integration", "files", "eeschema", "dialogs",
                      "dialog_ask_gemini.cpp")

OLD = '''    wxString fullPrompt = wxT( "You are an expert electronics engineer and circuit designer assistant integrated into KiCad schematic editor. " );
    fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\\n\\n" );
    fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\\n\\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\\n\\nUSER QUESTION:\\n" );
    fullPrompt += question;
    fullPrompt += wxT( "\\n\\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );
'''

NEW = '''    wxString fullPrompt = AI_CONTEXT::EngineeringPreamble();
    fullPrompt += wxT( "You are given an image of the schematic and the component data "
                       "extracted from it. Use both.\\n\\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\\n\\nUSER QUESTION:\\n" );
    fullPrompt += question;
'''


def main():
    with io.open(TARGET, encoding="utf-8", newline="") as fh:
        raw = fh.read()

    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")

    if "AI_CONTEXT::EngineeringPreamble()" in text:
        print("already applied")
        return 0

    n = text.count(OLD)
    if n != 1:
        print("expected exactly 1 match for the old preamble, found %d - not writing" % n)
        return 1

    text = text.replace(OLD, NEW)

    with io.open(TARGET, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)

    print("rewrote the Ask dialog prompt to use the shared engineering preamble")
    return 0


if __name__ == "__main__":
    sys.exit(main())
