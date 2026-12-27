# Dummy-creation + deleting-camera verification for the preview mode (one-shot).
# Flow: focus a character -> Delete -> Confirm -> Cancel back to row -> click the
# kneeling (deleting) character and screenshot the camera flight (short arc, no spin)
# -> wait out the one-minute removal -> Create -> race idol -> type a name -> name
# check -> create -> back on the row with the new dummy. Asserts: process alive and
# no new crash dumps at every step. Evidence: the client's own backbuffer screenshots
# in evidence\create-*.jpg (check them visually: flight frames + final row count).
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
public static class CreateVerify {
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
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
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
 [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
 public static void SendKey(char ch) {
   // Real key events (posted WM_CHAR never reaches the CIF edit's key-state polling).
   byte vk = (byte)char.ToUpper(ch);
   byte scan = (byte)MapVirtualKey((uint)vk, 0);
   keybd_event(vk, scan, 0, UIntPtr.Zero);
   System.Threading.Thread.Sleep(60);
   keybd_event(vk, scan, 2, UIntPtr.Zero);
   System.Threading.Thread.Sleep(60);
 }
 [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint mapType);
}
"@

$script:proc = Start-Process -FilePath $previewExe -WorkingDirectory $ClientDir -PassThru
Write-Output "pid $($script:proc.Id)"
$deadline = (Get-Date).AddSeconds(150)
$editorFound = $false
while ((Get-Date) -lt $deadline) {
    $script:proc.Refresh()
    if ($script:proc.HasExited) { Fail "exited early code $($script:proc.ExitCode)" }
    if ([CreateVerify]::FindWindow($script:proc.Id, 'CharSelect Scene Editor') -ne [IntPtr]::Zero) { $editorFound = $true; break }
    Start-Sleep -Seconds 2
}
if (-not $editorFound) { Fail 'editor never appeared (preview boot broken)' }
Write-Output 'editor up'
Start-Sleep -Seconds 6

$gameHwnd = [CreateVerify]::FindWindow($script:proc.Id, 'SRO_Client')
if ($gameHwnd -eq [IntPtr]::Zero) { Fail 'game window not found' }
$winRect = New-Object CreateVerify+RECT
[CreateVerify]::GetWindowRect($gameHwnd, [ref]$winRect) | Out-Null
$clientRect = New-Object CreateVerify+RECT
[CreateVerify]::GetClientRect($gameHwnd, [ref]$clientRect) | Out-Null
$W = [int]$clientRect.Right
$H = [int]$clientRect.Bottom
$sxScale = $W / 1600.0
$syScale = $H / 1202.0
$frameTop = [int](1030 * $syScale + 0.5)
Write-Output "client ${W}x${H} frameTop=$frameTop"

function GameShot([string]$name) {
    [CreateVerify]::PostPrintScreen($gameHwnd)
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
function HoverClickClient([int]$cx, [int]$cy, [string]$tag) {
    Write-Output "click $tag at client ($cx,$cy)"
    $pt = New-Object CreateVerify+POINT
    $pt.X = $cx; $pt.Y = $cy
    [CreateVerify]::ClientToScreen($gameHwnd, [ref]$pt) | Out-Null
    [CreateVerify]::SetCursorPos($pt.X, $pt.Y) | Out-Null
    $lp = [IntPtr](($cy -shl 16) -bor ($cx -band 0xFFFF))
    [CreateVerify]::PostMessage($gameHwnd, 0x0200, [IntPtr]::Zero, $lp) | Out-Null
    Start-Sleep -Milliseconds 250
    [CreateVerify]::PostClickClient($gameHwnd, $cx, $cy)
}
function HoverClickWindowFrac([double]$fx, [double]$fy, [string]$tag) {
    $sx = [int]($winRect.Left + $fx * ($winRect.Right - $winRect.Left))
    $sy = [int]($winRect.Top + $fy * ($winRect.Bottom - $winRect.Top))
    Write-Output "hover $tag screen ($sx,$sy)"
    [CreateVerify]::SetCursorPos($sx, $sy) | Out-Null
    Start-Sleep -Milliseconds 900
    $pt = New-Object CreateVerify+POINT
    $pt.X = $sx; $pt.Y = $sy
    [CreateVerify]::ScreenToClient($gameHwnd, [ref]$pt) | Out-Null
    HoverClickClient $pt.X $pt.Y $tag
}
# Bottom-frame button centres (select screen): Create=x, Back/Cancel=x+104, Delete/Restore=x, Start=x-104.
$btnY = [int]($frameTop + 27 + 20 * $syScale)
$btnCreateX = [int](($W - 209) + 46 * $sxScale)
$btnDeleteX = $btnCreateX
$btnCancelX = [int](($W - 209) + 104 + 46 * $sxScale)

# --- A: focus second character, start its deletion (camera-flight evidence follows) ---
HoverClickWindowFrac 0.42 0.51 'character'
Start-Sleep -Seconds 4
Alive 'after character click'
HoverClickClient $btnDeleteX $btnY 'Delete button'
Start-Sleep -Seconds 3
Alive 'after Delete button'
GameShot 'create-confirm.jpg'
$confirmAt = Get-Date
HoverClickClient 638 442 'Confirm button'
Start-Sleep -Seconds 2
HoverClickClient 638 442 'Confirm retry'
Start-Sleep -Seconds 3
Alive 'after Confirm'
GameShot 'create-deleting.jpg'

# --- B: back to row, click the kneeling character, watch the camera flight ---
HoverClickClient $btnCancelX $btnY 'Cancel button (focused view)'
Start-Sleep -Seconds 3
Alive 'after Cancel to row'
GameShot 'create-row-kneeling.jpg'
HoverClickWindowFrac 0.42 0.51 'kneeling character'
Start-Sleep -Milliseconds 500
GameShot 'create-flight-early.jpg'
Start-Sleep -Seconds 2
GameShot 'create-flight-late.jpg'
Alive 'after kneeling-char click'

# --- C: wait out the one-minute removal ---
$remain = 65 - [int]((Get-Date) - $confirmAt).TotalSeconds
if ($remain -gt 0) { Write-Output "waiting ${remain}s for removal..."; Start-Sleep -Seconds $remain }
Alive 'after removal wait'
GameShot 'create-after-removal.jpg'

# --- D: Create -> race idols -> Europe idol ---
HoverClickClient $btnCreateX $btnY 'Create button'
Start-Sleep -Seconds 7
Alive 'race view'
GameShot 'create-race.jpg'
HoverClickWindowFrac 0.33 0.41 'Europe idol'
Start-Sleep -Seconds 6
Alive 'create screen'
GameShot 'create-screen.jpg'

# --- E: name edit (measured centre 239,268 at 1366x768 from the backbuffer shot) ---
$nameX = [int](239 * $W / 1366.0)
$nameY = [int](268 * $H / 768.0)
HoverClickClient $nameX $nameY 'name edit'
[CreateVerify]::SetForegroundWindow($gameHwnd) | Out-Null
Start-Sleep -Milliseconds 600
foreach ($ch in 'TestHero'.ToCharArray()) {
    [CreateVerify]::SendKey($ch)
}
Start-Sleep -Milliseconds 500
GameShot 'create-name.jpg'

# --- F: name check button (measured centre 267,296 at 1366x768) ---
$checkX = [int](267 * $W / 1366.0)
$checkY = [int](296 * $H / 768.0)
HoverClickClient $checkX $checkY 'name check button'
Start-Sleep -Seconds 2
Alive 'after name check'
GameShot 'create-namecheck.jpg'
Start-Sleep -Seconds 1

# --- G: Create button -> confirmation dialog -> OK -> back on the row ---
HoverClickClient $btnCreateX $btnY 'Create (create screen)'
Start-Sleep -Seconds 2
Alive 'create confirmation'
GameShot 'create-dialog.jpg'
# Dialog Create button measured centre (605,405) at 1366x768.
HoverClickClient ([int](605 * $W / 1366.0)) ([int](405 * $H / 768.0)) 'dialog Create'
Start-Sleep -Seconds 8
Alive 'after create OK (leave + process switch)'
GameShot 'create-final.jpg'

# --- H: delete one (frees a slot), Create again: the race view must show box + idols
#        in this SECOND select instance (regression: applied-model cache across the
#        create child-process switch made PlaceSceneModel skip the load). ---
HoverClickWindowFrac 0.42 0.51 'character (phase H)'
Start-Sleep -Seconds 4
Alive 'phase H focused'
HoverClickClient $btnDeleteX $btnY 'Delete button (phase H)'
Start-Sleep -Seconds 3
for ($attempt = 1; $attempt -le 3; $attempt++) {
    HoverClickClient 638 442 "Confirm button (phase H) attempt $attempt"
    Start-Sleep -Seconds 2
}
Alive 'phase H after confirm'
Write-Output 'waiting 65 s for the phase-H removal...'
Start-Sleep -Seconds 65
Alive 'phase H after removal'
HoverClickClient $btnCreateX $btnY 'Create button (phase H)'
Start-Sleep -Seconds 8
Alive 'phase H race view'
GameShot 'create-race2.jpg'

Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue
Write-Output 'PASS: create flow + deleting-camera flight + second race view completed live, no crash dumps. Check evidence\create-*.jpg visually (flight arc, named dummy in final row, box+idols in race2).'
exit 0
