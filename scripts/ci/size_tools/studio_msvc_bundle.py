"""Store private symbols separately and resolve only verified, extracted bytes."""
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory

from .studio_archive import archive, unpack
from .studio_msvc_files import digest, read
from .svg_targets import targets


def _directory(root, name):
    if name not in targets(True)[1] and name != 'studio_crash_probe':
        raise ValueError('Expected a known Windows trial program')
    return root / 'archives' / name


def pack(root, name, image, symbols):
    folder = _directory(root, name)
    folder.mkdir(parents=True)
    return dict(runtime=archive(folder / 'runtime.zip', name + '.exe', 0o755, image),
                symbols=archive(folder / 'symbols.zip', name + '.pdb', 0o644, symbols))


def verify(root, name, records, exe_sha, pdb_sha):
    folder = _directory(root, name)
    if (folder.resolve(strict=True) != folder or set(records) != {'runtime', 'symbols'}
            or {p.name for p in folder.iterdir()} != {'runtime.zip', 'symbols.zip'}):
        raise ValueError('Expected two separate Windows trial archives')
    for key, suffix, expected in [('runtime', '.exe', exe_sha), ('symbols', '.pdb', pdb_sha)]:
        item = records[key]
        path = folder / (key + '.zip')
        if (item['file'] != name + suffix or item['sha256'] != expected or item['zip_file'] != path.name
                or item['zip_bytes'] != path.stat().st_size or item['zip_sha256'] != digest(path)):
            raise ValueError('Unmatched ' + key + ' archive: ' + name)


@contextmanager
def restored(root, name, records):
    folder = _directory(root, name)
    with TemporaryDirectory(dir=root) as temporary:
        exe = Path(temporary) / 'runtime' / (name + '.exe')
        pdb = Path(temporary) / 'symbols' / (name + '.pdb')
        exe.parent.mkdir()
        pdb.parent.mkdir()
        image = unpack(folder / 'runtime.zip', records['runtime'], exe)
        unpack(folder / 'symbols.zip', records['symbols'], pdb)
        if read(exe) != image or digest(pdb) != records['symbols']['sha256']:
            raise ValueError('Changed restored Windows bytes')
        yield exe, image, pdb
