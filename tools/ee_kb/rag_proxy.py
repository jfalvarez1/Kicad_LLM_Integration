"""An Ollama-compatible proxy that grounds answers in the local EE knowledge base.

Point the fork's Ollama endpoint at this instead of at Ollama itself and every schematic
question is answered against your own datasheets, textbooks and notes, with citations -
no C++ change and no rebuild, because it speaks the same wire protocol.

    KiCad  ->  rag_proxy :11435  ->  ollama :11434
                    |
                    +-- retrieves from ee_kb.sqlite and injects the passages

Why: validating the local model against KiCad's pic_programmer demo (see
docs/local-model-validation.md) showed it inventing a buck inductor value roughly 36x too
small. The formula that fixes that is in the corpus already; the model just was not shown
it. Retrieval puts the relevant pages in front of it and makes the answer checkable,
because every claim now comes with a page to verify against.

    python tools/ee_kb/rag_proxy.py                  # serve on 11435
    python tools/ee_kb/rag_proxy.py --port 8081 -k 6

Then set Endpoint=http://localhost:11435 under [Ollama] in ai_providers.ini.
"""
import argparse
import json
import os
import re
import sys
import threading
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import ee_kb  # noqa: E402

UPSTREAM = "http://localhost:11434"
TOP_K = 5
MIN_SCORE = 0.35          # below this the passage is noise; better to inject nothing
MAX_CHARS = 1100          # per passage, keeps the injected block bounded

# One connection per thread. ThreadingHTTPServer handles each request on its own thread,
# and a shared sqlite3 connection raises "SQLite objects created in a thread can only be
# used in that same thread" - which build_reference_block caught, so every answer came
# back ungrounded with no visible failure other than a log line.
_local = threading.local()


def db():
    conn = getattr(_local, "conn", None)
    if conn is None:
        conn = ee_kb.connect(os.path.join(HERE, "ee_kb.sqlite"))
        _local.conn = conn
    return conn


def extract_question(prompt):
    """Pull the user's actual question out of the dialog's assembled prompt.

    The dialogs append 'USER QUESTION:\\n<text>'. Retrieving on the whole prompt would
    match on the component dump instead of on what was asked.
    """
    m = re.search(r"USER QUESTION:\s*\n(.+?)(?:\n\s*\n|$)", prompt, re.S)
    if m and m.group(1).strip():
        return m.group(1).strip()

    # Fall back to the tail, which is where a question normally sits.
    return prompt[-600:]


def build_reference_block(question, k):
    try:
        hits = ee_kb.retrieve(db(), question, k)
    except Exception as exc:  # noqa: BLE001 - never break the user's query over retrieval
        print("  ! retrieval failed: %r" % (exc,))
        return "", []

    hits = [h for h in hits if h[0] >= MIN_SCORE]
    if not hits:
        return "", []

    lines = ["REFERENCE MATERIAL from the engineer's own library. Use it where relevant "
             "and cite the bracketed number. It is background, not a description of the "
             "schematic in front of you; if it conflicts with the schematic, the "
             "schematic wins.\n"]
    cites = []

    for i, (score, text, page, title, path, kind) in enumerate(hits, start=1):
        where = "%s%s" % (title, " p.%d" % page if page else "")
        lines.append("[%d] %s (%s)\n%s\n" % (i, where, kind, text[:MAX_CHARS]))
        cites.append("[%d] %s" % (i, where))

    return "\n".join(lines) + "\n---\n\n", cites


def wants_structured_output(prompt):
    """Is the caller asking for machine-readable output rather than prose?

    The BOM Optimizer, Design Review and Power Analysis dialogs end their prompt with
    "Return your response as JSON only" and then run the reply through a strict parser.
    Injecting reference passages into those requests is actively harmful: the extra
    context is irrelevant to a structured extraction, and it crowds the window enough
    that a reasoning model spends its whole budget thinking and returns nothing.
    """
    tail = prompt[-2000:].lower()
    return ("json only" in tail
            or "as json" in tail
            or "strict json" in tail
            or "no code fences" in tail)


