#!/usr/bin/env python3
"""Life Dial feedback -> GitHub issue.

The page POSTs JSON to /api/feedback; this turns it into an issue on the repo,
labelled "feedback". The token stays here, never in the page. Stdlib only.

  GITHUB_TOKEN   fine-grained token: this repo only, Issues read/write
  GITHUB_REPO    owner/name (default evan-hoddinott/life-dial)
  FEEDBACK_PORT  listen port on 127.0.0.1 (default 8738)
  FEEDBACK_DRY_RUN=1  print the issue instead of creating it

  python3 feedback.py [--static DIR]   # --static also serves the site, for local testing
"""
import json
import os
import sys
import threading
import time
import urllib.request
from collections import defaultdict, deque
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

REPO = os.environ.get("GITHUB_REPO", "evan-hoddinott/life-dial")
TOKEN = os.environ.get("GITHUB_TOKEN", "")
PORT = int(os.environ.get("FEEDBACK_PORT", "8738"))
DRY_RUN = os.environ.get("FEEDBACK_DRY_RUN") == "1"
MAX_BODY = 16 * 1024
PER_IP_HOUR, PER_DAY = 5, 60

lock = threading.Lock()
recent = defaultdict(deque)  # ip -> send times in the last hour
day = deque()                # all send times in the last day


def allowed(ip):
    now = time.time()
    with lock:
        q = recent[ip]
        while q and now - q[0] > 3600:
            q.popleft()
        while day and now - day[0] > 86400:
            day.popleft()
        if len(q) >= PER_IP_HOUR or len(day) >= PER_DAY:
            return False
        q.append(now)
        day.append(now)
        return True


def clean(v, n):
    """Plain text, capped, with @mentions and #refs defused so nobody gets pinged or linked."""
    s = str(v or "").replace("\r", "")[:n]
    return s.replace("@", "@​").replace("#", "#​")


def issue(d):
    msg = clean(d.get("message"), 4000).strip()
    if not msg:
        raise ValueError("empty message")
    name = clean(d.get("name"), 60).strip() or "anonymous"
    first = msg.splitlines()[0]
    title = f"Feedback: {first[:70]}{'…' if len(first) > 70 else ''}"
    quoted = "\n".join("> " + line for line in msg.splitlines())
    rows = [
        ("From", name),
        ("Build", clean(d.get("build"), 40)),
        ("Screen", clean(d.get("screen"), 40)),
        ("Viewport", clean(d.get("viewport"), 40)),
        ("Installed", "yes" if d.get("standalone") else "no"),
        ("Browser", clean(d.get("ua"), 300)),
    ]
    table = "\n".join(f"| {k} | {v.replace('|', '/')} |" for k, v in rows)
    state = clean(d.get("state"), 2000)
    body = f"{quoted}\n\n| | |\n|---|---|\n{table}\n"
    if state:
        body += f"\n<details><summary>Dial state</summary>\n\n```\n{state.replace('```', '')}\n```\n</details>\n"
    body += "\n_Sent from the Life Dial website._"
    return {"title": title, "body": body, "labels": ["feedback"]}


def create(payload):
    if DRY_RUN:
        print(json.dumps(payload, indent=2), flush=True)
        return
    req = urllib.request.Request(
        f"https://api.github.com/repos/{REPO}/issues",
        data=json.dumps(payload).encode(),
        method="POST",
        headers={
            "Authorization": f"Bearer {TOKEN}",
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
            "User-Agent": "life-dial-feedback",
        },
    )
    with urllib.request.urlopen(req, timeout=15) as r:
        r.read()


class Handler(SimpleHTTPRequestHandler):
    static = False  # also serve the site (local testing)

    def reply(self, code, obj):
        data = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        if self.path.split("?")[0] != "/api/feedback":
            return self.reply(404, {"error": "not found"})
        n = int(self.headers.get("Content-Length") or 0)
        if n <= 0 or n > MAX_BODY:
            return self.reply(413, {"error": "too large"})
        ip = (self.headers.get("X-Forwarded-For") or self.client_address[0]).split(",")[0].strip()
        try:
            d = json.loads(self.rfile.read(n))
            payload = issue(d)
        except (ValueError, TypeError, AttributeError):
            return self.reply(400, {"error": "bad request"})
        if not allowed(ip):
            return self.reply(429, {"error": "slow down"})
        try:
            create(payload)
        except Exception as e:  # GitHub down, bad token, ...
            print(f"github error: {e}", file=sys.stderr, flush=True)
            return self.reply(502, {"error": "could not file it"})
        return self.reply(201, {"ok": True})

    def do_GET(self):
        if self.path.startswith("/api/"):
            return self.reply(200 if self.path == "/api/health" else 404, {"ok": self.path == "/api/health"})
        if not self.static:
            return self.reply(404, {"error": "not found"})
        return super().do_GET()

    def log_message(self, format, *args):
        if self.command == "POST":
            super().log_message(format, *args)


if __name__ == "__main__":
    static = sys.argv[sys.argv.index("--static") + 1] if "--static" in sys.argv else None
    if not TOKEN and not DRY_RUN:
        sys.exit("set GITHUB_TOKEN (or FEEDBACK_DRY_RUN=1)")
    Handler.static = bool(static)
    Handler.extensions_map = {**SimpleHTTPRequestHandler.extensions_map, ".wasm": "application/wasm",
                              ".webmanifest": "application/manifest+json"}
    handler = partial(Handler, directory=static) if static else Handler
    print(f"feedback on 127.0.0.1:{PORT} -> {REPO}{' (dry run)' if DRY_RUN else ''}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", PORT), handler).serve_forever()
