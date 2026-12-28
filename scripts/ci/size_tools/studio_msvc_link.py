"""Replay validated mcpp object edges, varying only explicit MSVC linker options."""
import ctypes
import gzip
from hashlib import sha256
from pathlib import Path
import subprocess
import time
from tempfile import TemporaryDirectory

from . import studio_msvc_symbols, windows
from .consumers import single_executable
from .studio_maps import check_default_symbol
from .studio_pe import verify_relink
from .studio_symbols import summarize

# /DEBUG changes the default REF and ICF settings. Specify both and
# disable incremental linking explicitly, even on the PDB trial.
FLAGS = {
    'release': (),
    'none': ('/INCREMENTAL:NO', '/OPT:NOREF,NOICF'),
    'ref': ('/INCREMENTAL:NO', '/OPT:REF,NOICF'),
    'icf': ('/INCREMENTAL:NO', '/OPT:NOREF,ICF'),
    'both': ('/INCREMENTAL:NO', '/OPT:REF,ICF'),
    'pdb': ('/INCREMENTAL:NO', '/DEBUG:FULL', '/OPT:REF,ICF', '/PDBALTPATH:%_PDB%'),
}
LTCG_PROGRESS = {b'Generating code\r\nFinished generating code\r\n',
                 *('正在生成代码\r\n已完成代码的生成\r\n'.encode(enc) for enc in ('cp936', 'utf-8'))}


def peaks(child):
    # The handle belongs to this Popen child only. Query kernel high-water
    # counters after exit, before releasing it; do not poll or attach.
    class Counters(ctypes.Structure):
        _fields_ = [('cb', ctypes.c_uint32), ('faults', ctypes.c_uint32),
                    ('peak_ws', ctypes.c_size_t), ('working_set', ctypes.c_size_t),
                    ('quotas', ctypes.c_size_t * 4), ('commit', ctypes.c_size_t),
                    ('peak_commit', ctypes.c_size_t)]
    stats = Counters()
    stats.cb = ctypes.sizeof(stats)
    query = ctypes.WinDLL('kernel32', use_last_error=True).K32GetProcessMemoryInfo
    query.argtypes = [ctypes.c_void_p, ctypes.POINTER(Counters), ctypes.c_uint32]
    query.restype = ctypes.c_int
    if not query(int(child._handle), ctypes.byref(stats), stats.cb):
        raise ctypes.WinError(ctypes.get_last_error())
    if not stats.peak_ws or not stats.peak_commit:
        raise ValueError('Missing link.exe high-water counters')
    return dict(peak_working_set_bytes=stats.peak_ws, peak_commit_bytes=stats.peak_commit)


def timed_link(args, target, log):
    with log.open('xb') as out:
        start = time.perf_counter_ns()
        with subprocess.Popen(args, cwd=target, stdout=out, stderr=subprocess.STDOUT) as child:
            try:
                code = child.wait(timeout=180)
            except subprocess.TimeoutExpired:
                child.kill()
                raise
            elapsed = time.perf_counter_ns() - start
            if code:
                raise ValueError(f'Link failed ({code}): {log}')
            stats = peaks(child)
    # /LTCG emits two progress lines even with /nologo. Never filter
    # individual lines: partial, repeated or additional diagnostics fail.
    if log.stat().st_size and ('/LTCG' not in args or log.read_bytes() not in LTCG_PROGRESS):
        raise ValueError(f'Unexpected linker diagnostics: {log}')
    return dict(stats, wall_ns=elapsed)


def replay_map(scratch, target, edge, linker, diag, name, options=(), *, ltcg=False):
    response = scratch / (name + '.rsp')
    response.write_text('\n'.join(edge.objects) + '\n', encoding='utf-8-sig')
    exe = scratch / (name + '.exe')
    args = [linker, '/nologo', f'/OUT:{exe}', '/MAP', *options, f'@{response}', *edge.libraries]
    if ltcg:
        args.append('/LTCG')
    stats = timed_link(args, target, diag / (name + '.log'))
    return exe.read_bytes(), exe.with_suffix('.map').read_bytes(), stats


def save_map(diag, name, mapping, edge, check, *, ltcg=False):
    summary = summarize(mapping, edge.objects, check_symbol=check, ltcg=ltcg)
    with (diag / (name + '.map.gz')).open('xb') as stream:
        stream.write(gzip.compress(mapping, compresslevel=1, mtime=0))
    return dict(map_sha256=sha256(mapping).hexdigest(), map_bytes=len(mapping), functions=summary)


def link(root, target, edge, linker, symbolizer, name, mode, original, *, line_source=None):
    dest = root / mode / (name + '.exe')
    symbols = root / 'symbols' / (name + '.pdb')
    diag = root / 'diagnostics' / mode
    with TemporaryDirectory(dir=root) as temporary:
        scratch = Path(temporary)
        options = [*FLAGS[mode]]
        if mode == 'pdb':
            options.append('/PDB:' + str(symbols))
        replay, mapping, stats = replay_map(scratch, target, edge, linker, diag, name, options)
        archive = scratch / (name + '.zip')
        single_executable(archive, dest.name, original if mode == 'release' else replay)
        compressed = archive.stat().st_size
    # Run the original, not a diagnostic relink, for the release control.
    image = original if mode == 'release' else replay
    normalized = verify_relink(image, replay)
    with dest.open('xb') as stream:
        stream.write(image)
    check = check_default_symbol(name) if mode not in ('none', 'icf') else None
    row = dict(exe_bytes=len(image), exe_sha256=sha256(image).hexdigest(), exe_zip_bytes=compressed,
               normalized_pe_sha256=normalized, link=stats, pe=windows.inspect(dest, linker),
               **save_map(diag, name, mapping, edge, check))
    if mode == 'pdb' and line_source is not None:
        from . import studio_msvc_bundle as bundle
        from .studio_msvc_lines import lookup
        packed = row['archives'] = bundle.pack(root, name, image, symbols.read_bytes())
        with bundle.restored(root, name, packed) as (exe, extracted, pdb):
            row['pdb'] = lookup(symbolizer, exe, extracted, mapping, pdb, line_source)
    elif mode == 'pdb':
        row['pdb'] = studio_msvc_symbols.lookup(symbolizer, dest, image, mapping, symbols)
    return row