def augment(prompt, k):
    """Return (prompt, citations). Logs exactly one line saying what it did."""
    if wants_structured_output(prompt):
        print("  skipped : caller asked for JSON - not injecting references", flush=True)
        return prompt, []

    question = extract_question(prompt)
    block, cites = build_reference_block(question, k)
    short = question.replace("\n", " ")[:66]

    if not block:
        print("  no hits : %s" % short, flush=True)
        return prompt, []

    print("  grounded: %-66s  %d source(s)" % (short, len(cites)), flush=True)

    # Put references ahead of the schematic context so the instructions, which the
    # dialogs place first, still lead.
    marker = "\n\n"
    idx = prompt.find(marker)
    if idx == -1:
        return block + prompt, cites

    return prompt[:idx + len(marker)] + block + prompt[idx + len(marker):], cites


def forward(path, payload, timeout):
    req = urllib.request.Request(
        UPSTREAM + path,
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST")
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    top_k = TOP_K

    def log_message(self, fmt, *a):
        pass                                     # too chatty; we print our own lines

    def _send(self, body, code=200, ctype="application/json"):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        try:
            with urllib.request.urlopen(UPSTREAM + self.path, timeout=30) as r:
                self._send(r.read(), r.status)
        except urllib.error.URLError as exc:
            self._send(json.dumps({"error": str(exc)}).encode(), 502)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(length)

        try:
            payload = json.loads(raw)
        except ValueError:
            self._send(b'{"error":"bad json"}', 400)
            return

        cites = []
        if self.path.startswith("/api/generate") and isinstance(payload.get("prompt"), str):
            payload["prompt"], cites = augment(payload["prompt"], self.top_k)

        sent_chars = len(payload["prompt"]) if isinstance(payload.get("prompt"), str) else 0
        has_image = bool(payload.get("images"))
        opts = payload.get("options") or {}

        try:
            body = forward(self.path, payload, timeout=900)
        except urllib.error.URLError as exc:
            self._send(json.dumps({"error": "upstream: %s" % exc}).encode(), 502)
            return

        # One accounting line per generation. Without it, a dialog that comes back empty
        # is indistinguishable from one that was never asked, and the interesting numbers
        # - how much was sent, how much of the budget went on reasoning, why generation
        # stopped - are only visible from inside Ollama's reply.
        if self.path.startswith("/api/generate"):
            try:
                obj = json.loads(body)
                answer = obj.get("response") or ""
                thinking = obj.get("thinking") or ""

                print("            sent %6d chars%s | ctx %-6s predict %-6s | "
                      "in %-5s out %-5s | think %5d ch  answer %5d ch | %s"
                      % (sent_chars,
                         " +img" if has_image else "     ",
                         opts.get("num_ctx", "?"), opts.get("num_predict", "?"),
                         obj.get("prompt_eval_count", "?"), obj.get("eval_count", "?"),
                         len(thinking), len(answer),
                         obj.get("done_reason", "?")),
                      flush=True)
            except ValueError:
                pass

        # Append the citation list so the engineer can check the answer - but never to an
        # empty reply. A reasoning model that exhausts its budget returns zero characters;
        # appending a footer turns that into a non-empty response, which hides the failure
        # from the caller and produces a baffling downstream error instead of "the model
        # returned nothing".
        if cites:
            try:
                obj = json.loads(body)
                answer = obj.get("response")
                if isinstance(answer, str) and answer.strip():
                    obj["response"] = answer + ("\n\n---\nSources consulted from your "
                                                "library:\n" + "\n".join(cites))
                    body = json.dumps(obj).encode("utf-8")
            except ValueError:
                pass                              # streaming or non-JSON: pass through

        self._send(body)


def main():
    global UPSTREAM

    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=11435)
    ap.add_argument("-k", type=int, default=TOP_K, help="passages to retrieve")
    ap.add_argument("--upstream", default=UPSTREAM)
    args = ap.parse_args()

    UPSTREAM = args.upstream.rstrip("/")
    Handler.top_k = args.k

    docs = db().execute("SELECT COUNT(*) FROM documents").fetchone()[0]
    chunks = db().execute("SELECT COUNT(*) FROM chunks").fetchone()[0]

    print("EE knowledge base : %d documents, %d chunks" % (docs, chunks))
    print("upstream ollama   : %s" % UPSTREAM)
    print("listening on      : http://localhost:%d" % args.port)
    print()
    print("Set this under [Ollama] in ai_providers.ini:")
    print("    Endpoint=http://localhost:%d" % args.port)
    print()

    ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
