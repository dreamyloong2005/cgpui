"""Bind Windows link trials to the selected mcpp C and C++ translation units."""
from hashlib import sha256
import os
from pathlib import Path
from stat import S_ISREG

from .build import ROOT
from .studio_links import Link
from . import studio_msvc_commands as commands
from .svg_targets import MEMBER as SVG_WINDOWS

PROFILES = {
    'release': {'/O2'},
    'ship-size': {'/O1'},
    'ship-gw': {'/O2', '/Gw'},
    'ship-lto': {'/O2', '/GL'},
    'ship-lines': {'/O2', '/Z7'},
}
REQUIRED = {'/MT', '/DNDEBUG'}
COMMON = REQUIRED | {
    '/nologo', '/EHsc', '/utf-8', '/Gy', '-D__MCPP_TARGET_WINDOWS__=1', '-DMCPP_FEATURE_STATIC',
    '-DLUNASVG_BUILD', '-DPLUTOVG_BUILD', '-DLUNASVG_BUILD_STATIC', '-DPLUTOVG_BUILD_STATIC',
}
LOCAL = {
    'cgpui_component-lab': 'examples/component_lab',
    'cgpui_tests-studio': 'tests/studio',
    'cgpui_tests-svg-windows': SVG_WINDOWS,
    'vendor_lunasvg': 'third_party/lunasvg',
    'vendor_plutovg': 'third_party/plutovg',
}


def _file(path):
    info = path.stat()
    if not S_ISREG(info.st_mode) or not info.st_size or path.resolve(strict=True) != path:
        raise ValueError('Expected a nonempty regular MSVC input without redirects')


def _workspace(raw, root, *, include=False):
    # Package manifests use e.g. packages/core/../../src/core/... in the database.
    path = Path(os.path.abspath(raw))
    sdk = os.getenv('VULKAN_SDK') if include else None
    if not path.is_relative_to(root) and not (sdk and path == Path(sdk) / 'Include'):
        raise ValueError('Unexpected external MSVC source or include')
    if not Path(raw).is_absolute() or Path(raw).resolve(strict=True) != path:
        raise ValueError('Expected an absolute, unredirected MSVC source or include')
    return path


def _flags(args, target, language, includes, root, switches):
    if any(args.count(flag) != 1 for flag in REQUIRED | switches):
        raise ValueError('Expected one copy of each MSVC profile flag')
    allowed = COMMON | switches
    if language == 'c++':
        allowed.update({'/std:c++latest', '/Zc:__cplusplus'})
        if '/ifcSearchDir' in args:
            i = args.index('/ifcSearchDir')
            if args[i + 1:i + 2] != [str(target / 'ifc.cache')]:
                raise ValueError('Unexpected MSVC module search path')
            args = args[:i] + args[i + 2:]
    # Allow only the observed switches, not overrides, response files or a second output.
    for arg in args:
        if arg.startswith('-I'):
            if arg not in includes and not _workspace(arg[2:], root, include=True).is_dir():
                raise ValueError('Expected an MSVC include directory')
            includes.add(arg)
        elif arg not in allowed:
            raise ValueError('Unexpected MSVC compile option')


def _matches(source, name, root):
    # mcpp records a workspace (__ws) or member-relative path. Multiple
    # members have main.cpp, scene.cpp etc.; never compare just the suffix.
    relative = source.relative_to(root).with_suffix('.obj').as_posix()
    _, owner, _, leaf = name.split('/', 3)
    if leaf.startswith('__ws/'):
        return leaf == '__ws/' + relative
    member = LOCAL.get(owner)
    if owner.startswith('cgpui_example-'):
        member = 'examples/' + owner.removeprefix('cgpui_example-').replace('-', '_')
    return member is not None and relative == member + '/' + leaf


def _checked(target, edges, database, linker, root, switches):
    compiler = linker.with_name('cl.exe')
    if (not edges or not isinstance(database, list) or linker.name.lower() != 'link.exe'
            or not target.is_dir() or target.resolve(strict=True) != target or not target.is_relative_to(root)):
        raise ValueError('Expected an MSVC link trial in the workspace')
    _file(linker)
    _file(compiler)
    outputs, sources = commands.index(database)
    includes = set()
    for name in commands.selected(edges):
        obj = target / name
        rows = outputs.get(str(obj).casefold(), [])
        if len(rows) != 1:
            raise ValueError(f'Expected one mcpp compilation for {name}')
        row = rows[0]
        args = row['arguments']
        if Path(row['directory']) != target or Path(row['output']) != obj or Path(args[0]) != compiler:
            raise ValueError(f'MSVC toolchain or output mismatch for {name}')
        source = _workspace(row['file'], root)
        language = {'.cpp': 'c++', '.c': 'c'}.get(source.suffix)
        if not language or sources[str(source).casefold()] != 1 or not _matches(source, name, root):
            raise ValueError(f'Ambiguous or mismatched MSVC source for {name}')
        _flags(args[1:-4], target, language, includes, root, switches)
        _file(source)
        yield name, language, args


def _switches(profile):
    if not isinstance(profile, str) or profile not in PROFILES:
        raise ValueError('Unknown MSVC optimization profile')
    return PROFILES[profile]


def inspect_inputs(target: Path, edges: dict[str, Link], database: list, linker: Path, *,
                   source_root=None, profile='release') -> dict[str, dict]:
    """Return only relative object names and content facts, never raw invocation data."""
    root = ROOT if source_root is None else source_root
    result = {}
    try:
        for name, language, _ in _checked(target, edges, database, linker, root, _switches(profile)):
            obj = target / name
            _file(obj)
            data = obj.read_bytes()
            result[name] = dict(sha256=sha256(data).hexdigest(), bytes=len(data), language=language)
        return result
    except (OSError, RuntimeError) as error:
        raise ValueError('Missing or redirected MSVC trial input') from error


def common_commands(target, edges, database, linker, *, source_root, profile) -> str:
    """Preflight selected compile commands. Only inspect_inputs checks actual object bytes."""
    switches = _switches(profile)
    try:
        checked = _checked(target, edges, database, linker, source_root, switches)
        return commands.signature(checked, source_root, target, switches)
    except (OSError, RuntimeError) as error:
        raise ValueError('Missing or redirected MSVC trial input') from error


def all_commands(target, database, linker, *, source_root, profile) -> str:
    """Check the entire C/C++ database, including extra targets not in the selected link graph."""
    if not isinstance(database, list):
        raise ValueError('Expected an MSVC compile database')
    try:
        objects = [Path(row['output']).relative_to(target).as_posix() for row in database]
    except (TypeError, KeyError, ValueError) as error:
        raise ValueError('Unexpected MSVC output in compile database') from error
    return common_commands(target, {'all': Link(objects, [], {})}, database, linker,
                           source_root=source_root, profile=profile)
