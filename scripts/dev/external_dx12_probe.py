"""Run the standalone S6 DX12 probe; no claim about Vulkan validation."""
import os
import subprocess
import sys

from external_image_events import publication_events, sample, verify
from external_queue_events import dx12_queue_events


def check_dx12(log, *, queue=False, recovery=False):
    if queue and recovery:
        raise ValueError('Expected one DX12 probe mode')
    if recovery:
        expected = (sample(5), r'external\.rejected reason=expired', sample(9), sample(5),
                    r'External image recovery mode=dx12-test-device-removal adapter=\S.* '
                    r'generation=1->2 expired=1 retired=3')
    else:
        body = dx12_queue_events() if queue else publication_events(vulkan=False)
        expected = (r'surface=win32 requested=dx12 actual=3 adapter=\S.* software=0 fallback=', *body)
    # No Vulkan loader trace to filter here. Treat unexpected diagnostics as failures.
    verify(log.splitlines(), expected)


def run_dx12(probe, *, queue, recovery):
    options = ['--queue'] if queue else ['--recovery'] if recovery else []
    try:
        result = subprocess.run([str(probe.resolve()), 'dx12', *options], timeout=60,
                                env=dict(os.environ, CGPUI_RENDERER='dx12'),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        print(result.stdout, end='')
        if result.returncode:
            raise ValueError(f'Probe exited with {result.returncode}')
        check_dx12(result.stdout, queue=queue, recovery=recovery)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'S6 external DX12 check failed: {error}', file=sys.stderr)
        return 1
    print('S6 external DX12 check: passed')
    return 0
