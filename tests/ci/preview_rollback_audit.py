"""Independent identity checks for the opt-in, same-build CG1 rollback experiment."""
import re

from preview_replay_probe import BACKENDS, require

# SHA-256 over the four newline-separated ASCII patches, including the duplicate.
# Pin this independently of the producer: the negative control changes only the assertion.
PATCH_DIGEST = 'd69d05d7ebb4441eae0a815c9ca3fde27aaa36301bdb98a7c70e6bc50471b73a'
RESOURCES = {6: 'fine-adjust-width128', 7: 'repeat-fine-adjust',
             8: 'reject-invalid-fill', 15: 'restore-defaults'}
COMMON = {'id', 'verb', 'window', 'status'}


def _digest(value):
    require(isinstance(value, str) and re.fullmatch('[a-f0-9]{64}', value))


def check_identity(data, expected_code):
    recipe, group = data['recipe'], data['group']
    system, backend = recipe['system'], recipe['backend']
    require(system in BACKENDS and backend in BACKENDS[system])
    require(re.fullmatch(r'[0-9]{8}T[0-9]{6}\.[0-9]{6}Z-session-' + system + '-' + backend, data['run_id']))
    require(type(recipe['expected_step']) is int and type(recipe['seed']) is int)
    require(recipe == dict(scene='progress-reload-rollback-v1', system=system, backend=backend,
                           expected_step=50 if expected_code else 5, resource_sha256=PATCH_DIGEST,
                           seed=0, theme='progress-gap20-reset', font_sha256=None, oracle='two-window-live-step-v1'))
    _digest(data['build']['sha256'])
    require(group.keys() == {'device', 'a', 'b'})
    device = group['device']
    require(device.keys() == {'adapter_sha256', 'software'} and type(device['software']) is bool)
    _digest(device['adapter_sha256'])
    for w in 'ab':
        dpi = group[w]['dpi']
        require(type(dpi) is float and 0 < dpi <= 16 and group[w] == dict(viewport=[400, 240], dpi=dpi))


def check_control(i, step, revision, frames):
    """Only an accepted reload or a window query carries two frame counters."""
    reload = i in RESOURCES
    require((step['verb'], step['window']) == (('reload', 'a') if reload else ('windows', None)))
    fields = COMMON | {'resource', 'revision'} if reload else COMMON
    if reload:
        require(type(step['revision']) is int and step['revision'] == revision)
        require(step['resource'] == RESOURCES[i])
    if i == 8:
        require(step.keys() == fields | {'diagnostic'})
        pos = step['diagnostic']
        require(pos == dict(line=1, column=116) and all(type(v) is int for v in pos.values()))
        return
    require(step.keys() == fields | {'frames'})
    new = step['frames']
    require(new.keys() == frames.keys() and all(type(v) is int for v in new.values()))
    require(all(frames[w] + int(i in (6, 15)) <= new[w] < 2**64 for w in 'ab'))
    frames.update(new)


def check_trio(good, failed, retry, digest):
    # Manual retries may change builds. These three runs must isolate the assertion.
    require(good['retry_of'] is failed['retry_of'] is None)
    require(good['group'] == failed['group'] == retry['group'])
    require(good['recipe'] | dict(expected_step=50) == failed['recipe'] == retry['recipe'])
    build = good['build']
    require(build == failed['build'] == retry['build'])
    require(build.keys() == {'mcpp', 'triple', 'sha256'} and isinstance(build['mcpp'], str) and build['mcpp'])
    system = good['recipe']['system']
    triple = {'win32': 'x86_64-pc-windows-msvc',
              'cocoa': r'(?:aarch64|arm64)-apple-(?:darwin|macos(?:\d+(?:\.\d+)*)?)'}
    require(re.fullmatch(triple.get(system, 'x86_64-pc-linux-gnu'), build['triple']))
    parent = retry['retry_of']
    require(parent == dict(run_id=failed['run_id'], outcome='failed', failure='step-mismatch',
                           report_sha256=digest, same_build=True) and parent['same_build'] is True)
