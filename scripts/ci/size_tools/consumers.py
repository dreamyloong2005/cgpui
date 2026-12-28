"""Resolve only the named outputs of this mcpp invocation (Release by default)."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

CONSUMERS = ('lab_empty', 'lab_button', 'component_lab', 'hello_window', 'example_workbench')
PROBE = 'lab_progress_probe'


def select_artifacts(data, target, names=(*CONSUMERS, PROBE), *, profile='release'):
    config = data['configuration']
    if data['status'] != 'ok' or config['profile'] != profile:
        raise ValueError(f'Expected successful mcpp {profile} build')
    directory = Path(config['outputDir']).resolve()
    if not directory.is_relative_to(target.resolve()):
        raise ValueError('Build output is not in the workspace target directory')
    suffix = '.exe' if 'windows' in config['triple'] else ''
    selected = {}
    for name in names:
        matches = [item for item in data['artifacts'] if item['name'] == name]
        if len(matches) != 1 or matches[0]['kind'] != 'bin':
            raise ValueError(f'Expected one binary for {name}')
        path = Path(matches[0]['path']).resolve()
        if (not path.is_relative_to(directory) or path.name != name + suffix
                or not path.is_file() or path.stat().st_size == 0):
            raise ValueError(f'Unusable {profile} artifact: {path}')
        selected[name] = path
    return selected


def stage(binary, dest):
    """These baseline consumers have no sidecars. This is not an SDK/installer."""
    directory = dest / binary.stem
    directory.mkdir()
    data = binary.read_bytes()
    executable = directory / binary.name
    executable.write_bytes(data)
    executable.chmod(0o755)
    archive = dest / (binary.stem + '.zip')
    single_executable(archive, binary.name, data)
    return executable, dict(
        exe_bytes=len(data), exe_sha256=sha256(data).hexdigest(),
        staged_bytes=executable.stat().st_size, zip_bytes=archive.stat().st_size,
        zip_sha256=sha256(archive.read_bytes()).hexdigest())


def single_executable(archive, name, data):
    entry = ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    entry.create_system = 3
    entry.external_attr = 0o100755 << 16
    with ZipFile(archive, 'x') as package:
        package.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
