"""Optional device discovery, subscription and UI are standalone player features."""
import unittest

import studio_maps_test as maps


class OutputMapTests(maps.MapFixture):
    def test_only_standalone_player_enumerates_and_selects_outputs(self):
        self.overrides['lab_media'] = self.reject('lab_studio', 'output selection',
            b'?xaudio_devices@media@cgpui@@YA 0000000140001020 f devices.obj',
            b'?open_xaudio_device@media@cgpui@@YA 0000000140001020 f selection.obj',
            b'?advance@OutputPicker@media@lab@@QEAA 0000000140001020 f b.obj',
            b'data 0000000140001020 a:output_picker.obj')
        self.assertEqual(maps.studio_size.main(self.args), 0)

    def test_only_standalone_player_subscribes_to_output_changes(self):
        for name in ('lab_empty', 'lab_studio'):
            self.overrides['lab_media'] = self.reject(name, 'output selection',
                b'?watch_xaudio_devices@media@cgpui@@YA 0000000140001020 f audio:watch.obj',
                b'?start@OutputMonitor@media@lab@@QEAA 0000000140001020 f b.obj',
                b'data 0000000140001020 audio:Output_Monitor.obj')
        self.overrides['lab_studio'] = maps.SYMBOLS.replace(b'b.obj', b'watch.obj')
        self.assertEqual(maps.studio_size.main(self.args), 0)


if __name__ == '__main__':
    unittest.main()
