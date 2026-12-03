param(
    [Parameter(Mandatory = $true)][string]$Hub,
    [string]$WorkDirectory = "$env:TEMP\nexus-uia-verify"
)

$ErrorActionPreference = "Stop"
$failures = 0
$warnings = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) {
        Write-Host "PASS  $Name"
    } else {
        Write-Host "FAIL  $Name"
        $script:failures += 1
    }
}

Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class NexusUiaNative {
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam,
                                          IntPtr lParam);
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr hWnd, int id);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetWindowText(IntPtr hWnd, StringBuilder text,
                                           int maxCount);
}
'@

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$oldPath = $env:PATH
$env:PATH = "$(Split-Path -Parent $Hub);C:\msys64\mingw64\bin;$env:PATH"
$oldData = $env:NEXUS_HUB_DATA_DIR
$oldSkip = $env:NEXUS_HUB_SKIP_WELCOME
$oldDebug = $env:NEXUS_HUB_DEBUG
$oldLanguage = $env:NEXUS_HUB_LANG
$env:NEXUS_HUB_LANG = "en"

function Find-HubWindow([int]$ProcessId, [int]$TimeoutMs = 15000) {
    $condition = New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::ProcessIdProperty,
        $ProcessId)
    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMs)
    while ([DateTime]::UtcNow -lt $deadline) {
        $window = [System.Windows.Automation.AutomationElement]::RootElement.FindFirst(
            [System.Windows.Automation.TreeScope]::Children, $condition)
        if ($window -ne $null) {
            return $window
        }
        Start-Sleep -Milliseconds 100
    }
    return $null
}

function Find-ByAutomationId($Root, [string]$Id) {
    $condition = New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::AutomationIdProperty,
        $Id)
    return $Root.FindFirst(
        [System.Windows.Automation.TreeScope]::Descendants, $condition)
}

function Find-ByName($Root, [string]$Name) {
    $condition = New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::NameProperty,
        $Name)
    return $Root.FindFirst(
        [System.Windows.Automation.TreeScope]::Descendants, $condition)
}

