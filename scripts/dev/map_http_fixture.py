#!/usr/bin/env python3
"""Run one map HTTP probe against synthetic XYZ tiles on IPv4 loopback only."""

import argparse
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import subprocess
from threading import Thread

from map_fixture import tile


CASES = ("ok", "redirect", "wrong", "short", "forbidden", "truncated",
         "overflow", "invalid", "missing", "last", "live", "live")
XYZ = "3/7/1.png"
PNG = tile(3, 7, 1)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    timeout = 5

    def log_message(self, *args):
        pass  # Never echo unexpected request targets or credentials.

    def parse_request(self):
        # Count every method, not just GETs that reach the tile handler.
        index = self.server.requests
        self.server.requests += 1
        if not super().parse_request():
            self.server.errors.append(f"request {index + 1}: malformed HTTP")
            return False
        expected = {"Host": self.server.authority, "User-Agent": "CGPUI-Maps/1", "Accept": "image/png"}
        forbidden = ("Authorization", "Proxy-Authorization", "Cookie", "Cookie2")
        errors = [key for key, value in expected.items() if self.headers.get_all(key, []) != [value]]
        errors.extend(key for key in forbidden if key in self.headers)
        if self.command != "GET":
            errors.append("method")
        # Use the original target: BaseHTTPRequestHandler normalizes leading slashes.
        if index >= len(CASES) or self.requestline.split()[1] != f"/{CASES[index]}/{XYZ}":
            errors.append("path/order (unexpected redirect, retry or missing request)")
        if errors:
            self.server.errors.append(f"request {index + 1}: unexpected " + ", ".join(errors))
            self.send_error(400)
            return False
        self.case = CASES[index]
        return True

    def do_GET(self):
        case = self.case
        # Same XYZ, a different blue channel after expiration.
        body = tile(4, 7, 1) if case == "live" and self.server.requests == len(CASES) else PNG
        if case == "overflow":
            body = PNG.ljust(1024 * 1024 + 1, b"\0")
        elif case == "invalid":
            body = b"not a PNG"
        cache = {"short": "public, max-age=1", "forbidden": "no-store"}
        self.send_response({"redirect": 302, "missing": 404}.get(case, 200))
        if case == "redirect":
            self.send_header("Location", f"/trap/{XYZ}")
        self.send_header("Content-Type", "application/octet-stream" if case == "wrong" else "image/png")
        self.send_header("Cache-Control", cache.get(case, "public, max-age=300"))
        self.send_header("Content-Length", str(len(body) + int(case == "truncated")))
        self.send_header("Connection", "close")  # EOF terminates the deliberately short response.
        self.end_headers()
        try:
            self.wfile.write(body)
        except ConnectionError:
            if case != "overflow":  # The client may reject the declared size before reading.
                raise


class Fixture(HTTPServer):
    allow_reuse_address = False

    def __init__(self):
        super().__init__(("127.0.0.1", 0), Handler)
        self.authority = f"127.0.0.1:{self.server_port}"
        self.requests = 0
        self.errors = []

    def handle_error(self, request, client_address):
        self.errors.append(f"request {self.requests}: server failed to handle request")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    probe = parser.parse_args().probe.resolve(strict=True)
    with Fixture() as server:
        if server.server_port < 1024:
            raise SystemExit("Expected an unprivileged ephemeral port")
        thread = Thread(target=server.serve_forever, kwargs={"poll_interval": 0.05})
        thread.start()
        try:
            result = subprocess.run([str(probe), f"http://{server.authority}/"], timeout=45)
        except subprocess.TimeoutExpired:
            raise SystemExit("Map HTTP probe timed out") from None
        finally:
            server.shutdown()
            thread.join()
    if server.requests != len(CASES):
        server.errors.append(f"expected {len(CASES)} requests, received {server.requests}")
    if result.returncode:
        server.errors.append(f"probe exited with code {result.returncode}")
    if server.errors:
        raise SystemExit("\n".join(server.errors))
    print(f"Offline map HTTP fixture: {server.requests} ordered GETs, no redirects followed or retries")


if __name__ == "__main__":
    main()
