"""Read trusted S3/S4/S5 build receipts and verify exact stage selection offline."""
from hashlib import sha256
import json
from pathlib import Path
import re
from struct import unpack_from

from offscreen_packages import FORMATS, checked_program
from offscreen_reader import read_envelope
from shader_trial_metal import metal_options

MAX_RECEIPT = 64 * 1024
TARGETS = {'dx': 'dxil', 'vk': 'spirv'}
ENTRIES = {'cs': 'compute_main', 'vs': 'vertex_main', 'ps': 'fragment_main'}


def _unique(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f'duplicate JSON key {key!r}')
        result[key] = value
    return result


def _invalid_constant(token):
    raise ValueError(f'invalid JSON constant {token}')


def _text(value):
    return isinstance(value, str) and '\0' not in value and bool(value.strip().encode('utf-8'))


def _binary_options(flags, group):
    if not isinstance(flags, dict) or set(flags) != set(TARGETS.values()):
        raise ValueError('expected flags for dxil and spirv')
    for name, options in flags.items():
        if not isinstance(options, list) or not options or not all(map(_text, options)):
            raise ValueError(f'invalid {name} flags')
        groups = [flag for flag in options if flag.startswith('-DCGPUI_GROUP_SIZE')]
        if groups != ([f'-DCGPUI_GROUP_SIZE={group}'] if group else []):
            raise ValueError(f'{name} group size flags mismatch')


def _receipt(path, data, stages, group, version):
    with path.open('rb') as stream:
        raw = read_envelope(stream, MAX_RECEIPT)
    if len(raw) > MAX_RECEIPT:
        raise ValueError('build receipt exceeds 64 KiB')
    meta = json.loads(raw.decode('utf-8'), object_pairs_hook=_unique, parse_constant=_invalid_constant)
    metal = version == 2
    if (not isinstance(meta, dict) or type(meta.get('abi')) is not int or meta['abi'] != version
            or ('target_id' in meta) != metal or type(meta.get('parameter_bytes')) is not int
            or meta['parameter_bytes'] != (32 if group else 64)
            or meta.get('package_sha256') != sha256(data).hexdigest()):
        raise ValueError(f'invalid v{version} receipt ABI, parameter size or package hash')
    if ('group_size' in meta) != (group is not None) or (
            group is not None and (type(meta['group_size']) is not int or meta['group_size'] != group)):
        raise ValueError('receipt group_size mismatch')
    compiler, wrapper, flags = (meta.get(key) for key in ('compiler', 'wrapper_sha256', 'flags'))
    if not _text(compiler) or not isinstance(wrapper, str) or not re.fullmatch('[0-9a-fA-F]{64}', wrapper):
        raise ValueError('invalid compiler or wrapper_sha256')
    if metal:
        options = metal_options(meta, stages, group)
    else:
        _binary_options(flags, group)
        options = {slot: tuple(flags[TARGETS[slot[:2]]]) for slot in stages}
    records = meta.get('stages')
    if not isinstance(records, list) or len(records) != len(stages):
        raise ValueError('incomplete receipt stage table')
    first_tag = 2 * len(stages) + 1 if metal else 1
    for index, (slot, payload) in enumerate(stages.items()):
        record = records[index]
        backend, kind = slot.split('_')
        entry = f'compute_main_{group}' if slot == 'msl_cs' else ENTRIES[kind]
        expected = dict(tag=first_tag + index, target='metal' if metal else TARGETS[backend], entry=entry,
                        size=len(payload), sha256=sha256(payload).hexdigest())
        if record != expected or type(record['tag']) is not int or type(record['size']) is not int:
            raise ValueError(f'receipt stage mismatch: {slot}')
    return compiler, wrapper.lower(), options, sha256(raw).hexdigest()


def _program(path, magic, version):
    with path.open('rb') as stream:
        data, stages = checked_program(stream, path, magic)
    if unpack_from('<I', data, 4)[0] != version:
        raise ValueError(f'expected v{version} package: {path}')
    group = unpack_from('<I', data, 8)[0] if magic == b'CGCP' else None
    return data, stages, group


def read_input(path: Path, target: str, trimmed: Path | None) -> tuple[bytes, list[tuple[tuple, bytes]], str]:
    """Return package bytes, ordered (compatibility key, stage bytes), and original receipt SHA-256."""
    magic = FORMATS.get(path.suffix.lower())
    if magic not in (b'CGMP', b'CGCP', b'CGGM') or target not in ('dual', 'dx12', 'vulkan', 'metal'):
        raise ValueError(f'{path}: unsupported package or target')
    if target == 'metal' and trimmed is not None:
        raise ValueError('Metal packages cannot be trimmed')
    try:
        version = 2 if target == 'metal' else 1
        data, stages, group = _program(path, magic, version)
        receipt = path.with_name(path.name + '.json')
        compiler, wrapper, flags, digest = _receipt(receipt, data, stages, group, version)
        if target in ('dx12', 'vulkan'):
            if trimmed is None:
                raise ValueError('single-target input requires a trimmed directory')
            version = 2
            data, selected, actual_group = _program(trimmed / path.name, magic, version)
            prefix = 'dx_' if target == 'dx12' else 'vk_'
            if group != actual_group or selected != {k: v for k, v in stages.items() if k.startswith(prefix)}:
                raise ValueError(f'{target} trimmed stages or group size differ from v1')
            stages = selected
        result = []
        for slot, payload in stages.items():
            options = flags[slot]
            key = (magic, version, slot, compiler, options, wrapper, group)
            result.append((key, payload))
        return data, result, digest
    except (OSError, ValueError, RecursionError) as error:
        raise ValueError(f'{path}: {error}') from error
