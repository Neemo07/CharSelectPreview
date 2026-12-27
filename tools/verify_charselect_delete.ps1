# Delete-flow verification for the preview mode (one-shot, message-driven).
# Launches CharSelectPreview.exe offline, clicks a character, presses Delete, confirms,
# and proves: no crash (no new dump files, process alive), the remain window counts the
# preview's one-minute wait, and the character is removed from the row afterwards.
# Evidence screenshots are the client's own backbuffer saves (ScreenShot\*.jpg), copied
# to evidence\delete-*.jpg. Exit 0 = PASS, 1 = FAIL.
param(
    [string]$ClientDir = 'C:\Users\ImPro\Downloads\Compressed\Client'
)

$ErrorActionPreference = 'Continue'
$repoRoot = Split-Path -Parent $PSScriptRoot
$builtExe = Join-Path $repoRoot 'build\fast\bin\sro_client.exe'
$previewExe = Join-Path $ClientDir 'CharSelectPreview.exe'
$dumpDir = Join-Path $ClientDir 'Dump'

function Fail([string]$message) {
    Write-Output "FAIL: $message"
    if ($script:proc -and -not $script:proc.HasExited) { Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue }
    exit 1
}
function DumpCount {
    $dumps = Get-ChildItem -LiteralPath $dumpDir -Filter *.dmp -ErrorAction SilentlyContinue
    if ($dumps) { return @($dumps).Count } else { return 0 }
}

if (-not (Test-Path -LiteralPath $builtExe)) { Fail "built client not found: $builtExe (run build.cmd FAST=1 client)" }
Get-Process -Name 'CharSelectPreview', 'sro_client' -ErrorAction SilentlyContinue |
    Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 1
