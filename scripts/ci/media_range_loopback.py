"""Run one Range media test binary against a private IPv4 loopback fixture."""
import argparse
from dataclasses import dataclass
from http.server import BaseHTTPRequestHandler
import os
from pathlib import Path
from socketserver import TCPServer
import subprocess
import sys
from threading import Thread

ETAG = '"fixture-1"'


@dataclass
class Response:
    status: int
    headers: dict[str, str]
    body: bytes
    rejection: bool = False


class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    timeout = 5
    requests: tuple[tuple[str, int, int], ...]
    content_type: str

    def log_message(self, *args):
        pass  # Never echo caller-controlled headers, URLs or credentials.

    def parse_request(self):
        if not super().parse_request():
            self.server.failures.append('Malformed HTTP request')
            return False
        self.close_connection = True
        index = self.server.received
        self.server.received += 1
        if index >= len(self.requests) or not self.matches(*self.requests[index]):
            self.server.failures.append(f'Unexpected request or headers at position {index + 1}')
            self.send_error(400)
            return False
        return True

    def matches(self, path, first, last):
        required = {'Host': self.server.authority, 'Range': f'bytes={first}-{last}',
                    'If-Match': ETAG, 'Accept-Encoding': 'identity', 'Accept': self.content_type}
        forbidden = ('Authorization', 'Proxy-Authorization', 'Cookie', 'Cookie2', 'Transfer-Encoding')
        return (self.requestline == f'GET {path} HTTP/1.1'
                and all(self.headers.get_all(key) == [value] for key, value in required.items())
                and not any(key in self.headers for key in forbidden)
                and self.headers.get_all('Content-Length', ['0']) == ['0'])

    @classmethod
    def response(cls, index, data):
        _, first, last = cls.requests[index]
        if not 0 <= first <= last < len(data) or last - first >= 65536:
            raise ValueError('Invalid fixture range')
        body = data[first:last + 1]
        headers = {'ETag': ETAG, 'Content-Range': f'bytes {first}-{last}/{len(data)}',
                   'Content-Type': cls.content_type, 'Content-Length': str(len(body))}
        return Response(206, headers, body)

    def do_GET(self):
        response = self.response(self.server.received - 1, self.server.data)
        self.send_response(response.status)
        self.send_header('Connection', 'close')
        for key, value in response.headers.items():
            self.send_header(key, value)
        self.end_headers()
        try:
            self.wfile.write(response.body)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            # An invalid response may be rejected as soon as its headers arrive.
            if not response.rejection:
                raise


class Loopback(TCPServer):
    def __init__(self, handler, data):
        self.data = data
        self.received = 0
        self.failures = []
        super().__init__(('127.0.0.1', 0), handler)
        self.authority = '127.0.0.1:' + str(self.server_address[1])

    def handle_error(self, request, client_address):
        self.failures.append('Loopback handler failure')


def verify(server, result, requests, marker):
    if server.failures:
        raise ValueError(server.failures[0])
    if result.returncode:
        raise ValueError(f'Client exit {result.returncode} after {server.received} loopback requests')
    if server.received != len(requests):
        raise ValueError(f'Expected {len(requests)} loopback requests, got {server.received}')
    if result.stdout.splitlines().count(marker) != 1 or 'SKIP:' in result.stdout:
        raise ValueError('Missing, duplicate or skipped Range HTTP evidence')


def run(binary, handler, fixture, marker):
    if not binary.is_absolute() or not binary.is_file():
        raise ValueError('Expected an absolute path to the Range test binary')
    env = {key: value for key, value in os.environ.items() if not key.lower().endswith('_proxy')}
    env.update(NO_PROXY='127.0.0.1', no_proxy='127.0.0.1')
    with Loopback(handler, fixture()) as server:
        thread = Thread(target=server.serve_forever, args=(0.05,), daemon=True)
        thread.start()
        try:
            result = subprocess.run([binary, 'http://' + server.authority], env=env, check=False,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
        finally:
            server.shutdown()
            thread.join()
    verify(server, result, handler.requests, marker)
    print(marker)


def main(argv, description, handler, fixture, marker):
    parser = argparse.ArgumentParser(description=description, allow_abbrev=False)
    parser.add_argument('binary', type=Path)
    args = parser.parse_args(argv)
    try:
        run(args.binary, handler, fixture, marker)
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f'Cannot verify Range HTTP loopback: {error}', file=sys.stderr)
        return 2
