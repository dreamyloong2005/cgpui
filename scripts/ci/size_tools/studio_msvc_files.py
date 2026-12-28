"""Local, non-overwriting evidence files for both Windows Studio experiments."""
from hashlib import file_digest, sha256
import json


def regular(path):
    if path.resolve(strict=True) != path or not path.is_file():
        raise ValueError(f'Expected an ordinary source or trial file: {path.name}')
    return path


def digest(path):
    with regular(path).open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def read(path):
    return regular(path).read_bytes()


def write(path, data):
    path.parent.mkdir(exist_ok=True, parents=True)
    with path.open('xb') as stream:
        stream.write(data)


def save(path, result):
    payload = (json.dumps(result, indent=2, allow_nan=False) + '\n').encode('utf-8')
    write(path, payload)
    return sha256(payload).hexdigest()
