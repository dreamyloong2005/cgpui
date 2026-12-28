# Windows PowerShell UIA client, only for the two windows of the staged preview.
# The launcher supplies its own child's PID over stdin, never a desktop selector.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$owner = [Diagnostics.Process]::GetProcessById([int][Console]::ReadLine())
if ($owner.MainModule.FileName -ne (Join-Path $PWD 'lab_preview.exe')) { throw 'Wrong preview owner' }
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Collections.Generic;
using System.Text;
public static class PreviewWindows {
    private delegate bool Visit(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")]
    private static extern bool EnumThreadWindows(uint id, Visit visit, IntPtr data);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr hwnd, StringBuilder text, int length);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint owner);
    public static IntPtr[] Owned(uint thread, uint pid) {
        var result = new List<IntPtr>();
        EnumThreadWindows(thread, delegate(IntPtr hwnd, IntPtr data) {
            uint actual;
            GetWindowThreadProcessId(hwnd, out actual);
            if (actual != pid) return true;
            var title = new StringBuilder(40);
            GetWindowText(hwnd, title, title.Capacity);
            if (title.ToString() == "CGPUI Preview A" || title.ToString() == "CGPUI Preview B")
                result.Add(hwnd);
            return true;
        }, IntPtr.Zero);
        return result.ToArray();
    }
}
'@
$roots = @{}
foreach ($thread in $owner.Threads) {
  foreach ($hwnd in [PreviewWindows]::Owned($thread.Id, $owner.Id)) {
    $root = [Windows.Automation.AutomationElement]::FromHandle($hwnd)
    $name = $root.Current.Name
    if ($root.Current.ProcessId -ne $owner.Id -or $name -cnotmatch '^CGPUI Preview ([AB])$' -or
        $roots.ContainsKey($name)) { throw 'Unexpected preview window' }
    $roots[$name] = $root
  }
}
if ($roots.Count -ne 2) { throw 'Two preview windows required' }
$sliderType = [Windows.Automation.ControlType]::Slider
$filter = [Windows.Automation.PropertyCondition]::new(
  [Windows.Automation.AutomationElement]::ControlTypeProperty, $sliderType)
function Get-Range($alias) {
  $root = $roots["CGPUI Preview $alias"]
  # The owner also contains B's native window in the desktop UIA tree. The
  # default Progress slider is a direct child of its own fragment root.
  $scope = [Windows.Automation.TreeScope]::Children
  $hits = $root.FindAll($scope, $filter)
  if ($hits.Count -ne 1) { throw "Expected one slider in $alias, found $($hits.Count)" }
  $slider = $hits.Item(0)
  if ($slider.FindFirst($scope, [Windows.Automation.Condition]::TrueCondition)) {
    throw "Slider in $alias must be a leaf"
  }
  if ($slider.Current.ProcessId -ne $owner.Id -or $slider.Current.Name -cne 'Completion' -or
      !$slider.Current.IsEnabled -or !$slider.Current.IsKeyboardFocusable -or
      $slider.Current.AutomationId -cnotmatch '^cgpui-[1-9][0-9]*$') { throw "Wrong slider in $alias" }
  $range = $slider.GetCurrentPattern([Windows.Automation.RangeValuePattern]::Pattern)
  $info = $range.Current
  if ($info.IsReadOnly -or $info.Minimum -ne 0 -or $info.Maximum -ne 100 -or
      $info.SmallChange -ne 1 -or $info.LargeChange -ne 50) { throw "Wrong range in $alias" }
  return $range
}
function Test-Values([int]$a, [int]$b) {
  if ((Get-Range A).Current.Value -ne $a -or (Get-Range B).Current.Value -ne $b) {
    throw 'Unexpected window values'
  }
}
$step = [Console]::ReadLine()
if ($step -ceq 'child') {
  Test-Values 25 75
  (Get-Range B).SetValue(61)
} elseif ($step -ceq 'root') {
  Test-Values 25 61
  (Get-Range A).SetValue(38)
} elseif ($step -ceq 'verify') {
  Test-Values 38 61
} else { throw 'Unexpected step' }
Write-Output "UIA $step ok"
