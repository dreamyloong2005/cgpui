"""PE file section bytes and direct import names (not virtual sizes or transitive DLLs)."""
import json
from pathlib import Path
import re
from struct import unpack_from
import subprocess


def sections(data):
    if len(data) < 64 or data[:2] != b'MZ':
        raise ValueError('Not a PE executable')
    offset, = unpack_from('<I', data, 60)
    if offset < 64 or offset + 24 > len(data) or data[offset:offset+4] != b'PE\0\0':
        raise ValueError('Missing PE signature')
    count, = unpack_from('<H', data, offset + 6)
    optional_size, = unpack_from('<H', data, offset + 20)
    table = offset + 24 + optional_size
    if not count or table + count * 40 > len(data):
        raise ValueError('Invalid PE section table')
    result = []
    end = table + count * 40
    for i in range(count):
        name, virtual, _, raw, start = unpack_from('<8sIIII', data, table + 40 * i)
        if raw and (start < end or start + raw > len(data)):
            raise ValueError('Invalid PE section bounds')
        if raw:
            end = start + raw
        result.append(dict(name=name.rstrip(b'\0').decode('ascii'), file_bytes=raw,
                           virtual_bytes=virtual))
    return result


def inspect(binary, compiler):
    dumpbin = Path(compiler).with_name('dumpbin.exe')
    output = subprocess.check_output([dumpbin, '/nologo', '/dependents', binary], timeout=30)
    imports = sorted({m.decode('ascii').lower() for m in re.findall(
        rb'(?im)^\s*([\w.-]+\.dll)\s*$', output)})
    if not imports:
        raise ValueError('No direct PE imports found')
    parts = sections(binary.read_bytes())
    return dict(sections=parts, other_file_bytes=binary.stat().st_size -
                sum(part['file_bytes'] for part in parts), direct_imports=imports)


def devices():
    # These are the installed controllers. Only the probe identifies the active adapter.
    script = """
        $ErrorActionPreference = 'Stop'
        [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
        $video = Get-CimInstance Win32_VideoController |
            Select-Object Name,DriverVersion,CurrentRefreshRate
        $cpu = Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name
        $power = (powercfg /getactivescheme) -replace '^.*?([a-fA-F0-9-]{36}).*$', '$1'
        @{cpu_model=$cpu; video_controllers=@($video); power_scheme=$power} | ConvertTo-Json -Compress
    """
    try:
        return json.loads(subprocess.check_output(
            ['pwsh', '-NoProfile', '-NonInteractive', '-Command', script],
            stderr=subprocess.DEVNULL, timeout=20))
    except (OSError, ValueError, subprocess.SubprocessError):
        return dict(video_controllers=None, power_scheme=None, cpu_model=None)
