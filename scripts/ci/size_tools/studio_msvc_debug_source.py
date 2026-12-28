"""Rebuild a pinned, trusted local four-profile snapshot with embedded CodeView records."""
from hashlib import sha256
import json
import tomllib

from .studio_msvc_files import read, write
from .studio_msvc_source import LINES, PROFILES, REQUIRED, check
from .studio_sources import selected


def inventory(trial, identity):
    raw = read(trial / 'inputs.json')
    if sha256(raw).hexdigest() != identity:
        raise ValueError('Expected the previously pinned Windows source inventory')
    original = json.loads(raw)
    files = original['files']
    if (not REQUIRED <= files.keys() or any(not selected(name, REQUIRED) for name in files)):
        raise ValueError('Unexpected trial source selection')
    check(trial, identity)
    manifest = read(trial / 'source/mcpp.toml')
    workspace = tomllib.loads(manifest.decode('utf8'))['workspace']
    profiles = workspace.get('profile', {})
    if (not set(PROFILES[1:]) <= profiles.keys() or LINES in profiles or 'release' in profiles
            or workspace['build']['cxx_runtime'] != 'self-contained'
            or workspace['toolchain']['windows'] != 'msvc@system'):
        raise ValueError('Expected the ordinary four-profile MSVC source copy')
    # Request only compiler debug records. The ordinary mcpp link remains
    # unchanged. A separate diagnostic link explicitly controls REF and ICF.
    generated = manifest + (f'\n[workspace.profile.{LINES}]\nopt = 2\ndebug = false\n'
                            'ndebug = true\ntrim_paths = true\n'
                            'dialect_cxxflags = ["/Z7"]\ncflags = ["/Z7"]\n').encode()
    tomllib.loads(generated.decode('utf8'))
    files['mcpp.toml'] = sha256(generated).hexdigest()
    encoded = json.dumps(dict(original, parent_inputs_sha256=identity), indent=2, sort_keys=True).encode()
    return files, generated, encoded


def prepare(trial, folder, identity):
    if (not trial.is_absolute() or trial.resolve(strict=True) != trial or folder.parent != trial.parent
            or folder.name in ('', '.', '..')):
        raise ValueError('Use a new sibling of the original trial')
    files, generated, encoded = inventory(trial, identity)
    folder.mkdir()
    for name, stamp in files.items():
        data = generated if name == 'mcpp.toml' else read(trial / 'source' / name)
        if sha256(data).hexdigest() != stamp:
            raise ValueError(f'Changed input before CodeView build: {name}')
        write(folder / 'source' / name, data)
    write(folder / 'inputs.json', encoded)
    return sha256(encoded).hexdigest()
