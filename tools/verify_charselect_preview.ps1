# Runtime smoke test for the character-select preview mode.
# Copies the built client into the user's PK2 client folder as CharSelectPreview.exe
# (the original sro_client.exe there is never touched), launches it with the
# charselect-preview token, and proves by observation that:
#   1. the process boots offline from the PK2 set and stays alive,
#   2. its main window opens (the normal client window),
#   3. the "CharSelect Scene Editor" window appears (proof the character-select
#      screen was created: the editor is built at the end of its OnCreate),
#   4. a full-screen screenshot is saved for visual inspection.
# Exit code 0 = PASS, 1 = FAIL. The preview process is stopped at the end.
param(
    [string]$ClientDir = 'C:\Users\ImPro\Downloads\Compressed\Client',
    [int]$TimeoutSeconds = 180
)

$ErrorActionPreference = 'Continue'
$repoRoot = Split-Path -Parent $PSScriptRoot
$builtExe = Join-Path $repoRoot 'build\fast\bin\sro_client.exe'
$previewExe = Join-Path $ClientDir 'CharSelectPreview.exe'
$screenshotPath = Join-Path $repoRoot 'evidence\charselect-preview.png'

function Fail([string]$message) {
    Write-Output "FAIL: $message"
    exit 1
}

if (-not (Test-Path -LiteralPath $builtExe)) { Fail "built client not found: $builtExe (run build.cmd FAST=1 client)" }
if (-not (Test-Path -LiteralPath $ClientDir)) { Fail "client folder not found: $ClientDir" }
foreach ($pack in 'Data.pk2', 'Map.pk2', 'Media.pk2') {
    if (-not (Test-Path -LiteralPath (Join-Path $ClientDir $pack))) { Fail "missing pack in client folder: $pack" }
}

# One client at a time (the client takes the "Silkroad Client" mutex).
Get-Process -Name 'sro_client', 'CharSelectPreview' -ErrorAction SilentlyContinue |
    Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 1

Copy-Item -LiteralPath $builtExe -Destination $previewExe -Force
$builtPdb = Join-Path $repoRoot 'build\fast\bin\sro_client.pdb'
if (Test-Path -LiteralPath $builtPdb) {
    Copy-Item -LiteralPath $builtPdb -Destination (Join-Path $ClientDir 'CharSelectPreview.pdb') -Force
}
Write-Output "launched copy: $previewExe"

$proc = Start-Process -FilePath $previewExe -ArgumentList 'charselect-preview' `
    -WorkingDirectory $ClientDir -PassThru
if (-not $proc) { Fail 'Start-Process returned nothing' }
Write-Output "pid: $($proc.Id)"

Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class WindowFinder {
    public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("user32.dll", CharSet = CharSet.Auto)] public static extern int GetWindowText(IntPtr hWnd, StringBuilder lpString, int nMaxCount);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    public static string FindVisibleTitle(int pid, string wanted) {
        string found = null;
        EnumWindows(delegate(IntPtr hWnd, IntPtr lParam) {
            uint windowPid;
            GetWindowThreadProcessId(hWnd, out windowPid);
            if (windowPid == pid && IsWindowVisible(hWnd)) {
                var sb = new StringBuilder(256);
                GetWindowText(hWnd, sb, sb.Capacity);
                if (sb.ToString() == wanted) { found = sb.ToString(); return false; }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
"@

$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$editorFound = $false
while ((Get-Date) -lt $deadline) {
    $proc.Refresh()
    if ($proc.HasExited) {
        Fail "preview process exited early with code $($proc.ExitCode) (crash dump, if any, is in $ClientDir\Dump)"
    }
    $title = [WindowFinder]::FindVisibleTitle($proc.Id, 'CharSelect Scene Editor')
    if ($title) { $editorFound = $true; break }
    Start-Sleep -Seconds 2
}
if (-not $editorFound) {
    $proc.Refresh()
    Fail "editor window never appeared within ${TimeoutSeconds}s (main window title: '$($proc.MainWindowTitle)')"
}
Write-Output 'editor window found: CharSelect Scene Editor'

# Let the intro camera flight and the character fades finish, then screenshot.
Start-Sleep -Seconds 10
$proc.Refresh()
if ($proc.HasExited) { Fail "preview process exited after boot, code $($proc.ExitCode)" }
Write-Output "main window title: '$($proc.MainWindowTitle)' handle: $($proc.MainWindowHandle)"
if ($proc.MainWindowHandle -eq 0) { Fail 'main window handle is zero' }

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bitmap = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.CopyFromScreen($bounds.Left, $bounds.Top, 0, 0, $bounds.Size)
$bitmap.Save($screenshotPath, [System.Drawing.Imaging.ImageFormat]::Png)
$graphics.Dispose()
$bitmap.Dispose()
$shot = Get-Item -LiteralPath $screenshotPath
Write-Output "screenshot: $screenshotPath ($($shot.Length) bytes)"
if ($shot.Length -lt 10000) { Fail 'screenshot is suspiciously small (blank screen?)' }

# Still alive after the settle time?
$proc.Refresh()
if ($proc.HasExited) { Fail "preview process exited before finish, code $($proc.ExitCode)" }

Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
Write-Output 'PASS: preview booted offline from PK2, char-select screen + editor shown, screenshot saved.'
exit 0
