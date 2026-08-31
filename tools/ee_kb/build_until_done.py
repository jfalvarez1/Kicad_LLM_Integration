"""Run `ee_kb build` repeatedly until the index stops growing.

Why this exists: on this machine the indexer process is occasionally terminated
mid-document - exit code 1, empty stderr, no Python traceback, and no Windows crash
code, so it is an external kill rather than a fault in the tool. Peak memory was 75 MB,
Controlled Folder Access is off, Defender logged nothing, and every file that "failed"
indexes fine on the next pass, so no document is actually bad.

Because build() commits per document and skips unchanged files by hash, restarting is
free and each pass makes progress. This driver just keeps going until a pass adds
nothing, which turns an intermittent kill into a non-issue.

    python tools/ee_kb/build_until_done.py
    python tools/ee_kb/build_until_done.py --max-passes 40
"""
import argparse
import os
import sqlite3
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
DB = os.path.join(HERE, "ee_kb.sqlite")
SCRIPT = os.path.join(HERE, "ee_kb.py")


def counts():
    if not os.path.exists(DB):
        return 0, 0
    conn = sqlite3.connect(DB)
    try:
        docs = conn.execute("SELECT COUNT(*) FROM documents").fetchone()[0]
        chunks = conn.execute("SELECT COUNT(*) FROM chunks").fetchone()[0]
        return docs, chunks
    except sqlite3.Error:
        return 0, 0
    finally:
        conn.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--max-passes", type=int, default=60)
    ap.add_argument("--stall-limit", type=int, default=3,
                    help="consecutive passes with no new documents before stopping")
    args = ap.parse_args()

    env = dict(os.environ, PYTHONIOENCODING="utf-8")
    start = time.time()
    stalled = 0
    prev_docs, prev_chunks = counts()

    print("starting at %d documents / %d chunks" % (prev_docs, prev_chunks))
    print()

    for p in range(1, args.max_passes + 1):
        res = subprocess.run([sys.executable, "-u", SCRIPT, "build"],
                             cwd=REPO, env=env,
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        docs, chunks = counts()
        gained = docs - prev_docs

        print("pass %2d  exit=%-4s docs %4d (+%-3d)  chunks %6d (+%-4d)  %5.0fs"
              % (p, res.returncode, docs, gained, chunks, chunks - prev_chunks,
                 time.time() - start))

        if gained == 0:
            stalled += 1
            if stalled >= args.stall_limit:
                print()
                print("no new documents in %d consecutive passes - done."
                      % args.stall_limit)
                break
        else:
            stalled = 0

        prev_docs, prev_chunks = docs, chunks

    docs, chunks = counts()
    print()
    print("final: %d documents, %d chunks, %.0fs total"
          % (docs, chunks, time.time() - start))
    return 0


if __name__ == "__main__":
    sys.exit(main())
