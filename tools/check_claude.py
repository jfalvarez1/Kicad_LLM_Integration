"""Check whether the Claude provider is usable, and which models the key can reach.

A Claude Pro or Max subscription is not an API key. That subscription covers claude.ai
and Claude Code; this fork calls the Anthropic API directly, which is metered separately
and needs a key from console.anthropic.com with credits on it.

    python tools/check_claude.py              # read the key from ai_providers.ini
    python tools/check_claude.py --key-env ANTHROPIC_API_KEY
    python tools/check_claude.py --ask        # also send one real (billable) request

Asks the API which models the key can actually see, then reports which of the models the
fork offers in its dropdown are among them - so a stale or renamed model id shows up here
rather than as a confusing failure mid-analysis.

The key is never printed, logged or sent anywhere except api.anthropic.com.
"""
import argparse
import configparser
import json
import os
import sys
import urllib.error
import urllib.request

API = "https://api.anthropic.com/v1"
VERSION = "2023-06-01"

# Kept in step with CLAUDE_PROVIDER::GetAvailableModels() in
# integration/files/eeschema/ai/ai_provider_claude.cpp
OFFERED = [
    "claude-opus-5",
    "claude-sonnet-5",
    "claude-haiku-4-5",
    "claude-opus-4-8",
]

DEFAULT = "claude-opus-5"


def config_path():
    appdata = os.environ.get("APPDATA")
    if not appdata:
        return None
    return os.path.join(appdata, "kicad", "ai_providers.ini")


def key_from_config():
    path = config_path()
    if not path or not os.path.isfile(path):
        return "", "no ai_providers.ini at %s" % path

    parser = configparser.ConfigParser()
    parser.read(path)

    for section in parser.sections():
        if section.lower() != "claude":
            continue
        for name in ("ApiKey", "apikey", "API_KEY"):
            value = parser[section].get(name, "").strip()
            if value:
                return value, "ai_providers.ini [%s]" % section
        return "", "ai_providers.ini has a [%s] section but no key in it" % section

    return "", "ai_providers.ini has no [Claude] section"


def call(path, key, payload=None):
    headers = {
        "x-api-key": key,
        "anthropic-version": VERSION,
        "Content-Type": "application/json",
    }
    data = json.dumps(payload).encode("utf-8") if payload is not None else None
    req = urllib.request.Request(API + path, data=data, headers=headers,
                                 method="POST" if data else "GET")

    with urllib.request.urlopen(req, timeout=60) as r:
        return json.loads(r.read())


def explain(exc):
    """Turn an HTTP failure into something that says what to do about it."""
    if not isinstance(exc, urllib.error.HTTPError):
        return "could not reach api.anthropic.com: %s" % exc

    try:
        detail = json.loads(exc.read()).get("error", {}).get("message", "")
    except Exception:                       # noqa: BLE001 - the status still tells us enough
        detail = ""

    if exc.code == 401:
        return ("the key was rejected (401). A Pro or Max subscription does not work "
                "here - this needs an API key from console.anthropic.com. %s" % detail)
    if exc.code == 403:
        return "the key is valid but not permitted to do this (403). %s" % detail
    if exc.code == 400 and "credit" in detail.lower():
        return "the key works but the account has no credit (400). %s" % detail
    if exc.code == 429:
        return "rate limited (429) - the key works. %s" % detail

    return "HTTP %d. %s" % (exc.code, detail)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--key-env", metavar="VAR",
                    help="read the key from this environment variable instead")
    ap.add_argument("--ask", action="store_true",
                    help="also send one small real request (this costs money)")
    args = ap.parse_args()

    if args.key_env:
        key = os.environ.get(args.key_env, "").strip()
        source = "$%s" % args.key_env
        if not key:
            print("%s is not set" % source)
            return 1
    else:
        key, source = key_from_config()

    if not key:
        print("No Claude API key found: %s" % source)
        print()
        print("Get one at https://console.anthropic.com, then either paste it into")
        print("CONFIG in any AI dialog, or set it and re-run with --key-env.")
        print()
        print("Note: a Claude Pro or Max subscription is NOT an API key. It covers")
        print("claude.ai and Claude Code; the API is billed separately.")
        return 1

    print("key source : %s (%d chars, not shown)" % (source, len(key)))
    print("endpoint   : %s" % API)
    print()

    try:
        listing = call("/models?limit=100", key)
    except Exception as exc:                # noqa: BLE001 - report, do not traceback
        print("FAILED: %s" % explain(exc))
        return 1

    available = [m["id"] for m in listing.get("data", [])]
    print("the key can reach %d model(s)" % len(available))
    print()

    missing = []
    for model in OFFERED:
        exact = model in available
        # The API lists dated ids (claude-opus-5-20260115); the alias resolves to one.
        prefixed = [a for a in available if a.startswith(model)]
        mark = "ok  " if (exact or prefixed) else "MISS"
        if not (exact or prefixed):
            missing.append(model)
        note = "" if exact else ("-> %s" % prefixed[0] if prefixed else "not offered to this key")
        print("  %s %-20s %s" % (mark, model, note))

    print()

    if args.ask:
        print("sending one real request to %s ..." % DEFAULT)
        try:
            reply = call("/messages", key, {
                "model": DEFAULT,
                "max_tokens": 32,
                "messages": [{"role": "user",
                              "content": "Reply with the single word: working"}],
            })
            text = "".join(b.get("text", "") for b in reply.get("content", []))
            print("  reply : %r" % text.strip())
            print("  usage : %s" % reply.get("usage"))
        except Exception as exc:            # noqa: BLE001
            print("  FAILED: %s" % explain(exc))
            return 1
        print()

    if missing:
        print("%d model(s) in the fork's dropdown are not reachable with this key." % len(missing))
        print("Update CLAUDE_PROVIDER::GetAvailableModels() if a model id has changed.")
        return 1

    print("Claude is usable, and every model in the dropdown resolves.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
