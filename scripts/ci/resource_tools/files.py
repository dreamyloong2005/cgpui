"""Portable archive paths and streaming measurements of named local inputs."""
import hashlib
import os
import re
import stat
import unicodedata


DEVICE = re.compile(r'CON|PRN|AUX|NUL|CONIN\$|CONOUT\$|(?:COM|LPT)[1-9¹²³]', re.IGNORECASE)


def validate_path(path):
    if not isinstance(path, str) or not path:
        raise ValueError('Expected a nonempty relative path')
    for part in path.split('/'):
        if (not part or part.endswith((' ', '.')) or not part.isprintable()
                or any(c in part for c in '<>:"\\|?*')
                or DEVICE.fullmatch(part.split('.')[0].rstrip(' '))):
            raise ValueError(f'Unsafe resource path: {path!r}')


def check_layout(paths):
    # A file sorts immediately before its descendants. Check even optional
    # paths that are absent today: installing them later must not collide.
    def key(path):
        return tuple(unicodedata.normalize('NFC', s.casefold()) for s in path.split('/'))
    previous = None
    for parts, path in sorted((key(path), path) for path in paths):
        if previous and parts[:len(previous[0])] == previous[0]:
            raise ValueError(f'Conflicting resource paths: {previous[1]!r}, {path!r}')
        previous = parts, path


def ordinary(path):
    info = path.lstat()
    if (stat.S_ISLNK(info.st_mode)
            or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
        raise ValueError(f'Link or reparse point not allowed: {path}')
    return info


def input_root(root):
    if not stat.S_ISDIR(ordinary(root).st_mode):
        raise ValueError(f'Expected a directory: {root}')
    return root.resolve(strict=True)


def snapshot(info):
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


def measure(root, source, *, reader=None):
    """Input components have already passed validate_path(). No glob or network fallback."""
    path = root
    parts = source.split('/')
    for i, part in enumerate(parts):
        path /= part
        try:
            info = ordinary(path)
        except FileNotFoundError:
            return None
        if i + 1 < len(parts) and not stat.S_ISDIR(info.st_mode):
            raise ValueError(f'Expected a directory: {path}')
    if not stat.S_ISREG(info.st_mode):
        raise ValueError(f'Expected a regular file: {source}')
    before = snapshot(info)
    with path.open('rb') as stream:
        if snapshot(os.fstat(stream.fileno())) != before:
            raise ValueError(f'Resource changed before hashing: {source}')
        digest = reader(stream) if reader else hashlib.file_digest(stream, 'sha256').hexdigest()
    if snapshot(ordinary(path)) != before:
        raise ValueError(f'Resource changed during hashing: {source}')
    return dict(size=info.st_size, sha256=digest)