$mainProcess = $null
$welcomeProcess = $null
try {
    $mainData = Join-Path $WorkDirectory "main"
    New-Item -ItemType Directory -Force $mainData | Out-Null
    $env:NEXUS_HUB_DATA_DIR = $mainData
    $env:NEXUS_HUB_SKIP_WELCOME = "1"
    $env:NEXUS_HUB_DEBUG = "1"
    $mainProcess = Start-Process -FilePath $Hub -PassThru
    $log = Join-Path $mainData "hub-startup.log"
    $deadline = [DateTime]::UtcNow.AddSeconds(20)
    while ([DateTime]::UtcNow -lt $deadline) {
        if ((Test-Path $log) -and
            ((Get-Content $log -Raw) -match "hardware: ok")) {
            break
        }
        Start-Sleep -Milliseconds 100
    }
    Start-Sleep -Seconds 6
    $mainWindow = Find-HubWindow $mainProcess.Id
    if ($mainWindow -eq $null) {
        Check "Hub window appears for UI Automation" $false
        throw "Hub window was not found"
    }
    Check "Hub window appears for UI Automation" $true
    Check "Window name is NEXUS Hub" `
        ($mainWindow.Current.Name -like "NEXUS Hub*")
    Check "Window control type" `
        ($mainWindow.Current.ControlType -eq
            [System.Windows.Automation.ControlType]::Window)
    $rect = $mainWindow.Current.BoundingRectangle
    Check "Window size at least 800x600" `
        (($rect.Width -ge 800) -and ($rect.Height -ge 600))

    $expected = @(
        @{ Id = "101"; Name = ""; Kind = "Model combo"; Enabled = $true },
        @{ Id = "102"; Name = "Browse..."; Kind = "Browse button"; Enabled = $true },
        @{ Id = "114"; Name = "Send"; Kind = "Send button"; Enabled = $false },
        @{ Id = "116"; Name = "Clear"; Kind = "Clear button"; Enabled = $true },
        @{ Id = "154"; Name = "Save Chat"; Kind = "Save button"; Enabled = $true },
        @{ Id = "157"; Name = "Chat"; Kind = "Chat navigation"; Enabled = $true },
        @{ Id = "158"; Name = "Models"; Kind = "Models navigation"; Enabled = $true },
        @{ Id = "159"; Name = "Hardware"; Kind = "Hardware navigation"; Enabled = $true },
        @{ Id = "160"; Name = "Benchmarks"; Kind = "Benchmarks navigation"; Enabled = $true },
        @{ Id = "161"; Name = "Settings"; Kind = "Settings navigation"; Enabled = $true },
        @{ Id = "162"; Name = "History"; Kind = "History navigation"; Enabled = $true },
        @{ Id = "181"; Name = "API Server"; Kind = "API navigation"; Enabled = $true }
    )
    foreach ($item in $expected) {
        $element = Find-ByAutomationId $mainWindow $item.Id
        Check "$($item.Kind) AutomationId " ($element -ne $null)
        if ($element -ne $null) {
            if ($item.Name -ne "") {
                Check "$($item.Kind) accessible name" `
                    ($element.Current.Name -eq $item.Name)
            }
            Check "$($item.Kind) enabled state" `
                ($element.Current.IsEnabled -eq $item.Enabled)
        }
    }
    $mainWindow = Find-HubWindow $mainProcess.Id
    $mainHandle = [IntPtr]$mainWindow.Current.NativeWindowHandle
    $promptHandle = [NexusUiaNative]::GetDlgItem($mainHandle, 113)
    $transcriptHandle = [NexusUiaNative]::GetDlgItem($mainHandle, 112)
    Check "Prompt HWND exists" ($promptHandle -ne [IntPtr]::Zero)
    Check "Transcript HWND exists" ($transcriptHandle -ne [IntPtr]::Zero)
    if ($promptHandle -ne [IntPtr]::Zero) {
        $nativeText = New-Object System.Text.StringBuilder 256
        [NexusUiaNative]::GetWindowText($promptHandle, $nativeText, 256) |
            Out-Null
        Check "Prompt starts empty" ($nativeText.ToString() -eq "")
        $prompt = [System.Windows.Automation.AutomationElement]::FromHandle(
            $promptHandle)
        Check "Prompt editor AutomationId 113" `
            ($prompt.Current.AutomationId -eq "113")
        Check "Prompt editor class is Edit" `
            ($prompt.Current.ClassName -eq "Edit")
        if ($prompt.Current.Name -eq "") {
            Write-Host "PASS  Prompt editor has no stale demo text in its UIA name"
        } else {
            Write-Host "WARN  Prompt editor UIA name=[$($prompt.Current.Name)] (Narrator confirmation required)"
            $script:warnings += 1
        }
    }
    if ($transcriptHandle -ne [IntPtr]::Zero) {
        $transcript = [System.Windows.Automation.AutomationElement]::FromHandle(
            $transcriptHandle)
        Check "Transcript accessible name" `
            ($transcript.Current.Name -match "CONVERSATION")
        Check "Transcript AutomationId 112" `
            ($transcript.Current.AutomationId -eq "112")
        Check "Transcript is a Document control" `
            ($transcript.Current.ControlType -eq
                [System.Windows.Automation.ControlType]::Document)
        Check "Transcript is keyboard focusable" `
            ($transcript.Current.IsKeyboardFocusable)
    }

    Write-Host "INFO  Narrator reading quality and physical DPI remain manual"

    Stop-Process -Id $mainProcess.Id -Force -ErrorAction SilentlyContinue
    $mainProcess = $null

    $welcomeData = Join-Path $WorkDirectory "welcome"
    New-Item -ItemType Directory -Force $welcomeData | Out-Null
    $env:NEXUS_HUB_DATA_DIR = $welcomeData
    Remove-Item Env:NEXUS_HUB_SKIP_WELCOME -ErrorAction SilentlyContinue
    $env:NEXUS_HUB_DEBUG = "1"
    $welcomeProcess = Start-Process -FilePath $Hub -PassThru
    Start-Sleep -Seconds 3
    $welcomeWindow = Find-HubWindow $welcomeProcess.Id
    if ($welcomeWindow -eq $null) {
        Check "Welcome dialog window appears" $false
        throw "Welcome dialog was not found"
    }
    $startLink = Find-ByAutomationId $welcomeWindow "CommandLink_1001"
    Check "Welcome Start chatting command link" ($startLink -ne $null)
    if ($startLink -ne $null) {
        Check "Welcome command link accessible name" `
            ($startLink.Current.Name -eq "Start chatting")
        Check "Welcome command link is focusable" `
            ($startLink.Current.IsKeyboardFocusable)
        $linkHandle = [IntPtr]$startLink.Current.NativeWindowHandle
        [NexusUiaNative]::PostMessage($linkHandle, 0x00F5, [IntPtr]::Zero,
                                      [IntPtr]::Zero) | Out-Null
        $deadline = [DateTime]::UtcNow.AddSeconds(10)
        while ([DateTime]::UtcNow -lt $deadline) {
            if ((Find-ByAutomationId $welcomeWindow "CommandLink_1001") -eq $null) {
                break
            }
            Start-Sleep -Milliseconds 100
        }
        Check "Welcome command link dismisses dialog" `
            ((Find-ByAutomationId $welcomeWindow "CommandLink_1001") -eq $null)
        Check "Hub is alive after welcome" (-not $welcomeProcess.HasExited)
        $settings = Join-Path $welcomeData "settings.ini"
        Check "Welcome marks first run complete" `
            ((Test-Path $settings) -and
             ((Get-Content $settings -Raw) -match "first_run=1"))
    }
}
catch {
    Write-Host "ERROR $($_.Exception.Message)"
    $script:failures += 1
}
finally {
    if ($mainProcess -ne $null) {
        Stop-Process -Id $mainProcess.Id -Force -ErrorAction SilentlyContinue
    }
    if ($welcomeProcess -ne $null) {
        Stop-Process -Id $welcomeProcess.Id -Force -ErrorAction SilentlyContinue
    }
    $env:PATH = $oldPath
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
    if ($oldLanguage -eq $null) {
        Remove-Item Env:NEXUS_HUB_LANG -ErrorAction SilentlyContinue
    } else {
        $env:NEXUS_HUB_LANG = $oldLanguage
    }
    Remove-Item -Recurse -Force $WorkDirectory -ErrorAction SilentlyContinue
}

if ($failures -ne 0) {
    Write-Host "UIA VERIFICATION FAILED ($failures)"
    exit 1
}
if ($warnings -ne 0) {
    Write-Host "UIA VERIFICATION PASSED WITH $warnings WARNING(S) (Narrator quality manual)"
} else {
    Write-Host "UIA VERIFICATION PASSED (tree/name/ID/dialog; Narrator quality manual)"
}
exit 0
