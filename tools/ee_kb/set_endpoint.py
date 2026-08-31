"""Point the fork's Ollama provider at either the plain daemon or the retrieval proxy.

    python tools/ee_kb/set_endpoint.py grounded   # http://localhost:11435 (rag_proxy)
    python tools/ee_kb/set_endpoint.py direct     # http://localhost:11434 (ollama)
    python tools/ee_kb/set_endpoint.py            # report what is set now

Edits only the Endpoint line under [Ollama] in ai_providers.ini, leaving every other
setting - and the other providers - untouched.
"""
import os
import re
import sys

INI = os.path.join(os.environ.get("APPDATA", ""), "kicad", "ai_providers.ini")

MODES = {
    "direct":   "http://localhost:11434",
    "grounded": "http://localhost:11435",
}


def read():
    if not os.path.exists(INI):
        return None
    with open(INI, encoding="utf-8", errors="replace") as fh:
        return fh.read()


def current(text):
    m = re.search(r"^\[Ollama\](.*?)(?=^\[|\Z)", text, re.S | re.M)
    if not m:
        return None
    e = re.search(r"^Endpoint\s*=\s*(\S+)", m.group(1), re.M)
    return e.group(1) if e else None


def main():
    text = read()
    if text is None:
        print("no ai_providers.ini at %s" % INI)
        print("Open the AI Assistant once and press CONFIG to create it.")
        return 1

    if len(sys.argv) < 2:
        url = current(text)
        label = next((k for k, v in MODES.items() if v == url), "custom")
        print("endpoint: %s  (%s)" % (url, label))
        return 0

    mode = sys.argv[1].lower()
    if mode not in MODES:
        print("mode must be one of: %s" % ", ".join(sorted(MODES)))
        return 2

    want = MODES[mode]
    if current(text) == want:
        print("already %s (%s)" % (mode, want))
        return 0

    def fix(block):
        body = block.group(1)
        if re.search(r"^Endpoint\s*=", body, re.M):
            body = re.sub(r"^Endpoint\s*=.*$", "Endpoint=" + want, body, count=1, flags=re.M)
        else:
            body = "\nEndpoint=" + want + body
        return "[Ollama]" + body

    new = re.sub(r"^\[Ollama\](.*?)(?=^\[|\Z)", fix, text, count=1, flags=re.S | re.M)

    if new == text:
        print("could not find an [Ollama] section to update")
        return 1

    with open(INI, "w", encoding="utf-8") as fh:
        fh.write(new)

    print("endpoint set to %s (%s)" % (want, mode))
    return 0


if __name__ == "__main__":
    sys.exit(main())
