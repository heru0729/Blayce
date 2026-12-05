param(
    [string]$Output = "$PSScriptRoot\..\docs\ui-redesign\final\hub-chat.png",
    [string]$DataDirectory = "$env:TEMP\nexus-hub-capture",
    [int]$Width = 1320,
    [int]$Height = 860,
    [string]$Tab = "Chat",
    [string]$Click = "",
    [string]$ModelsDirectory = "",
    [string]$Language = "en"
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class HubCaptureNative {
    public delegate bool EnumProc(IntPtr hwnd, IntPtr lparam);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hwnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hwnd, int x, int y, int w, int h, bool repaint);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc proc, IntPtr lparam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr hwnd, StringBuilder text, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr hwnd, StringBuilder text, int max);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr parent, int id);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

function Find-ChildButton([IntPtr]$Parent, [string]$Text) {
    $script:foundButton = [IntPtr]::Zero
    $callback = {
        param([IntPtr]$child, [IntPtr]$unused)
        $class = New-Object System.Text.StringBuilder 64
        [HubCaptureNative]::GetClassNameW($child, $class, 64) | Out-Null
        $label = New-Object System.Text.StringBuilder 256
        [HubCaptureNative]::GetWindowTextW($child, $label, 256) | Out-Null
        if ($class.ToString() -eq "BUTTON" -and $label.ToString() -eq $Text) {
            $script:foundButton = $child
            return $false
        }
        return $true
    }
    [HubCaptureNative]::EnumChildWindows($Parent, $callback, [IntPtr]::Zero) | Out-Null
    return $script:foundButton
}

New-Item -ItemType Directory -Force $DataDirectory | Out-Null
New-Item -ItemType Directory -Force (Split-Path $Output) | Out-Null
if ($ModelsDirectory -ne "") {
    New-Item -ItemType Directory -Force (Join-Path $DataDirectory "conversations") | Out-Null
    $settings = @"
# NEXUS Hub settings v1
models_dir=$ModelsDirectory
download_dir=$ModelsDirectory
backend=cpu
threads=4
context=512
theme=dark
language=en
first_run=1
tools_enabled=0
tool_clock=0
tool_echo=0
tool_system=0
tool_max_rounds=3
tool_timeout_seconds=5
"@
    [System.IO.File]::WriteAllText(
        (Join-Path $DataDirectory "settings.ini"), $settings,
        (New-Object System.Text.UTF8Encoding($false)))
}
$env:NEXUS_HUB_DATA_DIR = $DataDirectory
$env:NEXUS_HUB_SKIP_WELCOME = "1"
$env:NEXUS_HUB_LANG = $Language
$hub = Join-Path $PSScriptRoot "..\build-phase4-final\hub\NEXUSHub.exe"
$process = Start-Process -FilePath $hub -PassThru
try {
    $deadline = [DateTime]::UtcNow.AddSeconds(20)
    while ([DateTime]::UtcNow -lt $deadline -and $process.MainWindowHandle -eq 0) {
        Start-Sleep -Milliseconds 200
        $process.Refresh()
    }
    if ($process.MainWindowHandle -eq 0) { throw "Hub window was not created" }
    $handle = $process.MainWindowHandle
    [HubCaptureNative]::MoveWindow($handle, 40, 40, $Width, $Height, $true) | Out-Null
    [HubCaptureNative]::SetForegroundWindow($handle) | Out-Null
    Start-Sleep -Seconds 2
    if ($Tab -ne "Chat") {
        $button = Find-ChildButton $handle $Tab
        if ($button -eq [IntPtr]::Zero) { throw "Navigation button not found: $Tab" }
        [HubCaptureNative]::SendMessageW($button, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Seconds 1
    }
    if ($Click -ne "") {
        $button = Find-ChildButton $handle $Click
        if ($button -eq [IntPtr]::Zero) { throw "Button not found: $Click" }
        [HubCaptureNative]::SendMessageW($button, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Seconds 1
    }

    $rect = New-Object HubCaptureNative+RECT
    [HubCaptureNative]::GetClientRect($handle, [ref]$rect) | Out-Null
    $bitmap = New-Object System.Drawing.Bitmap $rect.Right, $rect.Bottom
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $hdc = $graphics.GetHdc()
    $ok = [HubCaptureNative]::PrintWindow($handle, $hdc, 3)
    $graphics.ReleaseHdc($hdc)
    $graphics.Dispose()
    if (-not $ok) { throw "PrintWindow failed" }
    $bitmap.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    Write-Output "captured=$Output size=$($rect.Right)x$($rect.Bottom)"
}
finally {
    if (-not $process.HasExited) {
        $process.CloseMainWindow() | Out-Null
        Start-Sleep -Milliseconds 500
        if (-not $process.HasExited) { Stop-Process -Id $process.Id -Force }
    }
}
