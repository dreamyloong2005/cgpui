"""Offline evidence for the paired Markdown window and file probes, without a GPU."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from markdown_probe_evidence import check


DEVICE = "Fixture GPU software=0 scale=1.5"
INPUT = "input=injected physical_input=0 present=verified"
FOCUS = INPUT + " focus=ok"
BACK = FOCUS + " direction=backward"
PROBE = (
    f"{DEVICE} viewport=1120x720 nodes=3 first_renderer_ms=4.5597\n"
    "markdown.dual input=injected semantics=ok projections=ok edit=ok undo=ok redo=ok blocks=10000 lines=10005"
    " visible=19 bottom_first=9986 reparsed=1 edit_projected=1 history_bytes=10 frames=11\n"
    "markdown.inline.face step=0 bold=0.999985 bold_italic=0.878367 italic=0.333237 regular=0.39271 simulation_mask=0 clear=1\n"
    "markdown.inline.face step=1 bold=0.878309 bold_italic=0.999984 italic=0.281793 regular=0.320263 simulation_mask=0 clear=1\n"
    "markdown.inline.face step=2 bold=0.333043 bold_italic=0.281628 italic=0.999995 regular=0.630881 simulation_mask=0 clear=1\n"
    "markdown.inline.face step=3 bold=0.39256 bold_italic=0.320306 italic=0.631017 regular=0.999996 simulation_mask=0 clear=1\n"
    f"markdown.inline_edit {BACK} projections=ok tail=stable combined=ok shared_closer=ok"
    " face_masks=4 strike=verified readback=7 undo=8 redo=1 restored=ok frames=18\n"
    f"markdown.inline_lines {BACK} projections=ok tail=stable strike=ok toggle=ok undo=3 redo=1 restored=ok frames=8\n"
    f"markdown.visible_edit {FOCUS} shift_reverse=ok projections=ok tail=stable placement=ok"
    " bold=ok link=ok image=ok backspace=2 delete=3 undo=6 redo=1 restored=ok frames=27\n"
    f"markdown.visible_break {FOCUS} bold=ok task_link=ok reverse=ok preedit=ok commit=ok projections=ok"
    " placement=ok tail=stable undo=7 redo=3 restored=ok frames=23\n"
    f"markdown.visible_lines {BACK} tasks=ok link=ok italic=ok projections=ok placement=ok"
    " tail=stable undo=4 redo=2 restored=ok frames=13\n"
    f"markdown.visible_merge {BACK} tasks=ok link=ok italic=ok projections=ok placement=ok"
    " tail=stable text=1 backspace=1 delete=1 undo=5 redo=2 restored=ok frames=14\n"
    "markdown.table.format.pixels step=1 changed= 61 48 66 51 102 51 rule=0 third_column=0\n"
    "markdown.table.format.pixels step=3 changed= 61 48 66 51 102 51 rule=0 third_column=0\n"
    "markdown.table.format.pixels step=5 changed= 61 48 66 51 102 51 rule=0 third_column=0\n"
    f"markdown.table.format {BACK} cells=6 rule=skipped projections=ok tail=stable"
    " strike=ok toggle=ok bold=ok italic=ok undo=5 redo=1 restored=ok readback=7 frames=15\n"
    "markdown.latency input=injected clock=cpu_wall endpoint=after_frame present=verified physical_input=0"
    " rounds=30 max_reparsed=1 max_projected=1 layouts=60 insert_p50_ms=4.2733 insert_p95_ms=4.7528"
    " insert_max_ms=4.8825 undo_p50_ms=4.1273 undo_p95_ms=4.6696 undo_max_ms=4.8834\n"
    f"markdown.reflow {INPUT} added=100000 row_projected=1 row_measured=6 column_projected=19"
    " column_frames=8 undo=8 redo=2 restored=ok frames=18 layouts=18\n"
)
ROUNDTRIP = (
    f"{DEVICE} backend=vulkan\n"
    f"markdown.roundtrip {INPUT} blocks=10000 full_parse=matched projections=ok backward=cjk-emoji-rtl"
    " fence=ok undo=2 redo=1 copy=reopened overwrite=refused frames=11\n"
)


class MarkdownProbeTests(unittest.TestCase):
    def test_matching_pair(self):
        for renderer in ("vulkan", "dx12", "metal"):
            with self.subTest(renderer=renderer):
                result = check(PROBE.replace("\n", "\r\n"), ROUNDTRIP.replace("vulkan", renderer), renderer)
                self.assertEqual(result["adapter"], "Fixture GPU")
                self.assertEqual(result["scale"], 1.5)
                self.assertEqual(result["renderer"], renderer)
                self.assertIs(result["software"], False)
                self.assertIs(result["physical_input"], False)

    def test_software_requires_opt_in_and_cannot_switch_mid_pair(self):
        probe, file = (s.replace("software=0", "software=1") for s in (PROBE, ROUNDTRIP))
        with self.assertRaises(ValueError):
            check(probe, file, "vulkan")
        with self.assertRaises(ValueError):
            check(probe, ROUNDTRIP, "vulkan", allow_software=True)
        result = check(probe, file, "vulkan", allow_software=True)
        self.assertIs(result["software"], True)
        self.assertIs(result["physical_input"], False)

    def test_incomplete_duplicate_or_reordered(self):
        rows = PROBE.splitlines(keepends=True)
        for index, row in enumerate(rows):
            for replacements in ([], [row, row]):
                with self.subTest(index=index, count=len(replacements)), self.assertRaises(ValueError):
                    check("".join(rows[:index] + replacements + rows[index + 1:]), ROUNDTRIP, "vulkan")
        start = next(i for i, row in enumerate(rows) if row.startswith("markdown.visible_break "))
        rows[start:start + 2] = reversed(rows[start:start + 2])
        with self.assertRaises(ValueError):
            check("".join(rows), ROUNDTRIP, "vulkan")

    def test_corrupt_probe(self):
        for old, new in (
                ("scale=1.5", "scale=nan"), ("first_renderer_ms=4.5597", "first_renderer_ms=inf"),
                ("bottom_first=9986", "bottom_first=9985"), ("bottom_first=9986", "bottom_first=12000"),
                ("reparsed=1", "reparsed=4"), ("layouts=60", "layouts=59"), ("layouts=18", "layouts=17"),
                ("bold=0.999985", "bold=nan"), ("step=2 bold", "step=1 bold"),
                ("bold=0.999985", "bold=0.4"), ("bold_italic=0.878367", "bold_italic=0.99998"),
                ("simulation_mask=0", "simulation_mask=16"), ("clear=1", "clear=0"),
                ("physical_input=0", "physical_input=1"), ("frames=13", "frames=12"),
                ("frames=14", "frames=13"), ("text=1 backspace=1", "text=0 backspace=1"),
                ("delete=1 undo=5", "delete=0 undo=5"), ("backspace=1 delete=1", "backspace=0 delete=1"),
                ("tasks=ok", "tasks=ok tasks=ok"), ("preedit=ok", "preedit=failed"),
                ("frames=23", ""), ("step=5 changed", "step=3 changed"),
                ("61 48 66", "61 7 66"), ("61 48 66", "61 48"),
                ("61 48 66", "61 48 67"),
                ("rule=0", "rule=1"), ("third_column=0", "third_column=1"),
                ("4.7528", "4.0000"), ("max_reparsed=1", "max_reparsed=0"),
                ("column_projected=19", "column_projected=101"), ("row_measured=6", "row_measured=0"),
                ("rounds=30", "rounds=29"), ("4.7528", "nan"), ("layouts=18", "")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                check(PROBE.replace(old, new, 1), ROUNDTRIP, "vulkan")

    def test_extra_layout_passes_are_not_extra_presents(self):
        extra = PROBE.replace("layouts=60", "layouts=63").replace("layouts=18", "layouts=20")
        self.assertEqual(check(extra, ROUNDTRIP, "vulkan")["scale"], 1.5)

    def test_no_physical_claim_on_an_auxiliary_step(self):
        with self.assertRaises(ValueError):
            check(PROBE + "markdown.extra input=injected physical_input=1\n", ROUNDTRIP, "vulkan")

    def test_mismatched_device_or_bad_file_replay(self):
        for old, new in (
                ("Fixture GPU", "Different GPU"), ("scale=1.5", "scale=1"),
                ("backend=vulkan", "backend=dx12"), ("physical_input=0", "physical_input=1"),
                ("full_parse=matched", "full_parse=mismatch"), ("overwrite=refused", "overwrite=ok"),
                ("frames=11", "frames=1")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                check(PROBE, ROUNDTRIP.replace(old, new), "vulkan")
        with self.assertRaises(ValueError):
            check(PROBE, ROUNDTRIP + ROUNDTRIP, "vulkan")


if __name__ == "__main__":
    unittest.main()
