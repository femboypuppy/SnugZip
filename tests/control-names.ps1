# Fails when a control that takes the keyboard has no name: a screen reader cannot say what it is.
# Run it with Windows PowerShell: its UI Automation knows the classic controls.
param([Parameter(Mandatory)][long]$Hwnd, [Parameter(Mandatory)][string]$Title)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes

$root = [System.Windows.Automation.AutomationElement]::FromHandle([IntPtr]$Hwnd)
$all = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
$num = 0
$unnamed = @()
foreach ($e in $all) {
    $c = $e.Current
    if (-not $c.IsKeyboardFocusable -or $c.IsOffscreen) { continue }
    $num++
    "  ${Title}: $($c.ControlType.ProgrammaticName) '$($c.Name)' $($c.ClassName)"
    if (-not $c.Name) { $unnamed += "$($c.ControlType.ProgrammaticName) $($c.ClassName) $($c.AutomationId)" }
}
if (-not $num) { "$Title has no control for the keyboard, of $($all.Count)"; exit 1 }
if ($unnamed) { "$Title has controls without a name: $($unnamed -join ', ')"; exit 1 }
