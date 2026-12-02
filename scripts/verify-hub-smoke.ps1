param(
    [Parameter(Mandatory = $true)][string]$Hub,
    [string]$DataDirectory = "$env:TEMP\nexus-hub-smoke",
    [int]$Width = 1280,
    [int]$Height = 800,
    [switch]$KeepData
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) { Write-Host "PASS  $Name" }
    else { Write-Host "FAIL  $Name"; $script:failures += 1 }
}

if (-not (Test-Path $Hub)) {
    Write-Host "FAIL  Hub executable is missing: $Hub"
    exit 1
}
if (-not $KeepData -and (Test-Path $DataDirectory)) {
    Remove-Item -Recurse -Force $DataDirectory
}
New-Item -ItemType Directory -Force $DataDirectory | Out-Null

Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class NexusHubSmoke {
  public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr hWnd, EnumProc cb, IntPtr p);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool repaint);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr wp, IntPtr lp);
  public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$oldData = $env:NEXUS_HUB_DATA_DIR
$oldSkip = $env:NEXUS_HUB_SKIP_WELCOME
$oldDebug = $env:NEXUS_HUB_DEBUG
$env:NEXUS_HUB_DATA_DIR = $DataDirectory
$env:NEXUS_HUB_SKIP_WELCOME = "1"
if ($KeepData) {
    $env:NEXUS_HUB_DEBUG = "1"
}
$process = $null
try {
    $process = Start-Process -FilePath $Hub -PassThru
    $deadline = (Get-Date).AddSeconds(20)
    $window = [IntPtr]::Zero
    while ((Get-Date) -lt $deadline -and $window -eq [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 200
        $process.Refresh()
        if ($process.HasExited) { break }
        if ($process.MainWindowHandle -ne 0) {
            $window = $process.MainWindowHandle
        }
    }
    Check "Hub starts" ($window -ne [IntPtr]::Zero)
    if ($window -ne [IntPtr]::Zero) {
        $title = New-Object System.Text.StringBuilder 512
        [NexusHubSmoke]::GetWindowText($window, $title, 512) | Out-Null
        Check "Hub title contains version" ($title.ToString() -match "NEXUS Hub 1\.")
        [NexusHubSmoke]::ShowWindow($window, 9) | Out-Null
        [NexusHubSmoke]::MoveWindow($window, 30, 30, $Width, $Height, $true) | Out-Null
        [NexusHubSmoke]::SetForegroundWindow($window) | Out-Null
        Start-Sleep -Milliseconds 1200
        $rect = New-Object NexusHubSmoke+RECT
        [NexusHubSmoke]::GetClientRect($window, [ref]$rect) | Out-Null
        Check "Hub client area has size" (($rect.Right - $rect.Left) -gt 800 -and
                                         ($rect.Bottom - $rect.Top) -gt 600)

        $classes = New-Object System.Collections.Generic.List[string]
        $cb = [NexusHubSmoke+EnumProc]{
            param($child, $lparam)
            $name = New-Object System.Text.StringBuilder 128
            [NexusHubSmoke]::GetClassName($child, $name, 128) | Out-Null
            $classes.Add($name.ToString())
            return $true
        }
        [NexusHubSmoke]::EnumChildWindows($window, $cb, [IntPtr]::Zero) | Out-Null
        Check "Hub created child controls" ($classes.Count -gt 20)
        Check "Hub has a RichEdit transcript" ($classes -contains "RICHEDIT50W")

        [NexusHubSmoke]::MoveWindow($window, 30, 30, 1100, 720, $true) | Out-Null
        Start-Sleep -Milliseconds 500
        $process.Refresh()
        Check "Hub survives minimum-size resize" (-not $process.HasExited)

        [NexusHubSmoke]::SendMessage($window, 0x0010, [IntPtr]::Zero,
                                     [IntPtr]::Zero) | Out-Null
        Check "Hub exits cleanly" ($process.WaitForExit(5000))
    }
} finally {
    if ($process -ne $null -and -not $process.HasExited) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    }
    if ($oldData -eq $null) {
        Remove-Item Env:NEXUS_HUB_DATA_DIR -ErrorAction SilentlyContinue
    } else {
        $env:NEXUS_HUB_DATA_DIR = $oldData
    }
    if ($oldSkip -eq $null) {
        Remove-Item Env:NEXUS_HUB_SKIP_WELCOME -ErrorAction SilentlyContinue
    } else {
        $env:NEXUS_HUB_SKIP_WELCOME = $oldSkip
    }
    if ($oldDebug -eq $null) {
        Remove-Item Env:NEXUS_HUB_DEBUG -ErrorAction SilentlyContinue
    } else {
        $env:NEXUS_HUB_DEBUG = $oldDebug
    }
    if (-not $KeepData) {
        Remove-Item -Recurse -Force $DataDirectory -ErrorAction SilentlyContinue
    }
}

if ($failures -ne 0) {
    Write-Host "HUB SMOKE VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "HUB SMOKE VERIFICATION PASSED"
exit 0
