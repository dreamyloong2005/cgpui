"""S5 synchronization and graph execution evidence, without opening a device."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_graph_probe as probe

LAYER = 'Inserted device layer "VK_LAYER_KHRONOS_validation"\n'
DEVICE = 'surface=x11 requested=vulkan actual=vulkan adapter=Test GPU generation=1 software=0 fallback=\n'
SAMPLE = 'graph.reference scale=1 pixels=9792 max_linear_byte_error=0\n'
RESIZED = 'graph.reference scale=2 pixels=39168 max_linear_byte_error=2\n'
WORK = 'graph.uncaptured frames=12 dispatches=12 sampled=36 plain_reuses=12\n'
BUDGET = 'graph.rejected Vulkan mesh target budget exceeded\n'
MESH = 'graph.mesh.allocations color=4 depth=4 expected=4\n'
COMPLETION = ('graph.completion frames=20 dispatches=20 uncaptured_frames=12 '
              'uncaptured_dispatches=12 failed=0 pending=0 ok=1\n')
DONE = 'S5 graph: compute, filter, mesh dependencies, budgets and retirement passed\n'
LOG = (LAYER + DEVICE + SAMPLE + BUDGET +
       'graph.rejected Vulkan compute target budget exceeded\n' + SAMPLE * 3 + MESH + WORK + SAMPLE * 3 + MESH +
       'graph.filter.allocations source=2 scratch=2 output=2 expected=2\n'
       'compute.allocations input=1 sums=1 output=1 expected=1\n'
       'graph.mesh.retirement stage=empty retired/created color=4/4 depth=4/4 ok=1\n'
       'graph.filter.retirement stage=empty retired/created source=2/2 scratch=2/2 output=2/2 ok=1\n'
       'compute.retirement stage=empty retired/created input=1/1 sums=1/1 output=1/1 ok=1\n' + RESIZED +
       'graph.mesh.allocations color=8 depth=8 expected=8\n'
       'graph.filter.allocations source=3 scratch=3 output=3 expected=3\n'
       'compute.allocations input=2 sums=2 output=2 expected=2\n'
       'graph.input uploads=4 bytes=2064\n'
       'graph.mesh.retirement stage=closed retired/created color=8/8 depth=8/8 ok=1\n'
       'graph.filter.retirement stage=closed retired/created source=3/3 scratch=3/3 output=3/3 ok=1\n'
       'compute.retirement stage=closed retired/created input=2/2 sums=2/2 output=2/2 ok=1\n' + DONE)


def evidence(backend, surface, reject=None):
    name = {'dx12': 'DX12', 'vulkan': 'Vulkan', 'metal': 'Metal'}[backend]
    if reject:
        kind = 'compute' if reject == 'S4' else 'mesh'
        log = (DEVICE + f'graph.rejected Missing Vulkan {kind} target\n'
               f'graph.target rejected={reject} submitted=0 bitmap=retained\n'
               'graph.mesh.allocations color=0 depth=0 expected=0\n'
               'graph.filter.allocations source=0 scratch=0 output=0 expected=0\n'
               'compute.allocations input=0 sums=0 output=0 expected=0\n')
        if backend == 'metal':
            log += COMPLETION.replace('=20', '=0').replace('=12', '=0')
    else:
        log = LOG.removeprefix(LAYER)
        if backend == 'metal':
            log = log.replace(DONE, COMPLETION + DONE)
    return log.replace('x11', surface).replace('vulkan', backend).replace('Vulkan', name)


class GraphProbe(unittest.TestCase):
    def test_reject_incomplete_evidence(self):
        probe.check(LOG, 'x11')
        probe.check(LOG.replace('x11', 'win32').replace('\n', '\r\n'), 'win32')
        for before, after in (
                (LAYER, 'Requested VK_LAYER_KHRONOS_validation\n'), (DEVICE, ''), (DEVICE, DEVICE * 2),
                ('x11', 'wayland'), ('actual=vulkan', 'actual=3'), ('fallback=', 'fallback=dx12'),
                ('adapter=Test GPU', 'adapter='), ('software=0', 'software=1'),
                (SAMPLE, ''), (SAMPLE, SAMPLE * 2), (RESIZED, SAMPLE), ('39168', '39167'),
                ('error=2', 'error=3'), ('error=0', 'error=0.5'), (BUDGET, BUDGET * 2),
                ('Vulkan compute', 'Vulkan mesh'), (BUDGET, ''), (WORK, ''), (WORK, WORK * 2),
                ('dispatches=12', 'dispatches=11'), ('sampled=36', 'sampled=37'),
                ('uploads=4', 'uploads=5'), ('bytes=2064', 'bytes=2065'), ('generation=1', 'generation=2'),
                ('plain_reuses=12', 'plain_reuses=120'), ('stage=closed', 'stage=empty'),
                ('color=4/4', 'color=3/4'), ('depth=8/8', 'depth=4/4'), ('ok=1', 'ok=0'),
                ('source=2/2', 'source=1/2'), ('scratch=3/3', 'scratch=3/4'), ('output=3/3', 'output=2/2'),
                ('sums=1/1', 'sums=0/1'), ('input=2/2', 'input=2/3'), ('output=2/2 ok=1\nS5', 'S5'),
                ('retirement passed', 'retirement passed but failed')):
            with self.subTest(change=before), self.assertRaises(ValueError):
                probe.check(LOG.replace(before, after, 1), 'x11')
        for diagnostic in ('Validation Error', 'Validation Warning', 'vuid-vkCmdDraw', 'SYNC-HAZARD'):
            with self.assertRaises(ValueError):
                probe.check(LOG + diagnostic)
        with self.assertRaises(ValueError):
            probe.check(LOG.replace(RESIZED, '') + RESIZED)

    def test_runner_arguments_and_software_opt_in(self):
        software = LOG.replace('x11', 'wayland').replace('software=0', 'software=1')
        files = ['bars.cgcompute', 'tint.cgmesh', 'copy.cggraph', 'swap.cggraph']
        with (patch.object(probe, 'run', return_value=0) as run, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='wayland')):
            self.assertEqual(probe.main(['lab_graph_probe', *files, '--allow-software']), 0)
            label, executable, args, check = run.call_args.args
            self.assertEqual((label, executable), ('S5', Path('lab_graph_probe')))
            self.assertEqual(args, [str(Path(name).resolve()) for name in files] + ['--allow-software'])
            check(software)
            with self.assertRaises(ValueError):
                check(LOG)
            self.assertEqual(probe.main(['lab_graph_probe', *files]), 0)
            with self.assertRaises(ValueError):
                run.call_args.args[3](software)


if __name__ == '__main__':
    unittest.main()
