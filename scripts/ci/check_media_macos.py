"""Report C8 macOS executable sizes and direct imports; not a link map or playback test."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

from size_tools.macos_imports import dependencies
from size_tools.media_http_policy import check_transport

OUTPUT = frozenset(('_AudioOutputUnitStart', '_AudioOutputUnitStop', '_AudioUnitInitialize',
                    '_AudioComponentInstanceDispose', '_AudioObjectGetPropertyData'))
PLAYER = frozenset(('_ExtAudioFileOpenURL', '_ExtAudioFileRead', '_ExtAudioFileSeek',
                    '_AudioObjectAddPropertyListenerBlock', '_AudioObjectRemovePropertyListenerBlock'))
CONSUMERS = {
    'hello-window/hello_window': frozenset(),
    'component-lab/lab_empty': frozenset(),
    'example-studio/lab_studio': OUTPUT,
    'example-media/lab_media': OUTPUT | PLAYER,
}
FRAMEWORKS = {'AudioToolbox', 'CoreAudio', 'AudioUnit'}
FAMILIES = ('_AudioObject', '_AudioComponent', '_AudioOutputUnit', '_AudioUnit', '_AudioFile', '_ExtAudioFile')


def framework(path):
    found = re.fullmatch(r'/System/Library/Frameworks/(\w+)\.framework/(?:Versions/[A-Z]/)?\1', path)
    return found[1] if found else None


def audit(name, path, data):
    libraries, imports = dependencies(path, data)
    check_transport(name, libraries, symbols=imports)
    # The common application already has Cocoa, CoreFoundation and Metal dependencies.
    audio = []
    for lib in libraries:
        if framework(lib) in FRAMEWORKS:
            audio.append(lib)
        elif any(f'{provider}.framework' in lib.split('/') or lib.rsplit('/', 1)[-1] == provider
                 for provider in FRAMEWORKS):
            raise ValueError(f'{name}: unexpected audio framework path {lib}')
    audio.sort()
    used = {symbol: lib for symbol, lib in imports.items() if symbol.startswith(FAMILIES)}
    required = CONSUMERS[name]
    if not required and (audio or used):
        raise ValueError(f'{name}: unexpected media dependency')
    if missing := required - used.keys():
        raise ValueError(f'{name}: missing direct imports {sorted(missing)}')
    for symbol, lib in used.items():
        standalone = symbol.startswith(('_AudioFile', '_ExtAudioFile', '_AudioObjectAddPropertyListener',
                                         '_AudioObjectRemovePropertyListener'))
        if standalone and name != 'example-media/lab_media':
            raise ValueError(f'{name}: unexpected standalone player import {symbol}')
        allowed = {'CoreAudio'} if symbol.startswith('_AudioObject') else {'AudioToolbox', 'AudioUnit'}
        if framework(lib) not in allowed:
            raise ValueError(f'{name}: unexpected provider of {symbol}: {lib}')
    return dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(), imports=used, audio_frameworks=audio)


def inventory(directory):
    root = directory.resolve(strict=True)
    seen, rows = set(), {}
    for name in CONSUMERS:
        path = root / name
        stat = path.stat()
        identity = stat.st_dev, stat.st_ino
        if not path.is_file() or path.resolve() != path or identity in seen or stat.st_size > 512 * 1024**2:
            raise ValueError(f'Expected distinct local executable: {path}')
        seen.add(identity)
        rows[name] = audit(name, path, path.read_bytes())
    return rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('bin', type=Path, help='one arm64 macOS mcpp Release bin directory')
    args = parser.parse_args(argv)
    try:
        programs = inventory(args.bin)
        print(json.dumps(dict(programs=programs, evidence='direct-imports-only'), sort_keys=True, indent=2))
        return 0
    except (OSError, ValueError) as error:
        print(f'Cannot verify C8 consumers: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
