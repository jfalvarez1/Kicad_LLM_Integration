"""Local EE knowledge base: retrieval over datasheets, textbooks and your own notes.

Everything runs offline against Ollama. Nothing is uploaded, and no copyrighted text is
redistributed - the index lives beside your own copies of the source documents and stores
extracts only so the assistant can quote and cite them back to you.

Why retrieval and not a fine-tune: recalling an exact spec, pinout or curve is what
retrieval is good at and what fine-tuning is bad at - a fine-tuned model paraphrases
numbers from memory and states them with total confidence. Add a datasheet here and it is
searchable a minute later, with no training run and no drift in the base model.

    python tools/ee_kb/ee_kb.py build                  # index everything in sources.json
    python tools/ee_kb/ee_kb.py build --reindex        # ignore hashes, redo everything
    python tools/ee_kb/ee_kb.py search "ENOB layout"   # retrieve
    python tools/ee_kb/ee_kb.py ask "why does my ADC ...?"   # retrieve + answer locally
    python tools/ee_kb/ee_kb.py stats
"""
import argparse
import hashlib
import json
import os
import re
import sqlite3
import sys
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_DB = os.path.join(HERE, "ee_kb.sqlite")
DEFAULT_SOURCES = os.path.join(HERE, "sources.json")

OLLAMA = os.environ.get("OLLAMA_HOST", "http://localhost:11434").rstrip("/")
if not OLLAMA.startswith("http"):
    OLLAMA = "http://" + OLLAMA

EMBED_MODEL = os.environ.get("EE_KB_EMBED_MODEL", "qwen3-embedding:0.6b")

# 8b rather than 32b so the answer model and the embedding model both stay resident on a
# card that is also driving a desktop. Override with EE_KB_CHAT_MODEL when the VRAM is free.
CHAT_MODEL = os.environ.get("EE_KB_CHAT_MODEL", "qwen3-vl:8b")

CHUNK_CHARS = 1400
CHUNK_OVERLAP = 220
EMBED_BATCH = 16

TEXT_EXT = {".md", ".txt", ".rst", ".csv"}
HTML_EXT = {".html", ".htm"}
PDF_EXT = {".pdf"}


