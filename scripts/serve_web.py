#!/usr/bin/env python3
"""Serves the browser build for local testing, cross-origin isolated as its threads need.

    python3 scripts/serve_web.py [--port 8765] [--record <file>] [<folder>]

The folder is out/build/wasm/src/Release by default. Every response carries Cross-Origin-Opener-Policy: same-origin
and Cross-Origin-Embedder-Policy: require-corp, without which the browser gives the page no SharedArrayBuffer and the
build's threads can't start. Only for a developer's own machine: it serves the folder to anyone who can reach the port.

--record writes the path of every file the page asks for, once each and in order: run the game to a point and the file
is the list of what it needed by then (src/web/content-preload.txt, the files the page fetches before the game starts,
is the list up to the login screen).
"""
import argparse
import functools
import http.server
import threading
import urllib.parse
from pathlib import Path

DEFAULT_FOLDER = Path(__file__).resolve().parent.parent / "out" / "build" / "wasm" / "src" / "Release"
DEFAULT_PORT = 8765


class IsolatedHandler(http.server.SimpleHTTPRequestHandler):
    record = None
    recorded = set()
    record_lock = threading.Lock()

    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".wasm": "application/wasm",
                      ".js": "text/javascript", ".wgsl": "text/plain"}

    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def do_GET(self):
        if self.record is not None:
            path = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path).lstrip("/")
            if path and (Path(self.directory) / path).is_file():
                with self.record_lock:
                    if path not in self.recorded:
                        self.recorded.add(path)
                        with open(self.record, "a", encoding="utf-8") as out:
                            out.write(path + "\n")
        super().do_GET()


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", nargs="?", type=Path, default=DEFAULT_FOLDER)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--record", type=Path, help="write the path of every file asked for to this file")
    options = parser.parse_args()
    if options.record is not None:
        options.record.write_text("", encoding="utf-8")
        IsolatedHandler.record = options.record
    handler = functools.partial(IsolatedHandler, directory=str(options.folder))
    with http.server.ThreadingHTTPServer((options.bind, options.port), handler) as server:
        print(f"Serving {options.folder} on http://{options.bind}:{options.port}/", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    main()