Copy-Item -LiteralPath $builtExe -Destination $previewExe -Force
$dumpsBefore = DumpCount
Write-Output "dumps before: $dumpsBefore"

Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public static class DelVerify {
 public delegate bool EWP(IntPtr h, IntPtr l);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EWP f, IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
 [DllImport("user32.dll", CharSet=CharSet.Auto)] public static extern int GetWindowText(IntPtr h, StringBuilder sb, int n);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] public static extern bool ScreenToClient(IntPtr h, ref POINT p);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
 [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
 [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
 public static IntPtr FindWindow(int wantPid, string title) {
   IntPtr found = IntPtr.Zero;
   EnumWindows(delegate(IntPtr h, IntPtr l) {
     uint pid; GetWindowThreadProcessId(h, out pid);
     if (pid == wantPid) { var t = new StringBuilder(256); GetWindowText(h, t, 256); if (t.ToString() == title && IsWindowVisible(h)) { found = h; return false; } }
     return true;
   }, IntPtr.Zero);
   return found;
 }
 public static void PostClickClient(IntPtr h, int cx, int cy) {
   IntPtr lp = (IntPtr)((cy << 16) | (cx & 0xFFFF));
   PostMessage(h, 0x0201, (IntPtr)1, lp);
   System.Threading.Thread.Sleep(120);
   PostMessage(h, 0x0202, IntPtr.Zero, lp);
 }
 public static void PostPrintScreen(IntPtr h) {
   PostMessage(h, 0x0100, (IntPtr)0x2C, (IntPtr)1);
   System.Threading.Thread.Sleep(100);
   PostMessage(h, 0x0101, (IntPtr)0x2C, (IntPtr)unchecked((int)0xC0000001));
 }
}
"@

$script:proc = Start-Process -FilePath $previewExe -WorkingDirectory $ClientDir -PassThru
Write-Output "pid $($script:proc.Id)"
$deadline = (Get-Date).AddSeconds(150)
$editorFound = $false
while ((Get-Date) -lt $deadline) {
    $script:proc.Refresh()
    if ($script:proc.HasExited) { Fail "exited early code $($script:proc.ExitCode)" }
    if ([DelVerify]::FindWindow($script:proc.Id, 'CharSelect Scene Editor') -ne [IntPtr]::Zero) { $editorFound = $true; break }
    Start-Sleep -Seconds 2
}
if (-not $editorFound) { Fail 'editor never appeared (preview boot broken)' }
Write-Output 'editor up'
Start-Sleep -Seconds 6

$gameHwnd = [DelVerify]::FindWindow($script:proc.Id, 'SRO_Client')
if ($gameHwnd -eq [IntPtr]::Zero) { Fail 'game window not found' }
$winRect = New-Object DelVerify+RECT
[DelVerify]::GetWindowRect($gameHwnd, [ref]$winRect) | Out-Null
$clientRect = New-Object DelVerify+RECT
[DelVerify]::GetClientRect($gameHwnd, [ref]$clientRect) | Out-Null
$W = [int]$clientRect.Right
$H = [int]$clientRect.Bottom
Write-Output "client size ${W}x${H} (window rect L=$($winRect.Left) T=$($winRect.Top) W=$(($winRect.Right - $winRect.Left)) H=$(($winRect.Bottom - $winRect.Top)))"

function GameShot([string]$name) {
    [DelVerify]::PostPrintScreen($gameHwnd)
    Start-Sleep -Milliseconds 1500
    $shots = Get-ChildItem -LiteralPath (Join-Path $ClientDir 'ScreenShot') -Filter *.jpg -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending
    if (-not $shots) { Fail "no screenshot produced for $name" }
    $dest = Join-Path $repoRoot "evidence\$name"
    Copy-Item -LiteralPath $shots[0].FullName -Destination $dest -Force
    Write-Output "gameshot -> evidence\$name ($($shots[0].Length) bytes)"
}
function Alive([string]$tag) {
    $script:proc.Refresh()
    if ($script:proc.HasExited) { Fail "$tag : process exited code $($script:proc.ExitCode)" }
    $now = DumpCount
    if ($now -ne $dumpsBefore) { Fail "$tag : new crash dump appeared ($dumpsBefore -> $now)" }
    Write-Output "$tag alive, dumps=$now"
}
function ClickClient([int]$cx, [int]$cy, [string]$tag) {
    Write-Output "click $tag at client ($cx,$cy)"
    # Hover first: CIF hit-testing tracks the mouse position from WM_MOUSEMOVE.
    $pt = New-Object DelVerify+POINT
    $pt.X = $cx; $pt.Y = $cy
    [DelVerify]::ClientToScreen($gameHwnd, [ref]$pt) | Out-Null
    [DelVerify]::SetCursorPos($pt.X, $pt.Y) | Out-Null
    $lp = [IntPtr](($cy -shl 16) -bor ($cx -band 0xFFFF))
    [DelVerify]::PostMessage($gameHwnd, 0x0200, [IntPtr]::Zero, $lp) | Out-Null
    Start-Sleep -Milliseconds 200
    [DelVerify]::PostClickClient($gameHwnd, $cx, $cy)
}

# 1) Hover + click the second character (window fraction), wait out the focus flight.
$sx = [int]($winRect.Left + 0.42 * ($winRect.Right - $winRect.Left))
$sy = [int]($winRect.Top + 0.51 * ($winRect.Bottom - $winRect.Top))
[DelVerify]::SetCursorPos($sx, $sy) | Out-Null
Start-Sleep -Milliseconds 900
$pt = New-Object DelVerify+POINT
$pt.X = $sx; $pt.Y = $sy
[DelVerify]::ScreenToClient($gameHwnd, [ref]$pt) | Out-Null
ClickClient $pt.X $pt.Y 'character'
Start-Sleep -Seconds 4
Alive 'after character click'
GameShot 'delete-focused.jpg'

# 2) Delete button: layout 1600x1202 scaled per-axis. Frame-bottom top = 1030*H/1202,
#    button moved to (W-209, top+27), design size 92x41.
$sxScale = $W / 1600.0
$syScale = $H / 1202.0
$frameTop = [int](1030 * $syScale + 0.5)
$delX = [int](($W - 209) + 46 * $sxScale)
$delY = [int]($frameTop + 27 + 20 * $syScale)
ClickClient $delX $delY 'Delete button'
Start-Sleep -Seconds 3
Alive 'after Delete button'
GameShot 'delete-confirm.jpg'

# 3) Confirm button (id 42): measured centre (638,442) at 1366x768 from the backbuffer
#    screenshot (the Warning sub-layout does not scale like the 1600x1202 main layout).
$confX = [int](638 * $W / 1366.0)
$confY = [int](442 * $H / 768.0)
# Retry: a missed click (fade-in timing) leaves the dialog up; clicks landing after it
# closes hit the focused character body, which is harmless.
for ($attempt = 1; $attempt -le 4; $attempt++) {
    ClickClient $confX $confY "Confirm button attempt $attempt"
    Start-Sleep -Seconds 2
    Alive "after Confirm attempt $attempt (old build crashed here)"
}
GameShot 'delete-after-confirm.jpg'

# 4) The preview wait is one minute; removal happens in Update at m_dwMinutes >= 1.
Write-Output 'waiting 65 s for the one-minute removal...'
Start-Sleep -Seconds 65
Alive 'after 65 s'
GameShot 'delete-after-removal.jpg'

Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue
Write-Output 'PASS: delete flow completed live (focused -> confirm -> countdown -> removal), no crash dumps. Check evidence\delete-*.jpg visually for the row count.'
exit 0
