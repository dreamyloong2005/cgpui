"""Synthetic Mach-O tables only; no macOS linker, playback or device is exercised."""
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import check_media_macos as m

CONTROLS = ('hello-window/hello_window', 'component-lab/lab_empty')
STUDIO, MEDIA = 'example-studio/lab_studio', 'example-media/lab_media'
LIBC = '/usr/lib/libSystem.B.dylib'
TOOLBOX, CORE, UNIT = (f'/System/Library/Frameworks/{name}.framework/Versions/A/{name}'
                       for name in ('AudioToolbox', 'CoreAudio', 'AudioUnit'))
FRAMEWORKS = (TOOLBOX, CORE)
OUTPUT = (('_AudioOutputUnitStart', 2), ('_AudioOutputUnitStop', 2), ('_AudioUnitInitialize', 2),
          ('_AudioComponentInstanceDispose', 2), ('_AudioObjectGetPropertyData', 3))
EXTRA = (('_ExtAudioFileOpenURL', 2), ('_ExtAudioFileRead', 2), ('_ExtAudioFileSeek', 2),
         ('_AudioObjectAddPropertyListenerBlock', 3), ('_AudioObjectRemovePropertyListenerBlock', 3))
VERSION, SEGMENT, SYMTAB, DYNAMIC, LOAD, LINK = 32, 56, 128, 152, 232, 16384
FLAGS = 0x200085  # MH_PIE | MH_TWOLEVEL | MH_DYLDLINK | MH_NOUNDEFS


def macho(imports=(), frameworks=(), *, tail=b''):
    libraries = (LIBC, *frameworks)
    strings, symbols = b'\0', b''
    for name, ordinal in (('_malloc', 1), *imports):
        symbols += pack('<IBBHQ', len(strings), 1, 0, ordinal << 8, 0)
        strings += name.encode() + b'\0'
    strings += tail
    count = len(symbols) // 16
    commands = pack('<6I', 0x32, 24, 1, 0x0E0000, 0x0F0000, 0)
    commands += pack('<II16s4Q4I', 0x19, 72, b'__LINKEDIT', 0x100004000, LINK, LINK,
                     len(symbols + strings), 1, 1, 0, 0)
    commands += pack('<6I', 2, 24, LINK, count, LINK + len(symbols), len(strings))
    commands += pack('<20I', 0xB, 80, 0, 0, 0, 0, 0, count, *([0] * 12))
    for library in libraries:
        name = library.encode() + b'\0'
        name += bytes(-len(name) % 8)
        commands += pack('<6I', 0xC, 24 + len(name), 24, 0, 0, 0) + name
    header = pack('<8I', 0xfeedfacf, 0x0100000c, 0, 2, 4 + len(libraries), len(commands), FLAGS, 0)
    return (header + commands).ljust(LINK, b'\0') + symbols + strings


def changed(data, at, value, kind='I'):
    result = bytearray(data)
    pack_into('<' + kind, result, at, value)
    return bytes(result)


