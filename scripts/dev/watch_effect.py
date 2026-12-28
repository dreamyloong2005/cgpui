"""Launch a Progress inspector with one supervised, trusted Slang effect."""
import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import time

from compile_shaders import CompilationFailure
from effect_sources import SourceTracker, read_bounded, snapshot
from pack_effect import BACKENDS, build_snapshot


@dataclass
class Inputs:
    files: dict
    config: bytes
    error: str = ''


def inputs(source, live, read_sources=snapshot):
    try:
        config = (read_bounded(live, 16384) if live and live.exists()
                  else b'{"schema":1,"scene":"progress"}')
        return Inputs(read_sources(source), config)
    except (OSError, ValueError, RuntimeError) as exc:
        return Inputs({}, b'', str(exc))


def diagnostic(message):
    # Slang may prefix the command, source excerpt and include stack.
    clean = re.sub(r'\x1b\[[0-9;]*m', '', message)
    match = re.search(r'([^\\/\r\n:()]+\.slang)(?::|\()(\d+)(?:[,:](\d+))?\)?:[ \t]*([^\r\n]*)', clean)
    if match:
        file, line, column, detail = match.groups()
        excerpt = clean[match.end():].splitlines()
        if not column and len(excerpt) >= 3 and '^' in excerpt[2]:
            column = excerpt[2].index('^') + 1
        return int(line), int(column or 0), f'{file}: {detail}'
    return 0, 0, clean.strip().splitlines()[-1] if clean.strip() else 'Shader compilation failed'


def publish(path, revision, config, package, error=''):
    line, column, message = diagnostic(error) if error else (0, 0, '')
    note = message.encode('utf-8')[:4096]
    if error:
        config = package = b''
    header = struct.pack('<4sQIIIII', b'CGL1', revision, line, column,
                         len(config), len(package), len(note))
    temp = path.with_suffix('.pending')
    temp.write_bytes(header + config + package + note)
    # A Windows reader may still have the old inode open for the current poll.
    for attempt in range(20):
        try:
            os.replace(temp, path)
            return
        except PermissionError:
            if attempt == 19:
                raise
            time.sleep(.01)


class EffectWatch:
    def __init__(self, source, live, folder, *, target=None):
        if target is not None and target not in BACKENDS:
            raise ValueError('Unsupported effect target')
        self._target = target
        self.source = source.resolve()
        self._sources = SourceTracker()
        self.live = live
        self.path = folder / 'progress.cglive'
        self.pending = None
        self.deadline = self.revision = 0
        self.ready = False
        self.files = None
        self.package = None
        self.failed_compile_exit = None

    @property
    def target(self):
        return self._target

    def poll(self):
        current = inputs(self.source, self.live, self._sources.snapshot)
        if current != self.pending:
            self.failed_compile_exit = None
            self.pending = current
            self.deadline = time.monotonic() + .1
            self.ready = False
            self.revision += 1
            return
        if self.ready or time.monotonic() < self.deadline:
            return
        error = current.error
        failed_exit = None
        if not error and current.files != self.files:
            try:
                output = self.path.with_suffix('.cgeffect')
                if self.target is None:
                    build_snapshot(self.source.name, current.files, output)
                else:
                    build_snapshot(self.source.name, current.files, output, target=self.target)
                self.package = output.read_bytes()
                self.files = current.files
            except (SystemExit, OSError, ValueError, KeyError) as exc:
                error = str(exc) or 'Compiler error'
                if isinstance(exc, CompilationFailure):
                    failed_exit = exc.returncode
        # A save during compilation supersedes the entire batch, including its theme.
        if inputs(self.source, self.live, self._sources.snapshot) != current:
            self.pending = None
            return
        if error:
            print(f'{self.source} r{self.revision}: {error}', file=sys.stderr, flush=True)
        publish(self.path, self.revision, current.config, self.package, error)
        self.failed_compile_exit = failed_exit
        self.ready = True


def supervise(command, watch):
    env = os.environ.copy()
    if watch.target == 'metal':
        env.pop('CGPUI_RENDERER', None)  # Cocoa always selects Metal.
    elif watch.target:
        env['CGPUI_RENDERER'] = watch.target
    child = subprocess.Popen([*command, '--watch-effect', str(watch.path)], env=env)
    try:
        while child.poll() is None:
            watch.poll()
            time.sleep(.025)
        return child.returncode
    finally:
        if child.poll() is None:
            child.terminate()
            child.wait()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('source', type=Path)
    parser.add_argument('--live', type=Path, help='Optional progress.live.json')
    parser.add_argument('--inspector', type=Path, required=True, help='Built lab_inspector executable')
    parser.add_argument('--target', choices=BACKENDS, help='Single-backend v2 package; default: dual v1')
    args = parser.parse_args(argv)
    with TemporaryDirectory(prefix='cgpui-effect-') as folder:
        watch = EffectWatch(args.source, args.live, Path(folder), target=args.target)
        return supervise([args.inspector.resolve()], watch)


if __name__ == '__main__':
    sys.exit(main())
