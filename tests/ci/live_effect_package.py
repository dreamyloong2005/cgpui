"""H2: match a successful CGL1 publication to its S1 program and source snapshot."""
from hashlib import sha256
import json
from pathlib import Path
import re
from struct import Struct, unpack, unpack_from
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'scripts/ci'), str(ROOT / 'scripts/dev')]
from effect_sources import read_bounded
import effect_metal
from offscreen_packages import checked_program
from pack_effect import BACKENDS, TARGETS, WRAPPER
import shader_capabilities as capabilities
from watch_effect import inputs

LIVE = Struct('<4sQIIIII')


def _digest(data):
    return sha256(data).hexdigest()


def _unique(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError('Duplicate effect receipt field')
    return result


def _published(path, config, program):
    live = read_bounded(path, LIVE.size + len(config) + len(program))
    if len(live) < LIVE.size:
        raise ValueError('Incomplete live header')
    revision = LIVE.unpack_from(live)[1]
    header = LIVE.pack(b'CGL1', revision, 0, 0, len(config), len(program), 0)
    if not revision or live != header + config + program:
        raise ValueError('Live publication differs from current config or program')
    return revision


# Slang reflection JSON is temporary. Check the actual optimized bindings
# left by the rectangle wrapper, not general shader validity or GPU execution.
def _dxil(stage, data):
    capabilities.check_dxil('S1', stage, data)
    chunks = list(capabilities.chunks(stage, data))
    code = [body for tag, body in chunks if tag == b'DXIL']
    model = 0x10060 if stage == 'vertex' else 0x60  # Slang's sm_6_0 program header
    if len(code) != 1 or len(code[0]) < 24 or unpack_from('<I', code[0])[0] != model or code[0][8:12] != b'DXIL':
        raise ValueError('Unexpected S1 DXIL program')
    tables = [body for tag, body in chunks if tag == b'PSV0']
    if len(tables) != 1 or len(tables[0]) < 56:
        raise ValueError('Missing S1 DXIL PSV0 table')
    table = tables[0]
    size, = unpack_from('<I', table)
    vertex = int(stage == 'vertex')
    if (size < 48 or size % 4 or size + 8 > len(table) or table[28] != vertex
            or unpack_from('<I', table, size + 4)[0] != vertex):
        raise ValueError('Unexpected S1 DXIL stage or resource count')
    if vertex:
        stride = unpack_from('<I', table, size + 8)[0] if size + 12 <= len(table) else 0
        if (stride < 20 or stride % 4 or size + 12 + stride > len(table)
                or unpack_from('<5I', table, size + 12) != (2, 0, 0, 0, 13)):
            raise ValueError('Expected a single S1 DXIL vertex constant buffer at b0')


def _spirv(stage, data):
    words = unpack(f'<{len(data) // 4}I', data)
    capabilities.check_spirv('S1', stage, words)
    entries, push = [], 0
    for op, args in capabilities.instructions(stage, words):
        if op == 15:  # OpEntryPoint
            entries.append(args)
        elif op == 59:  # OpVariable: no descriptors, only one vertex PushConstant.
            if len(args) < 3 or args[2] in (0, 2, 12):
                raise ValueError('Unexpected S1 SPIR-V storage')
            push += int(args[2] == 9)
        elif op == 71 and len(args) >= 2 and args[1] in (33, 34):
            raise ValueError('Unexpected S1 SPIR-V binding')
    if (len(entries) != 1 or entries[0][2:4] != (0x6e69616d, 0)
            or entries[0][0] != (0 if stage == 'vertex' else 4) or push != int(stage == 'vertex')):
        raise ValueError('Unexpected S1 SPIR-V stage or push constants')


def package_evidence(folder: Path, requested_target: str, *, expected_config=None) -> dict:
    """Return only digests and identifiers. The caller compares revision with the watcher."""
    if requested_target == 'dual':
        flags, ident = TARGETS, None
    elif requested_target in BACKENDS:
        target, ident = BACKENDS[requested_target]
        flags = {target: effect_metal.FLAGS if target == 'metal' else TARGETS[target]}
    else:
        raise ValueError('Unknown effect target')
    path = folder / 'progress.cgeffect'
    with path.open('rb') as stream:
        data, stages = checked_program(stream, path, b'CGEF')
    version, = unpack_from('<I', data, 4)
    if version != (2 if ident else 1) or (ident and unpack_from('<I', data, 8)[0] != ident):
        raise ValueError('CGEF does not match the requested target')

    source = folder / 'progress.slang'
    current = inputs(source, folder / 'progress.live.json')
    dependencies = {k.as_posix(): _digest(v) for k, v in current.files.items()}
    if current.error or not {'progress.slang', 'color.slang'} <= dependencies.keys():
        raise ValueError('Missing live effect source or watched color include')
    if expected_config is not None and current.config != expected_config:
        raise ValueError('Unexpected H2 live config')
    revision = _published(folder / 'progress.cglive', current.config, data)
    wrapper = WRAPPER
    if requested_target == 'metal':
        effect_metal.check_sources(current.files)
        wrapper = effect_metal.WRAPPER
    raw = read_bounded(path.with_suffix('.cgeffect.json'), 64 * 1024)
    try:
        meta = json.loads(raw.decode('utf-8'), object_pairs_hook=_unique)
    except RecursionError as error:
        raise ValueError('Nested effect receipt') from error
    compiler = meta.get('compiler') if isinstance(meta, dict) else None
    if (not isinstance(compiler, str) or not 1 <= len(compiler) <= 256 or not compiler.isprintable()
            or compiler.strip() != compiler or not re.search(r'[0-9]+\.[0-9]+', compiler)):
        raise ValueError('Missing Slang version in effect receipt')

    expected = dict(abi=version, compiler=compiler, parameter_bytes=128, flags=flags, source=source.name,
                    dependencies=dependencies, source_sha256=dependencies[source.name], stages=[],
                    wrapper_sha256=_digest(wrapper.read_bytes()), package_sha256=_digest(data))
    if ident:
        expected['target_id'] = ident
    hashes = {}
    for tag, (slot, payload) in enumerate(stages.items(), 2 * (ident or 1) - 1):
        backend, kind = slot.split('_')
        target = {'dx': 'dxil', 'vk': 'spirv', 'msl': 'metal'}[backend]
        stage = 'vertex' if kind == 'vs' else 'fragment'
        if target == 'metal':
            effect_metal.source_bytes(payload, stage)
        else:
            (_dxil if target == 'dxil' else _spirv)(stage, payload)
        hashes[slot] = _digest(payload)
        expected['stages'].append(dict(tag=tag, target=target, entry=stage + '_main',
                                       size=len(payload), sha256=hashes[slot]))
    # Compare JSON types as well: true and 1.0 are not the integer 1.
    if meta != expected or json.dumps(meta, sort_keys=True) != json.dumps(expected, sort_keys=True):
        raise ValueError('Stale or mismatched effect receipt')
    return dict(version=version, target=requested_target, revision=revision, compiler=compiler,
                package_sha256=expected['package_sha256'], receipt_sha256=_digest(raw), stages=hashes,
                dependencies=dependencies, wrapper_sha256=expected['wrapper_sha256'])
