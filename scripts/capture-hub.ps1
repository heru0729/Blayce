param(
    [string]$Output = "$PSScriptRoot\..\docs\ui-redesign\final\hub-chat.png",
    [string]$DataDirectory = "$env:TEMP\nexus-hub-capture",
    [int]$Width = 1320,
    [int]$Height = 860,
    [string]$Tab = "Chat",
    [int]$TabId = 0,
    [string]$Click = "",
    [string]$ModelsDirectory = "",
    [string]$Language = "en",
    [ValidateSet("dark", "light")]
    [string]$Theme = "dark",
    [switch]$SeedChat,
    [switch]$CollapseSidebar,
    [switch]$ShowModelMenu,
    [string]$ModelSearch = "",
    [string]$Prompt = "",
    [int]$DelayMs = 1200,
    [switch]$DesktopCapture,
    [switch]$AttachFile,
    [switch]$DropFile,
    [switch]$StopAfter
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
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hwnd, int x, int y, int w, int h, bool repaint);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc proc, IntPtr lparam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr hwnd, StringBuilder text, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr hwnd, StringBuilder text, int max);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr parent, int id);
    [DllImport("kernel32.dll")] public static extern IntPtr GlobalAlloc(uint flags, UIntPtr bytes);
    [DllImport("kernel32.dll")] public static extern IntPtr GlobalLock(IntPtr memory);
    [DllImport("kernel32.dll")] public static extern bool GlobalUnlock(IntPtr memory);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct DROPFILES { public uint pFiles; public int x; public int y; public int fNC; public int fWide; }
    public static bool DropFile(IntPtr hwnd, string path) {
        byte[] bytes = Encoding.Unicode.GetBytes(path + "\0\0");
        int size = 20 + bytes.Length;
        IntPtr memory = GlobalAlloc(0x42, (UIntPtr)size);
        if (memory == IntPtr.Zero) { return false; }
        IntPtr pointer = GlobalLock(memory);
        DROPFILES files = new DROPFILES();
        files.pFiles = 20;
        files.fWide = 1;
        Marshal.StructureToPtr(files, pointer, false);
        Marshal.Copy(bytes, 0, IntPtr.Add(pointer, 20), bytes.Length);
        GlobalUnlock(memory);
        return PostMessageW(hwnd, 0x0233, memory, IntPtr.Zero);
    }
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
New-Item -ItemType Directory -Force (Join-Path $DataDirectory "conversations") | Out-Null
if ($SeedChat) {
    $transcript = @"
You: Summarize the design review notes.
NEXUS: The review converges on three points.

1. Keep the surface quiet. Use one background across the window.
2. Let the conversation and the composer carry the screen.
3. Move rare actions into a drawer or a menu.

This reply is stored locally. No request leaves this PC.
"@
    [System.IO.File]::WriteAllText(
        (Join-Path $DataDirectory "conversations\last-chat.txt"),
        $transcript, (New-Object System.Text.UTF8Encoding($false)))
    [System.IO.File]::WriteAllText(
        (Join-Path $DataDirectory "conversations\20261205-140000.txt"),
        $transcript, (New-Object System.Text.UTF8Encoding($false)))
    [System.IO.File]::WriteAllText(
        (Join-Path $DataDirectory "conversations\20261204-093000.txt"),
        $transcript, (New-Object System.Text.UTF8Encoding($false)))
}
$settingsLines = @(
    "# NEXUS Hub settings v1",
    "backend=cpu",
    "threads=4",
    "context=512",
    "theme=$Theme",
    "language=$Language",
    "first_run=1",
    "tools_enabled=0",
    "tool_clock=0",
    "tool_echo=0",
    "tool_system=0",
    "tool_max_rounds=3",
    "tool_timeout_seconds=5"
)
if ($ModelsDirectory -ne "") {
    $settingsLines += "models_dir=$ModelsDirectory"
    $settingsLines += "download_dir=$ModelsDirectory"
}
[System.IO.File]::WriteAllText(
    (Join-Path $DataDirectory "settings.ini"),
    ($settingsLines -join "`r`n") + "`r`n",
    (New-Object System.Text.UTF8Encoding($false)))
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
    if ($TabId -ne 0) {
        $button = [HubCaptureNative]::GetDlgItem($handle, $TabId)
        if ($button -eq [IntPtr]::Zero) { throw "Navigation control not found: $TabId" }
        [HubCaptureNative]::SendMessageW($button, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Seconds 1
    } elseif ($Tab -ne "Chat") {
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

    if ($AttachFile) {
        $attach = Find-ChildButton $handle "Attach"
        if ($attach -ne [IntPtr]::Zero) {
            [HubCaptureNative]::SendMessageW($attach, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            Start-Sleep -Milliseconds 400
            $scroll = [HubCaptureNative]::GetDlgItem($handle, 252)
            $scrollRect = New-Object HubCaptureNative+RECT
            [HubCaptureNative]::GetClientRect($scroll, [ref]$scrollRect) | Out-Null
            $rowY = $scrollRect.Bottom - 100 - 10 + 20
            $point = [IntPtr](($rowY -shl 16) -bor 100)
            [HubCaptureNative]::PostMessageW($scroll, 0x0201, [IntPtr]1, $point) | Out-Null
            Start-Sleep -Milliseconds 1000
            $dialog = [HubCaptureNative]::FindWindowW("#32770", $null)
            if ($dialog -ne [IntPtr]::Zero) {
                [HubCaptureNative]::SetForegroundWindow($dialog) | Out-Null
                Start-Sleep -Milliseconds 200
            }
            $sample = Join-Path $env:TEMP "nexus-attachment.txt"
            [System.IO.File]::WriteAllText(
                $sample,
                "NEXUS attachment sample.`r`nThis text is local and was selected from the composer.`r`n",
                (New-Object System.Text.UTF8Encoding($false)))
            Add-Type -AssemblyName System.Windows.Forms
            [System.Windows.Forms.SendKeys]::SendWait("^a")
            Start-Sleep -Milliseconds 150
            [System.Windows.Forms.SendKeys]::SendWait($sample)
            Start-Sleep -Milliseconds 150
            [System.Windows.Forms.SendKeys]::SendWait("{ENTER}")
            Start-Sleep -Milliseconds 900
        }
    }
    if ($DropFile) {
        $sample = Join-Path $env:TEMP "nexus-dropped-file.txt"
        [System.IO.File]::WriteAllText(
            $sample,
            "NEXUS dropped attachment.`r`nThis file was attached by drag and drop.`r`n",
            (New-Object System.Text.UTF8Encoding($false)))
        [HubCaptureNative]::DropFile($handle, $sample) | Out-Null
        Start-Sleep -Milliseconds 1200
    }
    if ($CollapseSidebar) {
        $toggle = [HubCaptureNative]::GetDlgItem($handle, 167)
        if ($toggle -ne [IntPtr]::Zero) {
            [HubCaptureNative]::SendMessageW($toggle, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            Start-Sleep -Milliseconds 800
        }
    }
    if ($Prompt -ne "") {
        $promptControl = [HubCaptureNative]::GetDlgItem($handle, 113)
        $send = [HubCaptureNative]::GetDlgItem($handle, 114)
        if ($promptControl -ne [IntPtr]::Zero -and $send -ne [IntPtr]::Zero) {
            $pointer = [System.Runtime.InteropServices.Marshal]::StringToHGlobalUni($Prompt)
            [HubCaptureNative]::SendMessageW($promptControl, 0x000C, [IntPtr]::Zero, $pointer) | Out-Null
            [System.Runtime.InteropServices.Marshal]::FreeHGlobal($pointer)
            [HubCaptureNative]::SendMessageW($send, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            Start-Sleep -Milliseconds $DelayMs
        }
    }
    if ($StopAfter) {
        $stop = [HubCaptureNative]::GetDlgItem($handle, 115)
        if ($stop -ne [IntPtr]::Zero) {
            [HubCaptureNative]::SendMessageW($stop, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            Start-Sleep -Milliseconds 2500
        }
    }
    if ($ShowModelMenu) {
        $modelButton = [HubCaptureNative]::GetDlgItem($handle, 256)
        if ($modelButton -ne [IntPtr]::Zero) {
            [HubCaptureNative]::SendMessageW($modelButton, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            Start-Sleep -Milliseconds 700
        }
    }
    if ($ModelSearch -ne "") {
        $scroll = [HubCaptureNative]::GetDlgItem($handle, 252)
        if ($scroll -ne [IntPtr]::Zero) {
            foreach ($character in $ModelSearch.ToCharArray()) {
                [HubCaptureNative]::PostMessageW($scroll, 0x0102, [IntPtr][int][char]$character, [IntPtr]::Zero) | Out-Null
            }
            Start-Sleep -Milliseconds 500
        }
    }

    $rect = New-Object HubCaptureNative+RECT
    if ($DesktopCapture) {
        [HubCaptureNative]::SetWindowPos($handle, [IntPtr](-1), 0, 0, 0, 0, 0x43) | Out-Null
        [HubCaptureNative]::SetForegroundWindow($handle) | Out-Null
        Start-Sleep -Milliseconds 300
        [HubCaptureNative]::GetWindowRect($handle, [ref]$rect) | Out-Null
    } else {
        [HubCaptureNative]::GetClientRect($handle, [ref]$rect) | Out-Null
    }
    $width = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top
    $bitmap = New-Object System.Drawing.Bitmap $width, $height
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    if ($DesktopCapture) {
        $graphics.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bitmap.Size)
        $ok = $true
    } else {
        $hdc = $graphics.GetHdc()
        $ok = [HubCaptureNative]::PrintWindow($handle, $hdc, 3)
        $graphics.ReleaseHdc($hdc)
    }
    $graphics.Dispose()
    if (-not $ok) { throw "Capture failed" }
    $bitmap.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    if ($DesktopCapture) {
        [HubCaptureNative]::SetWindowPos($handle, [IntPtr](-2), 0, 0, 0, 0, 0x43) | Out-Null
    }
    Write-Output "captured=$Output size=${width}x${height}"
}
finally {
    if (-not $process.HasExited) {
        $process.CloseMainWindow() | Out-Null
        Start-Sleep -Milliseconds 500
        if (-not $process.HasExited) { Stop-Process -Id $process.Id -Force }
    }
}
