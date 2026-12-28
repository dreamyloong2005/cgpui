"""Replace the Dock example (not its libraries) with the two private probe objects."""
from hashlib import sha256
from pathlib import Path

from . import studio_msvc_bundle as bundle
from .studio_archive import unpack
from .studio_links import Link
from .studio_msvc_commands import normalized
from .studio_msvc_crash_build import build
from .studio_msvc_crash_frames import CALLS
from .studio_msvc_crash_graph import ARCHIVE, SOURCES
from .studio_msvc_crash_run import NAME
from .studio_msvc_files import digest, read
from .studio_msvc_link import FLAGS, replay_map
from .studio_msvc_symbols import public_addresses
from .studio_pdb import verify_pdb


def _objects(ctx, summary):
    root = ctx.folder / 'workspace'
    target = root / 'target/x86_64-windows-msvc' / summary['directory']
    actual = ctx.matched.lines
    if (summary['tools_sha256'] != actual['tools_sha256']
            or any(summary[k] != actual['build'][k] for k in ('mcpp', 'triple', 'jobs', 'cache', 'profile'))):
        raise ValueError('Unmatched probe toolchain or profile')
    files = {root / name: value for name, value in summary['files'].items()}
    files.update({root / 'commands.json': summary['commands_sha256'], target / ARCHIVE: summary['archive_sha256'],
                  target / '.ninja_log': summary['ninja_log_sha256'], target / 'build.ninja': summary['graph_sha256']})
    expected = ['obj/trial_probe/' + Path(src).with_suffix('.obj').name for src in SOURCES]
    if [normalized(key) for key in summary['objects']] != expected:
        raise ValueError('Expected the two ordered probe objects')
    objects = {target / key: row['sha256'] for key, row in summary['objects'].items()}
    if any(digest(path) != stamp for path, stamp in (files | objects).items()):
        raise ValueError('Changed probe build evidence')
    return tuple(objects)


def _edge(edge, objects):
    names = [normalized(key) for key in edge.objects]
    app = 'obj/cgpui_example-dock/'
    if (names[0] != app + 'main.obj' or names.count('obj/cgpui_dock/__ws/src/dock/paint.obj') != 1
            or any('"' in str(p) or '\n' in str(p) or '\r' in str(p) for p in objects)):
        raise ValueError('Unexpected probe or Dock link inputs')
    retained = [obj for obj, name in zip(edge.objects, names) if not name.startswith(app)]
    return Link([f'"{path}"' for path in objects] + retained, edge.libraries, {})


def prepare(ctx):
    root = ctx.folder
    root.mkdir()
    objects, summary = build(root / 'workspace', ctx.source, ctx.linker)
    if objects != _objects(ctx, summary):
        raise ValueError('Unexpected probe compilation outputs')
    edge = _edge(ctx.matched.edges['lab_dock'], objects)
    diag = root / 'diagnostics'
    diag.mkdir()
    pdb = root / 'symbols' / (NAME + '.pdb')
    pdb.parent.mkdir()
    options = [*FLAGS['pdb'], '/PDB:' + str(pdb)]
    image, mapping, stats = replay_map(diag, ctx.matched.directory, edge, ctx.linker, diag, NAME, options)
    symbols = read(pdb)
    identity = verify_pdb(image, symbols, pdb.name)
    entries = public_addresses(image, mapping, [key.encode() for key, _ in CALLS])
    packed = bundle.pack(root, NAME, image, symbols)
    exe = root / 'bin' / (NAME + '.exe')
    exe.parent.mkdir()
    unpack(root / 'archives' / NAME / 'runtime.zip', packed['runtime'], exe)
    facts = dict(build=summary, link=stats, public_rvas=entries, identity=identity, archives=packed,
                 library_objects=len(edge.objects) - len(objects), exe_sha256=sha256(image).hexdigest(),
                 pdb_sha256=sha256(symbols).hexdigest(), map_sha256=sha256(mapping).hexdigest(),
                 log_sha256=digest(diag / (NAME + '.log')), rsp_sha256=digest(diag / (NAME + '.rsp')))
    verify(ctx, facts)
    return facts, mapping


def verify(ctx, facts):
    _objects(ctx, facts['build'])
    bundle.verify(ctx.folder, NAME, facts['archives'], facts['exe_sha256'], facts['pdb_sha256'])
    files = {'bin': ('exe',), 'symbols': ('pdb',), 'diagnostics': ('exe', 'map', 'log', 'rsp')}
    for folder, extensions in files.items():
        if {p.name for p in (ctx.folder / folder).iterdir()} != {NAME + '.' + ext for ext in extensions}:
            raise ValueError('Unexpected probe artifacts: ' + folder)
        for ext in extensions:
            path = ctx.folder / folder / (NAME + '.' + ext)
            if digest(path) != facts[ext + '_sha256']:
                raise ValueError('Changed probe artifact: ' + path.name)
