"""C8 package ownership at the Darwin link boundary, independent of dead stripping."""
from collections import Counter
from pathlib import Path
import re

ENTRIES = {
    'hello-window/hello_window': 'examples/hello_window/main.cpp',
    'component-lab/lab_empty': 'examples/component_lab/empty.cpp',
    'example-studio/lab_studio': 'examples/studio/main.cpp',
    'example-media/lab_media': 'examples/media/main.cpp',
}
COMMON = ('media', 'media-player', 'media-avi', 'media-mjpeg', 'media-coreaudio')
PLAYER = ('media-audiofile', 'media-coreaudio-devices')


def required(root, name):
    packages = ()
    if name == 'example-studio/lab_studio':
        packages = COMMON
    if name == 'example-media/lab_media':
        packages = COMMON + PLAYER
    expected = {}
    for package in packages:
        subdir = package.removeprefix('media').strip('-').replace('-', '_')
        folder = root / 'src/media' / subdir
        files = [p for p in folder.iterdir() if p.suffix in ('.cpp', '.mm')]
        if not files:
            raise ValueError(f'No sources for {package}')
        for path in files:
            expected[path.relative_to(root).as_posix()] = 'cgpui_' + package
    return expected


def ownership(root, name, inputs, objects):
    entry = ENTRIES[name]
    owner = 'cgpui_' + name.split('/')[0]
    expected = required(root, name)
    counts = Counter()
    seen = False
    for obj in inputs:
        source = objects[obj]['source']
        if obj == 'obj/mcpp_ios_init.o' and source is None:
            continue
        package = obj.split('/')[1]
        if package.startswith('cgpui_tests-') or source.startswith('tests/'):
            raise ValueError(f'{name}: unexpected test input {obj}')
        if source == entry:
            if seen or package != owner or Path(obj).stem != Path(entry).stem:
                raise ValueError(f'{name}: ambiguous or misplaced entry {obj}')
            seen = True
        elif source in ENTRIES.values():
            raise ValueError(f'{name}: entry from another consumer {obj}')
        if not (source.startswith('src/media/') or '/__ws/src/media/' in obj
                or package == 'cgpui_media' or package.startswith('cgpui_media-')):
            continue
        expected_owner = expected.pop(source, None)
        # Verify both directions: a correct package cannot hide extra sources,
        # nor can a media implementation be moved into a common package.
        tail = '/__ws/' + Path(source).with_suffix('.o').as_posix()
        if (package != expected_owner or not re.fullmatch(
                r'obj/' + re.escape(package) + '/[0-9a-f]+' + re.escape(tail), obj)):
            raise ValueError(f'{name}: unexpected media input {obj} from {source}')
        counts[package] += 1
    if not seen or expected:
        raise ValueError(f'{name}: missing entry or media sources {sorted(expected)}')
    return dict(counts)
