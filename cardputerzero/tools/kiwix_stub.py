#!/usr/bin/env python3
"""kiwix_stub.py -- a stand-in for library.kiwix.org, for the simulator.

Serves /catalog/v2/entries?category=<c> as Kiwix's OPDS feed does (the
entry XML is libkiwix's static/templates/catalog/v2/entry.xml), listing the
.zim files in a folder by their names' category (wiktionary_*, wikipedia_*)
with acquisition links to <file>.zim.meta4, and serves /zim/<file>.zim with
HTTP Range, as download.kiwix.org's mirrors do. A few entries for files it
does not have (as large as Kiwix's) show how a long list looks; asked for,
they answer 404.

  SPURIOUS_KIWIX_LIBRARY=http://127.0.0.1:8099 ./spurious
  python3 -I tools/kiwix_stub.py <folder of .zim> [--port 8099]
          [--rate BYTES_PER_S] [--drop-after BYTES]

--rate throttles a download so its progress can be watched; --drop-after
closes the first transfer after that many bytes, so resuming from the
.part can be seen.

SPDX-License-Identifier: MIT
"""
import argparse
import html
import os
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

# Entries with no file behind them, sized as Kiwix's are (2026).
EXTRA = [
    ("wiktionary_en_all_nopic_2026-10.zim", 8_200_000_000),
    ("wiktionary_en_all_maxi_2026-10.zim", 11_900_000_000),
    ("wiktionary_fr_all_nopic_2026-09.zim", 3_100_000_000),
    ("wiktionary_de_all_nopic_2026-09.zim", 1_400_000_000),
    ("wiktionary_es_all_nopic_2026-10.zim", 980_000_000),
    ("wikipedia_en_all_nopic_2026-09.zim", 51_000_000_000),
    ("wikipedia_en_all_maxi_2026-09.zim", 115_000_000_000),
    ("wikipedia_en_all_mini_2026-09.zim", 11_200_000_000),
    ("wikipedia_en_simple_all_nopic_2026-10.zim", 970_000_000),
]


def entry(name, size, base):
    parts = name[:-4].split("_")
    category, lang = parts[0], parts[1].split("-")[0]
    flavour = parts[-2] if len(parts) > 3 else ""
    title = category.capitalize()
    href = f"{base}/zim/{name}.meta4"
    return f"""  <entry>
    <id>urn:uuid:{abs(hash(name)):032x}</id>
    <title>{html.escape(title)}</title>
    <updated>2026-10-01T00:00:00Z</updated>
    <summary>{html.escape(name)}</summary>
    <language>{lang}</language>
    <name>{html.escape('_'.join(parts[:-1]))}</name>
    <flavour>{flavour}</flavour>
    <category>{category}</category>
    <tags>_category:{category}</tags>
    <articleCount>1</articleCount>
    <mediaCount>0</mediaCount>
    <author>
      <name>{title}</name>
    </author>
    <publisher>
      <name>Kiwix</name>
    </publisher>
    <dc:issued>2026-10-01T00:00:00Z</dc:issued>
    <link rel="http://opds-spec.org/acquisition/open-access" type="application/x-zim" href="{href}" length="{size}" />
  </entry>
"""


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("folder")
    ap.add_argument("--port", type=int, default=8099)
    ap.add_argument("--rate", type=int, default=0)
    ap.add_argument("--drop-after", type=int, default=0)
    a = ap.parse_args()
    folder = os.path.abspath(a.folder)
    dropped = threading.Event()

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            sys.stderr.write("stub: " + fmt % args + "\n")

        def do_GET(self):
            u = urlparse(self.path)
            base = f"http://{self.headers.get('Host', f'127.0.0.1:{a.port}')}"
            if u.path == "/catalog/v2/entries":
                cat = parse_qs(u.query).get("category", [""])[0]
                files = [(f, os.path.getsize(os.path.join(folder, f))) for f in sorted(os.listdir(folder))
                         if f.endswith(".zim")] + EXTRA
                body = ('<?xml version="1.0" encoding="UTF-8"?>\n'
                        '<feed xmlns="http://www.w3.org/2005/Atom" xmlns:dc="http://purl.org/dc/terms/"'
                        ' xmlns:opds="https://specs.opds.io/opds-1.2">\n'
                        + "".join(entry(f, s, base) for f, s in files if f.startswith(cat + "_"))
                        + "</feed>\n").encode()
                self.send_response(200)
                self.send_header("Content-Type", "application/atom+xml;profile=opds-catalog;kind=acquisition")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
                return
            if u.path.startswith("/zim/") and u.path.endswith(".zim"):
                path = os.path.join(folder, os.path.basename(u.path))
                if not os.path.isfile(path):
                    self.send_error(404)
                    return
                size = os.path.getsize(path)
                start = 0
                rng = self.headers.get("Range", "")
                if rng.startswith("bytes="):
                    start = int(rng[6:].split("-")[0] or 0)
                    if start >= size:
                        self.send_response(416)
                        self.send_header("Content-Range", f"bytes */{size}")
                        self.end_headers()
                        return
                    self.send_response(206)
                    self.send_header("Content-Range", f"bytes {start}-{size - 1}/{size}")
                else:
                    self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(size - start))
                self.end_headers()
                sent = 0
                with open(path, "rb") as f:
                    f.seek(start)
                    t0 = time.monotonic()
                    while True:
                        chunk = f.read(64 * 1024)
                        if not chunk:
                            break
                        if a.drop_after and not dropped.is_set() and start + sent + len(chunk) > a.drop_after:
                            dropped.set()
                            self.wfile.write(chunk[: max(0, a.drop_after - start - sent)])
                            self.wfile.flush()
                            self.connection.close()  # the network went, mid-file
                            return
                        try:
                            self.wfile.write(chunk)
                        except (BrokenPipeError, ConnectionResetError):
                            return
                        sent += len(chunk)
                        if a.rate:
                            ahead = sent / a.rate - (time.monotonic() - t0)
                            if ahead > 0:
                                time.sleep(ahead)
                return
            self.send_error(404)

    print(f"stub library at http://127.0.0.1:{a.port} for {folder}", file=sys.stderr)
    ThreadingHTTPServer(("127.0.0.1", a.port), Handler).serve_forever()


if __name__ == "__main__":
    main()