class MediaMachO(unittest.TestCase):
    def setUp(self):
        self.bin = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.images = {name: macho(tail=b'_AudioOutputUnitStart\0') for name in CONTROLS}
        self.images[STUDIO] = macho(OUTPUT, FRAMEWORKS, tail=b'_ExtAudioFileRead\0')
        self.images[MEDIA] = macho(OUTPUT + EXTRA, FRAMEWORKS)
        for name, data in self.images.items():
            path = self.bin / name
            path.parent.mkdir()
            path.write_bytes(data)

    def reject(self, name, data):
        path = self.bin / name
        path.write_bytes(data)
        with self.assertRaises((ValueError, OSError)):
            m.inventory(self.bin)
        path.write_bytes(self.images[name])

    def test_exact_imports_without_unreferenced_string_decoys(self):
        rows = m.inventory(self.bin)
        self.assertEqual(rows.keys(), self.images.keys())
        for name, data in self.images.items():
            expected = () if name in CONTROLS else OUTPUT + (EXTRA if name == MEDIA else ())
            imports = {s: FRAMEWORKS[i - 2] for s, i in expected}
            self.assertEqual(rows[name], dict(bytes=len(data), sha256=sha256(data).hexdigest(),
                                              imports=imports, audio_frameworks=sorted(set(imports.values()))))

    def test_weak_non_audio_library_still_occupies_an_ordinal(self):
        appkit = '/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit'
        libraries = (UNIT, appkit, TOOLBOX, CORE)
        imports = [(name, 5 if i == 3 else 4 if name.startswith('_ExtAudioFile') else 2)
                   for name, i in OUTPUT + EXTRA]
        image = macho(imports, libraries)
        (self.bin / MEDIA).write_bytes(changed(image, image.index(appkit.encode()) - 24, 0x80000018))
        row = m.inventory(self.bin)[MEDIA]
        self.assertEqual(row['imports'], {name: libraries[i - 2] for name, i in imports})
        self.assertEqual(row['audio_frameworks'], sorted((UNIT, TOOLBOX, CORE)))

    def test_missing_files_or_reused_control_identity(self):
        for name, data in self.images.items():
            path = self.bin / name
            path.unlink()
            with self.assertRaises((ValueError, OSError)):
                m.inventory(self.bin)
            path.write_bytes(data)
        path = self.bin / CONTROLS[1]
        path.unlink()
        path.hardlink_to(self.bin / CONTROLS[0])
        with self.assertRaises(ValueError):
            m.inventory(self.bin)

    def test_each_required_import_is_checked_independently(self):
        for name, imports in ((STUDIO, OUTPUT), (MEDIA, OUTPUT + EXTRA)):
            for entry in imports:
                rest = tuple(item for item in imports if item != entry)
                with self.subTest(name=name, missing=entry):
                    self.reject(name, macho(rest, FRAMEWORKS, tail=entry[0].encode() + b'\0'))
                wrong = (entry[0], 2 if entry[1] == 3 else 3)
                with self.subTest(name=name, provider=wrong):
                    self.reject(name, macho((*rest, wrong), FRAMEWORKS))

    def test_studio_does_not_pull_standalone_audio_file_or_device_listener(self):
        for entry in (*EXTRA, ('_AudioFileOpenURL', 2), ('_AudioObjectAddPropertyListener', 3),
                      ('_AudioObjectRemovePropertyListener', 3)):
            with self.subTest(symbol=entry):
                self.reject(STUDIO, macho((*OUTPUT, entry), FRAMEWORKS))

    def test_no_hidden_control_dependencies_even_for_weak_loads(self):
        for name in CONTROLS:
            for lib in (TOOLBOX, CORE, UNIT, '@rpath/CoreAudio.framework/CoreAudio'):
                image = macho(frameworks=(lib,))
                for kind in (0xC, 0x80000018, 0x8000001f, 0x20, 0x80000023):
                    with self.subTest(control=name, lib=lib, kind=kind):
                        self.reject(name, changed(image, image.index(lib.encode()) - 24, kind))
            self.reject(name, macho((('_AudioUnitInitialize', 1),)))
            # Hide an undefined audio import before the declared undefined range.
            image = bytearray(macho((('_AudioObjectGetPropertyData', 1),)))
            image[LINK:LINK + 32] = image[LINK + 16:LINK + 32] + image[LINK:LINK + 16]
            pack_into('<6I', image, DYNAMIC + 8, 0, 1, 1, 0, 1, 1)
            self.reject(name, image)

    def test_malformed_header_commands_and_tables(self):
        image = self.images[MEDIA]
        for offset, value in ((0, 0xcafebabe), (4, 0x01000007), (12, 6), (24, FLAGS & ~0x80),
                              (24, FLAGS | 0x100), (VERSION + 8, 2), (SEGMENT + 40, 16),
                              (SEGMENT + 48, len(image)), (SYMTAB, 0), (SYMTAB + 8, LINK - 8),
                              (SYMTAB + 12, 0xffffffff), (SYMTAB + 16, LINK), (SYMTAB + 20, len(image)),
                              (DYNAMIC, 0), (DYNAMIC + 28, 1), (LOAD + 8, 8), (LOAD + 8, 65536),
                              (LINK, 0), (LINK, 0xffffffff), (LINK + 8, 1)):
            with self.subTest(offset=offset, value=value):
                self.reject(MEDIA, changed(image, offset, value))
        for offset, value in ((4, 0xf), (5, 1), (7, 0), (7, 4), (7, 0xfe)):
            self.reject(MEDIA, changed(image, LINK + offset, value, 'B'))
        for data in (image[:31], image[:-1], image[:-1] + b'x', macho(OUTPUT + EXTRA, (*FRAMEWORKS, CORE)),
                     macho(OUTPUT + EXTRA + EXTRA, FRAMEWORKS)):
            self.reject(MEDIA, data)


if __name__ == '__main__':
    unittest.main()
