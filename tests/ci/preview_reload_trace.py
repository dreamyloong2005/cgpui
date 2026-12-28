"""Join CG1 round trips to native frames without comparing cross-process clocks."""
from dataclasses import dataclass
import re

from preview_jit_steps import timing

STAGES = ('pacing_wait', 'resource_preparation', 'image_acquisition',
          'command_recording', 'queue_submission', 'presentation')
TAIL_NS = 400_000_000


@dataclass(frozen=True)
class Request:
    number: int
    verb: str
    window: str
    elapsed: int


def _frame(values, host):
    count, callback, total, *stages = values
    if not count:
        if any(values):
            raise ValueError('Nonempty frame timings without a frame')
        return None
    if not 0 < total <= callback <= host or sum(stages) != total:
        raise ValueError('Missing or inconsistent successful frame timings')
    return dict(count=count, first_callback_ns=callback, total_ns=total,
                stages_ns=dict(zip(STAGES, stages, strict=True)))


def join(text, requests, *, native_submit=False, thread_cpu=False, single=False):
    if thread_cpu and not native_submit:
        raise ValueError('Thread CPU requires native submit instrumentation')
    lines = text.splitlines()
    if not requests or len(lines) != len(requests) or len(lines) > 4096:
        raise ValueError('Missing or truncated reload trace')
    samples = []
    width = 3 if thread_cpu else int(native_submit)
    record = re.compile(r'(?:[0-9]{1,20} ){%d}[0-9]{1,20}' % (21 + 2 * width))
    for expected, (line, call) in enumerate(zip(lines, requests), start=2):
        if not record.fullmatch(line):
            raise ValueError('Unexpected trace record')
        number, polls, first, host, *windows = values = list(map(int, line.split()))
        if max(values) >= 2**64:
            raise ValueError('Trace field overflow')
        if number != expected or call.number != number or call.window not in ('a', 'b'):
            raise ValueError('Uncorrelated request')
        if not polls or not 0 < first <= host <= call.elapsed:
            raise ValueError('Inconsistent request timings')
        frames = {name: _frame(values, host) for name, values in
                  (('a', windows[:9]), ('b', windows[9:18]))}
        if native_submit:
            for index, frame in enumerate(frames.values()):
                start = 18 + index * width
                ns, *cpu = windows[start:start + width]
                if not frame:
                    if ns or any(cpu):
                        raise ValueError('Native submit without a frame')
                    continue
                if not 0 < ns <= frame['stages_ns']['queue_submission']:
                    raise ValueError('Missing or inconsistent native submit timing')
                frame['native_submit_ns'] = ns
                if thread_cpu:
                    if not ns <= cpu[0] <= frame['stages_ns']['queue_submission']:
                        raise ValueError('Thread CPU bracket outside submission')
                    frame['submit_bracket_ns'], frame['submit_cpu_ns'] = cpu
        if single and (frames.pop('b') or call.window != 'a'):
            raise ValueError('Unexpected secondary window in single-window trace')
        if call.verb == 'reload':
            if not all(frames.values()) or call.window != 'a':
                raise ValueError('Missing presented window on reload')
        elif call.verb == 'act':
            if not frames[call.window]:
                raise ValueError('Missing presented action target')
        elif call.verb != 'tree':
            raise ValueError('Unexpected workload')
        # Includes Python IPC, the next UI tick, and response transport.
        # Do not subtract renderer work again: a frame can occur inside poll.
        samples.append(dict(id=number, verb=call.verb, window=call.window, polls=polls,
                            elapsed_ns=call.elapsed, host_ns=host, first_poll_ns=first,
                            outside_host_ns=call.elapsed - host, frames=frames))
    return samples


def summarize(rows):
    def peak(row, stage):
        return max((f['stages_ns'][stage] for f in row['frames'].values() if f), default=0)

    def distribution(key):
        spans = timing([r[key] for r in rows])
        return {p: spans[p] for p in ('p50_ns', 'p95_ns')}

    tail = [row for row in rows if row['elapsed_ns'] >= TAIL_NS]
    return dict(count=len(rows), client=distribution('elapsed_ns'), host=distribution('host_ns'),
                slow_ids=[r['id'] for r in tail],
                slow_outside_host=sum(r['outside_host_ns'] >= TAIL_NS for r in tail),
                slow_stages={s: sum(peak(r, s) >= TAIL_NS for r in tail) for s in STAGES},
                extra_frame_requests=sum(any(f and f['count'] > 1 for f in r['frames'].values()) for r in rows))
