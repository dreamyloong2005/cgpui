"""Shared synchronization-validation runner for native Vulkan probes."""
import os
from pathlib import Path
import re
import subprocess
import sys


def require_validation(log: str) -> None:
    # A warning that the loader could not find a layer is not activation.
    if not re.search(r'Inserted device layer "VK_LAYER_KHRONOS_validation"', log):
        raise ValueError('No active Khronos validation device layer in the loader trace')
    if re.search(r'Validation (?:Error|Warning)|VUID-|SYNC-HAZARD', log, re.I):
        raise ValueError('Vulkan diagnostics in probe output')


def run(label, probe: Path, arguments, check):
    env = dict(os.environ, CGPUI_RENDERER='vulkan', VK_LOADER_DEBUG='layer',
               VK_INSTANCE_LAYERS='VK_LAYER_KHRONOS_validation', VK_LAYER_VALIDATE_SYNC='1')
    # Obsolete layer settings take precedence over validate_sync.
    for key in ('VK_LAYER_ENABLES', 'VK_LAYER_DISABLES'):
        env.pop(key, None)
    command = [str(probe.resolve()), 'vulkan', *arguments]
    try:
        result = subprocess.run(command, env=env, timeout=60, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors='replace')
        print(result.stdout, end='')
        if result.returncode:
            raise ValueError(f'Probe exited with {result.returncode}')
        check(result.stdout)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'{label} validation failed: {error}', file=sys.stderr)
        return 1
    print(f'{label} Vulkan validation: passed')
    return 0
