# Fails when a control that takes the keyboard has no name: a screen reader cannot say what it is.
# Run it with Windows PowerShell: its UI Automation knows the classic controls.
param([Parameter(Mandatory)][long]$Hwnd, [Parameter(Mandatory)][string]$Title)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
# the windows are asked for their controls: a walk of the UI Automation tree does not reach all of them
Add-Type @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class Win {
  delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  public static string ClassOf(IntPtr h) { var s = new StringBuilder(64); GetClassNameW(h, s, 64); return s.ToString(); }
  public static List<IntPtr> Controls(IntPtr parent) {
    var list = new List<IntPtr>();
    EnumChildWindows(parent, (h, l) => {
      string c = ClassOf(h);
      bool keyboard = (GetWindowLongW(h, -16) & 0x10000) != 0 // WS_TABSTOP
          || c == "SysListView32" || c == "SysTreeView32" || c == "ComboBox" || c == "Edit" || c == "ListBox";
      if (keyboard && c != "#32770" && IsWindowVisible(h) && IsWindowEnabled(h)) list.Add(h);
      return true;
    }, IntPtr.Zero);
    return list;
  }
}
'@

$controls = [Win]::Controls([IntPtr]$Hwnd)
$unnamed = @()
foreach ($h in $controls) {
    $c = [System.Windows.Automation.AutomationElement]::FromHandle($h).Current
    "  ${Title}: $($c.ControlType.ProgrammaticName) '$($c.Name)' $([Win]::ClassOf($h))"
    if (-not $c.Name) { $unnamed += "$($c.ControlType.ProgrammaticName) $([Win]::ClassOf($h)) $($c.AutomationId)" }
}
if (-not $controls.Count) { "$Title has no control for the keyboard"; exit 1 }
if ($unnamed) { "$Title has controls without a name: $($unnamed -join ', ')"; exit 1 }
