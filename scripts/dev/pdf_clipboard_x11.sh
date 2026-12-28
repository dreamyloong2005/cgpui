#!/usr/bin/env bash
# Unlike the general test display, this probe must never fall back to a
# desktop session: taking ownership of an X11 selection can affect the host.
set -euo pipefail
if [[ $# != 1 || ${1##*/} != lab_pdf_clipboard_probe || ! -f $1 || ! -x $1 ]]; then
  echo "usage: bash scripts/dev/pdf_clipboard_x11.sh /path/to/lab_pdf_clipboard_probe" >&2
  exit 2
fi

exec python3 -B - "$1" <<'PY'
from contextlib import ExitStack, contextmanager
import os
from pathlib import Path
import secrets
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile


def abort(message):
    raise SystemExit(f"pdf.clipboard: {message}")


@contextmanager
def child(command, env, **options):
    proc = subprocess.Popen(command, env=env, stdin=subprocess.DEVNULL, **options)
    try:
        yield proc
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


def authorize(path, number, cookie, env):
    path.touch(mode=0o600, exist_ok=False)
    subprocess.run(["xauth", "-q", "-f", str(path), "source", "-"],
                   input=f"add :{number} . {cookie}\n", text=True, env=env,
                   timeout=5, check=True)


def check_sockets(number, server):
    # XCB can try either endpoint. Under WSLg only the abstract socket
    # may exist, because /tmp/.X11-unix is a read-only mount.
    name = f"/tmp/.X11-unix/X{number}"
    found = False
    for endpoint in ("\0" + name, name):
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(3)
            try:
                sock.connect(endpoint)
            except (FileNotFoundError, ConnectionRefusedError):
                continue
            peer = sock.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED, 12)
            if struct.unpack("iII", peer)[0] != server.pid:
                abort("display socket does not belong to the private Xvfb")
            found = True
    if not found or server.poll() is not None:
        abort("private Xvfb unavailable")


if sys.platform != "linux":
    abort("requires Linux")
for sig in (signal.SIGTERM, signal.SIGHUP):
    signal.signal(sig, lambda signum, frame: abort(f"received signal {signum}"))

probe = Path(sys.argv[1]).resolve(strict=True)
env = os.environ.copy()
session = env.pop("DISPLAY", "").split(".", 1)[0]
for key in ("XAUTHORITY", "XAUTHLOCALHOSTNAME", "WAYLAND_DISPLAY", "WAYLAND_SOCKET",
            "CGPUI_PDF_PRIVATE_DISPLAY", "CGPUI_TEST_DISPLAY"):
    env.pop(key, None)

with tempfile.TemporaryDirectory(prefix="cgpui-pdf-x11.", dir="/tmp") as directory, ExitStack() as jobs:
    server_auth = Path(directory) / "server.auth"
    client_auth = Path(directory) / "Xauthority"
    cookie = secrets.token_hex(16)
    # Auto-allocation requires both UNIX sockets and keeps searching on
    # WSLg's read-only mount. Give Xvfb a fresh explicit number and let
    # -pn accept an abstract socket alone; -displayfd still signals readiness.
    number = 1000 + secrets.randbelow(20000)
    display = f":{number}"
    if display == session or Path(f"/tmp/.X{number}-lock").exists():
        abort("display already reserved; retry with a fresh server")
    authorize(server_auth, number, cookie, env)
    authorize(client_auth, number, cookie, env)
    server = jobs.enter_context(child(
        ["Xvfb", display, "-displayfd", "1", "-auth", str(server_auth), "-nolisten", "tcp",
         "-pn", "-screen", "0", "1280x900x24", "-noreset"], env, stdout=subprocess.PIPE))
    if not select.select([server.stdout], [], [], 15)[0]:
        abort("timed out waiting for Xvfb")
    if os.read(server.stdout.fileno(), 32) != f"{number}\n".encode():
        abort("private Xvfb did not confirm its display")
    check_sockets(number, server)
    env.update(DISPLAY=display, XAUTHORITY=str(client_auth), CGPUI_PDF_PRIVATE_DISPLAY=display,
               CGPUI_LINUX_BACKEND="x11", CGPUI_RENDERER="vulkan")
    with child([str(probe), "--private-x11"], env) as client:
        result = client.wait(timeout=90)
    if server.poll() is not None:
        abort("private Xvfb exited during probe")
    sys.exit(result if result >= 0 else 128 - result)
PY
