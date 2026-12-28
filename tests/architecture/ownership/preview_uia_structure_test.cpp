#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("tests/ci/preview_uia_probe.py", 95,
        {"with Child([exe]", "stage(work, 1)", "pid = child.pid", "cwd=child.cwd",
         "timeout=20", "client, 'tree'", "client, 'wait'", "child.finish()",
         "level='T3'", "physical='unverified'"},
        {"--pid", "--exe", "shell=True", "capture=True", "'act'", "time.sleep("});
  check("tests/ci/preview_uia_client.ps1", 110,
        {"$owner.MainModule.FileName", "lab_preview.exe", "EnumThreadWindows(",
         "GetWindowThreadProcessId(", "actual != pid", "AutomationElement]::FromHandle(",
         "TreeScope]::Children", "RangeValuePattern]::Pattern", "SetValue(61)", "SetValue(38)",
         "Test-Values 38 61", "must be a leaf"},
        {"::RootElement", "EnumWindows(", "SendInput", "SendKeys", "SetForegroundWindow", "Start-Sleep"});
  check("scripts/dev/preview_pipes.py", 165, {"def pid(self):", "self._process.poll()"},
        {"UIAutomation", "EnumThreadWindows"});
  check("tests/ci/preview_uia_fixture_test.py", 90,
        {"probe.exercise(", "self.assertRaises(ValueError)", "run.assert_not_called()"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
