"""Snapshot one trusted effect and its bounded, relative Slang includes."""
from io import BytesIO
from pathlib import Path
import re

INCLUDE = re.compile(rb'^[ \t]*#[ \t]*include[ \t]+"((?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.slang)"[ \t]*\r?$', re.M)
FORBIDDEN = re.compile(rb'#|\b(?:import|__include|module|push_constants)\b|\\\r?\n')


def read_bounded(path, limit):
    if limit < 0:
        raise ValueError('Negative input budget')
    if not path.is_file():
        raise ValueError(f'{path}: expected a regular file')
    data = BytesIO()
    size = 4096
    with path.open('rb') as stream:
        while True:
            requested = min(size, limit + 1 - data.tell())
            block = stream.read(requested)
            if not isinstance(block, bytes) or len(block) > requested:
                raise ValueError(f'{path}: invalid binary read')
            if not block:
                return data.getvalue()
            data.write(block)
            if data.tell() > limit:
                raise ValueError(f'{path}: exceeds input budget')
            if len(block) == size:
                size = 64 * 1024


def _includes(relative, data):
    code = re.sub(rb'//[^\r\n]*|/\*.*?\*/', b' ', data, flags=re.S)
    if FORBIDDEN.search(INCLUDE.sub(b'', code)):
        raise ValueError(f'{relative}: only local quoted .slang includes are allowed; no extra bindings')
    for match in INCLUDE.finditer(code):
        yield match[1].decode('ascii')


class _Snapshot:
    def __init__(self, root, previous):
        self.root = root
        self.previous = previous
        self.entries = {}
        self.visiting = set()
        self.remaining = 512 * 1024

    def visit(self, relative):
        path = (self.root / relative).resolve()
        if not path.is_relative_to(self.root) or path in self.visiting or len(self.visiting) >= 16:
            raise ValueError(f'{relative}: outside effect directory, cyclic or nested too deeply')
        if relative in self.entries:
            return
        if len(self.entries) >= 32:
            raise ValueError('At most 32 Slang source files')
        data = read_bounded(path, self.remaining)
        self.remaining -= len(data)
        self.visiting.add(path)
        old = self.previous.get(relative)
        if old and old[0] == data:
            self.entries[relative] = old
            for child in old[1]:
                self.visit(relative.parent / child)
        else:
            # Collect edges as we descend so an invalid graph cannot build an
            # unbounded list of includes before the file-count check.
            children = {}
            self.entries[relative] = data, children
            for child in _includes(relative, data):
                if child not in children:
                    self.visit(relative.parent / child)
                    children[child] = None
        self.visiting.remove(path)


class SourceTracker:
    """Reuse parsed edges from one complete snapshot, never filesystem metadata."""
    def __init__(self):
        self._previous = {}

    def snapshot(self, source):
        source = source.resolve()
        if source.suffix != '.slang':
            raise ValueError('Expected .slang source')
        scan = _Snapshot(source.parent, self._previous)
        scan.visit(Path(source.name))
        self._previous = scan.entries
        return {path: data for path, (data, _) in scan.entries.items()}


def snapshot(source):
    """One-shot packers do not retain sources across builds."""
    return SourceTracker().snapshot(source)
