"""Record comparable Linux host settings, not user paths, device serials or the launch environment."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re


def drivers(paths):
    if not paths:
        return None  # Loader discovery, not a pinned driver.
    records = []
    for name in paths.split(os.pathsep):
        path = Path(name)
        if (not path.is_absolute() or path.suffix != '.json' or not path.is_file()
                or path.stat().st_size > 1024 * 1024):
            raise ValueError('Use trusted absolute Vulkan ICD manifest paths')
        raw = path.read_bytes()
        icd = json.loads(raw)['ICD']
        library = Path(icd['library_path'])
        version = icd['api_version']
        if not re.fullmatch(r'[\w.+-]+\.so(?:\.\d+)*', library.name) or not re.fullmatch(r'\d+\.\d+\.\d+', version):
            raise ValueError('Expected a Linux Vulkan driver manifest')
        records.append(dict(manifest_sha256=sha256(raw).hexdigest(), library=library.name,
                            manifest_api_version=version))
    return records


def state(sysfs):
    """Unknown power/frequency settings stay null rather than implying a fixed plan."""
    sources = []
    for entry in sorted((sysfs / 'class/power_supply').glob('*/online')):
        value = entry.read_text().strip()
        if value not in ('0', '1'):
            raise ValueError('Invalid power source state')
        sources.append(int(value))
    cpus = sysfs / 'devices/system/cpu'
    modes = [entry.read_text().strip() for entry in sorted(cpus.glob('cpu[0-9]*/cpufreq/scaling_governor'))]
    return dict(online_power_sources=sources or None, scaling_governors=modes or None)


def snapshot():
    cpu = Path('/proc/cpuinfo').read_text('utf8')
    models = sorted(set(re.findall(r'^model name\s*:\s*(.+)$', cpu, re.M)))
    return dict(cpu=models or None, cpu_affinity=sorted(os.sched_getaffinity(0)),
                requested_logical_window=[1200, 690], requested_backend='vulkan',
                icds=drivers(os.getenv('VK_DRIVER_FILES')), file_cache='warm, not flushed',
                **state(Path('/sys')))


def unchanged(expected):
    if snapshot() != expected:
        raise ValueError('Changed CPU affinity, power configuration or Vulkan ICD during Studio benchmarks')