# --------------------------------------------------------------------- ollama
def ollama_post(path, payload, timeout=600):
    req = urllib.request.Request(
        OLLAMA + path,
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return json.loads(r.read().decode("utf-8"))
    except urllib.error.URLError as exc:
        raise SystemExit("cannot reach Ollama at %s (%s).\nIs `ollama serve` running?"
                         % (OLLAMA, exc))


def embed(texts, attempts=3):
    """Embed a list of strings, returning a list of float lists.

    Retries a couple of times: a long corpus run is otherwise at the mercy of one
    transient hiccup, such as Ollama evicting the model to make room for another.
    """
    last = None

    for attempt in range(attempts):
        try:
            out = ollama_post("/api/embed", {"model": EMBED_MODEL, "input": texts})
        except SystemExit as exc:
            last = exc
            if attempt + 1 < attempts:
                time.sleep(2 * (attempt + 1))
                continue
            raise

        if "embeddings" in out:
            return out["embeddings"]

        last = out
        if attempt + 1 < attempts:
            time.sleep(2 * (attempt + 1))

    raise RuntimeError("embedding failed after %d attempts: %s" % (attempts, last))


# ------------------------------------------------------------------ extraction
def extract_pdf(path):
    """Yield (page_number, text) for each page with usable text."""
    try:
        from pypdf import PdfReader
    except ImportError:
        raise SystemExit("pypdf is required for PDFs:  pip install pypdf")

    try:
        reader = PdfReader(path)
    except Exception as exc:  # noqa: BLE001 - a corrupt PDF must not kill the run
        print("    ! unreadable PDF (%s)" % exc)
        return

    for n, page in enumerate(reader.pages, start=1):
        try:
            text = page.extract_text() or ""
        except Exception:  # noqa: BLE001
            continue
        if text.strip():
            yield n, text


def extract_html(path):
    try:
        from bs4 import BeautifulSoup
    except ImportError:
        raise SystemExit("beautifulsoup4 is required for HTML:  pip install beautifulsoup4")

    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        soup = BeautifulSoup(fh.read(), "html.parser")

    for tag in soup(["script", "style", "nav", "footer"]):
        tag.decompose()

    yield None, soup.get_text("\n")


def extract_text(path):
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        yield None, fh.read()


def extract(path):
    ext = os.path.splitext(path)[1].lower()

    if ext in PDF_EXT:
        return extract_pdf(path)
    if ext in HTML_EXT:
        return extract_html(path)
    if ext in TEXT_EXT:
        return extract_text(path)

    return iter(())


# ------------------------------------------------------------------- chunking
def clean(text):
    text = text.replace("\x00", " ")
    text = re.sub(r"[ \t]+", " ", text)
    text = re.sub(r"\n{3,}", "\n\n", text)
    return text.strip()


def chunk(text):
    """Split on paragraph boundaries, packing up to CHUNK_CHARS with an overlap tail."""
    text = clean(text)
    if not text:
        return

    paragraphs = [p for p in re.split(r"\n\s*\n", text) if p.strip()]
    buf = ""

    for para in paragraphs:
        # A single oversized paragraph (dense datasheet tables) gets hard-split.
        while len(para) > CHUNK_CHARS:
            if buf:
                yield buf
                buf = ""
            yield para[:CHUNK_CHARS]
            para = para[CHUNK_CHARS - CHUNK_OVERLAP:]

        if len(buf) + len(para) + 2 <= CHUNK_CHARS:
            buf = (buf + "\n\n" + para) if buf else para
        else:
            if buf:
                yield buf
            buf = para

    if buf:
        yield buf


# -------------------------------------------------------------------- storage
SCHEMA = """
CREATE TABLE IF NOT EXISTS documents (
    id        INTEGER PRIMARY KEY,
    path      TEXT UNIQUE NOT NULL,
    title     TEXT,
    kind      TEXT,
    sha256    TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS chunks (
    id        INTEGER PRIMARY KEY,
    doc_id    INTEGER NOT NULL REFERENCES documents(id) ON DELETE CASCADE,
    ord       INTEGER NOT NULL,
    page      INTEGER,
    text      TEXT NOT NULL,
    embedding BLOB NOT NULL
);
CREATE INDEX IF NOT EXISTS chunks_doc ON chunks(doc_id);
"""


def connect(db_path):
    conn = sqlite3.connect(db_path)
    conn.executescript(SCHEMA)
    return conn


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for block in iter(lambda: fh.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def pack(vec):
    import numpy as np
    a = np.asarray(vec, dtype="float32")
    norm = np.linalg.norm(a)
    if norm > 0:
        a = a / norm            # store normalised so search is a plain dot product
    return a.tobytes()


# ---------------------------------------------------------------------- build
def iter_source_files(sources):
    for entry in sources:
        root = os.path.expandvars(os.path.expanduser(entry["path"]))
        kind = entry.get("kind", "reference")
        exts = {e.lower() for e in entry.get("extensions",
                                             [".pdf", ".md", ".txt", ".html", ".htm"])}
        excludes = [x.lower() for x in entry.get("exclude", [])]

        if not os.path.exists(root):
            print("  (skipping missing source: %s)" % root)
            continue

        if os.path.isfile(root):
            yield os.path.normpath(root), kind
            continue

        for dirpath, dirnames, filenames in os.walk(root):
            dirnames[:] = [d for d in dirnames
                           if not d.startswith(".")
                           and not any(x in os.path.join(dirpath, d).lower()
                                       for x in excludes)]
            for name in sorted(filenames):
                if os.path.splitext(name)[1].lower() not in exts:
                    continue
                full = os.path.join(dirpath, name)
                if any(x in full.lower() for x in excludes):
                    continue
                # Normalised so the stored path is a stable key: the configured root may
                # mix separators after expanduser, and the path is the identity used to
                # skip unchanged files on the next build.
                yield os.path.normpath(full), kind


def build(args):
    if not os.path.exists(args.sources):
        example = os.path.join(HERE, "sources.example.json")
        raise SystemExit(
            "no source list at %s\n"
            "Copy the template and point it at your own documents:\n"
            "    cp %s %s\n"
            "(sources.json is gitignored - this repository is public.)"
            % (args.sources, example, args.sources))

    with open(args.sources, encoding="utf-8") as fh:
        sources = json.load(fh)["sources"]

    conn = connect(args.db)
    total_chunks = 0
    indexed = skipped = 0
    failures = []

    for path, kind in iter_source_files(sources):
        try:
            digest = sha256(path)
        except OSError as exc:
            print("  ! %s (%s)" % (path, exc))
            continue

        row = conn.execute("SELECT id, sha256 FROM documents WHERE path = ?",
                           (path,)).fetchone()

        if row and row[1] == digest and not args.reindex:
            skipped += 1
            continue

        if row:
            conn.execute("DELETE FROM chunks WHERE doc_id = ?", (row[0],))
            conn.execute("DELETE FROM documents WHERE id = ?", (row[0],))

        print("  indexing %s" % os.path.basename(path), flush=True)

        # One unreadable document must not abandon the rest of the corpus: a run over
        # hundreds of PDFs will meet at least one that the parser chokes on. Failures are
        # recorded and reported at the end, and the file is retried on the next build
        # because no document row was written for it.
        try:
            pieces = []           # (page, text)
            for page, text in extract(path):
                for piece in chunk(text):
                    pieces.append((page, piece))

            if not pieces:
                print("    (no extractable text - scanned image PDF?)", flush=True)
                continue

            cur = conn.execute(
                "INSERT INTO documents (path, title, kind, sha256) VALUES (?, ?, ?, ?)",
                (path, os.path.splitext(os.path.basename(path))[0], kind, digest))
            doc_id = cur.lastrowid

            for start in range(0, len(pieces), EMBED_BATCH):
                batch = pieces[start:start + EMBED_BATCH]
                vectors = embed([t for _p, t in batch])

                conn.executemany(
                    "INSERT INTO chunks (doc_id, ord, page, text, embedding) "
                    "VALUES (?, ?, ?, ?, ?)",
                    [(doc_id, start + i, batch[i][0], batch[i][1], pack(vectors[i]))
                     for i in range(len(batch))])

            conn.commit()
            print("    %d chunks" % len(pieces), flush=True)
            total_chunks += len(pieces)
            indexed += 1

        except KeyboardInterrupt:
            conn.rollback()
            conn.close()
            print("\ninterrupted - progress so far is saved, re-run to continue")
            return 130
        except Exception as exc:  # noqa: BLE001
            conn.rollback()
            failures.append((path, repr(exc)))
            print("    ! failed: %s" % exc, flush=True)

    conn.close()
    print()
    print("indexed %d document(s), %d unchanged, %d new chunks"
          % (indexed, skipped, total_chunks))

    if failures:
        print()
        print("%d document(s) failed and will be retried on the next build:"
              % len(failures))
        for path, err in failures:
            print("  %s\n      %s" % (os.path.basename(path), err))

    return 0


# --------------------------------------------------------------------- search
def retrieve(conn, query, k):
    import numpy as np

    qvec = np.frombuffer(pack(embed([query])[0]), dtype="float32")

    rows = conn.execute(
        "SELECT c.text, c.page, d.title, d.path, d.kind, c.embedding "
        "FROM chunks c JOIN documents d ON d.id = c.doc_id").fetchall()

    if not rows:
        return []

    matrix = np.frombuffer(b"".join(r[5] for r in rows),
                           dtype="float32").reshape(len(rows), -1)
    scores = matrix @ qvec

    top = np.argsort(-scores)[:k]
    return [(float(scores[i]), rows[i][0], rows[i][1], rows[i][2], rows[i][3],
             rows[i][4]) for i in top]


def search(args):
    conn = connect(args.db)
    hits = retrieve(conn, args.query, args.k)
    conn.close()

    if not hits:
        print("nothing indexed yet - run `build` first")
        return 1

    for score, text, page, title, path, kind in hits:
        loc = " p.%d" % page if page else ""
        print("=" * 78)
        print("%.3f  %s%s  [%s]" % (score, title, loc, kind))
        print("       %s" % path)
        print("-" * 78)
        print(text[:900])
        print()
    return 0


def ask(args):
    conn = connect(args.db)
    hits = retrieve(conn, args.query, args.k)
    conn.close()

    if not hits:
        print("nothing indexed yet - run `build` first")
        return 1

    context = "\n\n".join(
        "[%d] %s%s\n%s" % (i + 1, h[3], (" p.%d" % h[2]) if h[2] else "", h[1])
        for i, h in enumerate(hits))

    prompt = (
        "You are an electronics engineering assistant. Answer using the sources below.\n"
        "Cite the bracketed source numbers inline. If the sources do not cover something, "
        "say so plainly rather than guessing.\n\n"
        "SOURCES:\n%s\n\nQUESTION: %s" % (context, args.query))

    out = ollama_post("/api/generate",
                      {"model": CHAT_MODEL, "prompt": prompt, "stream": False,
                       "options": {"num_ctx": 16384}})

    print(out.get("response", out))
    print()
    print("-" * 78)
    for i, h in enumerate(hits):
        print("[%d] %s%s" % (i + 1, h[3], (" p.%d" % h[2]) if h[2] else ""))
    return 0


def stats(args):
    conn = connect(args.db)
    docs = conn.execute("SELECT COUNT(*) FROM documents").fetchone()[0]
    chunks = conn.execute("SELECT COUNT(*) FROM chunks").fetchone()[0]

    print("database : %s" % args.db)
    print("documents: %d" % docs)
    print("chunks   : %d" % chunks)
    if os.path.exists(args.db):
        print("size     : %.1f MB" % (os.path.getsize(args.db) / 1e6))
    print()

    for kind, n in conn.execute(
            "SELECT kind, COUNT(*) FROM documents GROUP BY kind ORDER BY 2 DESC"):
        print("  %-14s %d document(s)" % (kind, n))
    conn.close()
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--db", default=DEFAULT_DB)
    sub = ap.add_subparsers(dest="cmd", required=True)

    b = sub.add_parser("build", help="index or re-index the configured sources")
    b.add_argument("--sources", default=DEFAULT_SOURCES)
    b.add_argument("--reindex", action="store_true", help="ignore hashes, redo everything")
    b.set_defaults(func=build)

    s = sub.add_parser("search", help="show the passages that match a query")
    s.add_argument("query")
    s.add_argument("-k", type=int, default=6)
    s.set_defaults(func=search)

    a = sub.add_parser("ask", help="retrieve, then answer with the local model")
    a.add_argument("query")
    a.add_argument("-k", type=int, default=8)
    a.set_defaults(func=ask)

    st = sub.add_parser("stats", help="what is in the index")
    st.set_defaults(func=stats)

    args = ap.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
