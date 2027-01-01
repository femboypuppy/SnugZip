# Fails when a control that takes the keyboard has no name: a screen reader cannot say what it is.
# Run it with Windows PowerShell. The names come from MSAA, which screen readers use for classic controls.
param([Parameter(Mandatory)][long]$Hwnd, [Parameter(Mandatory)][string]$Title)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName Accessibility
# the windows are asked for their controls: a walk of the accessibility tree does not reach all of them
Add-Type -ReferencedAssemblies Accessibility @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class Win {
  delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  public static string ClassOf(IntPtr h) { var s = new StringBuilder(64); GetClassNameW(h, s, 64); return s.ToString(); }
  [DllImport("oleacc.dll")] static extern int AccessibleObjectFromWindow(IntPtr h, uint id, ref Guid iid,
      [MarshalAs(UnmanagedType.Interface)] out object o);
  public static string NameOf(IntPtr h) {
    Guid iid = new Guid("618736E0-3C3D-11CF-810C-00AA00389B71"); object o;
    if (AccessibleObjectFromWindow(h, 0xFFFFFFFC /* OBJID_CLIENT */, ref iid, out o) != 0) return null;
    return ((Accessibility.IAccessible)o).get_accName(0);
  }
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
    $name = [Win]::NameOf($h)
    "  ${Title}: $([Win]::ClassOf($h)) '$name'"
    if (-not $name) { $unnamed += [Win]::ClassOf($h) }
}
if (-not $controls.Count) { "$Title has no control for the keyboard"; exit 1 }
if ($unnamed) { "$Title has controls without a name: $($unnamed -join ', ')"; exit 1 }
