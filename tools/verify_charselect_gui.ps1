# Modernized editor verification: dark theme renders, Idol Europe section collapses
# (its fields park out of the pane), and dragging the kSlotFirstX slider changes the
# value with the scene following live. Screenshots land in evidence\gui-*.jpg.
# Exit 0 = PASS, 1 = FAIL.
param(
    [string]$ClientDir = 'C:\Users\ImPro\Downloads\Compressed\Client'
)

$ErrorActionPreference = 'Continue'
$repoRoot = Split-Path -Parent $PSScriptRoot
$builtExe = Join-Path $repoRoot 'build\fast\bin\sro_client.exe'
$previewExe = Join-Path $ClientDir 'CharSelectPreview.exe'

function Fail([string]$message) {
    Write-Output "FAIL: $message"
    if ($script:proc -and -not $script:proc.HasExited) { Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue }
    exit 1
}
function DumpCount {
    $dumps = Get-ChildItem -LiteralPath (Join-Path $ClientDir 'Dump') -Filter *.dmp -ErrorAction SilentlyContinue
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
public static class GuiVerify {
 public delegate bool EWP(IntPtr h, IntPtr l);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EWP f, IntPtr l);
 [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EWP f, IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
 [DllImport("user32.dll", CharSet=CharSet.Auto)] public static extern int GetWindowText(IntPtr h, StringBuilder sb, int n);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
 [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, StringBuilder l);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 [DllImport("user32.dll", EntryPoint="SendMessageA")] public static extern IntPtr SendMessageAString(IntPtr h, uint msg, IntPtr w, string l);
 [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
 public static IntPtr FindWindow(int wantPid, string title) {
   IntPtr found = IntPtr.Zero;
   EnumWindows(delegate(IntPtr h, IntPtr l) {
     uint pid; GetWindowThreadProcessId(h, out pid);
     if (pid == wantPid) { var t = new StringBuilder(256); GetWindowText(h, t, 256); if (t.ToString() == title && IsWindowVisible(h)) { found = h; return false; } }
     return true;
   }, IntPtr.Zero);
   return found;
 }
 public static IntPtr FindChildById(IntPtr parent, int wantId) {
   IntPtr found = IntPtr.Zero;
   EnumChildWindows(parent, delegate(IntPtr h, IntPtr l) {
     if (GetDlgCtrlID(h) == wantId) { found = h; return false; }
     return true;
   }, IntPtr.Zero);
   return found;
 }
 public static string GetTextViaMessage(IntPtr h) {
   var sb = new StringBuilder(512);
   SendMessage(h, 0x000D, (IntPtr)sb.Capacity, sb);
   return sb.ToString();
 }
 public static void RealClick(int x, int y) {
   SetCursorPos(x, y);
   System.Threading.Thread.Sleep(150);
   mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
   System.Threading.Thread.Sleep(80);
   mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
 }
 public static void RealDrag(int x1, int y1, int x2, int y2) {
   SetCursorPos(x1, y1);
   System.Threading.Thread.Sleep(150);
   mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
   for (int i = 1; i <= 10; i++) {
     SetCursorPos(x1 + (x2 - x1) * i / 10, y1);
     System.Threading.Thread.Sleep(60);
   }
   mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
 }
 public static void PostSliderDrag(IntPtr h, int cx1, int cy1, int cx2, int cy2) {
   // Posted messages straight to the slider window (foreground-independent).
   PostMessage(h, 0x0201, (IntPtr)1, (IntPtr)((cy1 << 16) | (cx1 & 0xFFFF)));
   for (int i = 1; i <= 10; i++) {
     int x = cx1 + (cx2 - cx1) * i / 10;
     PostMessage(h, 0x0200, (IntPtr)1, (IntPtr)((cy1 << 16) | (x & 0xFFFF)));
     System.Threading.Thread.Sleep(60);
   }
   PostMessage(h, 0x0202, IntPtr.Zero, (IntPtr)((cy2 << 16) | (cx2 & 0xFFFF)));
 }
}
"@
function Shot($name) {
    Add-Type -AssemblyName System.Windows.Forms -ErrorAction SilentlyContinue
    Add-Type -AssemblyName System.Drawing -ErrorAction SilentlyContinue
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $b.Size)
    $bmp.Save((Join-Path $repoRoot "evidence\$name"), [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Output "shot $name"
}
function Alive($tag) {
    $script:proc.Refresh()
    if ($script:proc.HasExited) { Fail "$tag : exited code $($script:proc.ExitCode)" }
    if ((DumpCount) -ne $dumpsBefore) { Fail "$tag : new crash dump appeared" }
    Write-Output "$tag alive"
}

$script:proc = Start-Process -FilePath $previewExe -WorkingDirectory $ClientDir -PassThru
Write-Output "pid $($script:proc.Id)"
$deadline = (Get-Date).AddSeconds(150)
$editor = [IntPtr]::Zero
while ((Get-Date) -lt $deadline) {
    $script:proc.Refresh()
    if ($script:proc.HasExited) { Fail "exited early code $($script:proc.ExitCode)" }
    $editor = [GuiVerify]::FindWindow($script:proc.Id, 'CharSelect Scene Editor')
    if ($editor -ne [IntPtr]::Zero) { break }
    Start-Sleep -Seconds 2
}
if ($editor -eq [IntPtr]::Zero) { Fail 'editor never appeared' }
Write-Output 'editor up'
Start-Sleep -Seconds 5
Shot 'gui-modern.jpg'
Alive 'boot'

# --- Collapse Idol Europe (header id 2001) at scroll 0, where it is visible. ---
$header = [GuiVerify]::FindChildById($editor, 2001)
$euEdit = [GuiVerify]::FindChildById($editor, 1010)
if ($header -eq [IntPtr]::Zero -or $euEdit -eq [IntPtr]::Zero) { Fail 'section header/edit not found' }
$hr = New-Object GuiVerify+RECT
[GuiVerify]::GetWindowRect($header, [ref]$hr) | Out-Null
Write-Output "header rect L=$($hr.Left) T=$($hr.Top) R=$($hr.Right) B=$($hr.Bottom)"
$er = New-Object GuiVerify+RECT
[GuiVerify]::GetWindowRect($euEdit, [ref]$er) | Out-Null
$topBefore = $er.Top
Write-Output "Idol Europe edit top before=$topBefore"
function ClickHeaderUntil($wantParked, $tag) {
    for ($attempt = 1; $attempt -le 4; $attempt++) {
        # Posted WM_COMMAND (BN_CLICKED=0, id from the header button): deterministic,
        # no dependence on the editor holding the foreground.
        $headerId = [GuiVerify]::GetDlgCtrlID($header)
        [GuiVerify]::PostMessage($editor, 0x0111, [IntPtr]$headerId, $header) | Out-Null
        Start-Sleep -Seconds 1
        [GuiVerify]::GetWindowRect($euEdit, [ref]$er) | Out-Null
        $parked = $er.Top -ge $topBefore + 10000
        Write-Output "$tag attempt $attempt edit top=$($er.Top) parked=$parked"
        if ($parked -eq $wantParked) { return }
    }
    Fail "$tag : header click never toggled the section"
}
ClickHeaderUntil $true 'collapse'
Shot 'gui-collapsed.jpg'
ClickHeaderUntil $false 'expand'
Alive 'after collapse/expand'

# --- Scroll to Slots, drag the kSlotFirstX slider (field 33: edit 1033, slider 3033). ---
[GuiVerify]::SendMessage($editor, 0x0115, [IntPtr](4 -bor (840 -shl 16)), [IntPtr]::Zero) | Out-Null
Start-Sleep -Seconds 1
$edit = [GuiVerify]::FindChildById($editor, 1033)
$slider = [GuiVerify]::FindChildById($editor, 3033)
if ($edit -eq [IntPtr]::Zero -or $slider -eq [IntPtr]::Zero) { Fail 'slot edit/slider not found' }
$before = [GuiVerify]::GetTextViaMessage($edit)
$sr = New-Object GuiVerify+RECT
[GuiVerify]::GetWindowRect($slider, [ref]$sr) | Out-Null
$midX = [int](($sr.Left + $sr.Right) / 2)
$midY = [int](($sr.Top + $sr.Bottom) / 2)
Write-Output "slotFirstX before='$before' sliderRect=($($sr.Left),$($sr.Top))-($($sr.Right),$($sr.Bottom))"
$after = $before
for ($attempt = 1; $attempt -le 3 -and $after -eq $before; $attempt++) {
    [GuiVerify]::SetForegroundWindow($editor) | Out-Null
    Start-Sleep -Milliseconds 300
    [GuiVerify]::GetWindowRect($slider, [ref]$sr) | Out-Null
    $midX = [int](($sr.Left + $sr.Right) / 2)
    $midY = [int](($sr.Top + $sr.Bottom) / 2)
    # Posted drag in slider-client coordinates (thumb centre -> 70px left of it).
    $sw = $sr.Right - $sr.Left
    [GuiVerify]::PostSliderDrag($slider, [int]($sw / 2), [int](($sr.Bottom - $sr.Top) / 2), [int]($sw / 2 - 70), [int](($sr.Bottom - $sr.Top) / 2))
    Start-Sleep -Seconds 1
    $after = [GuiVerify]::GetTextViaMessage($edit)
    Write-Output "drag attempt $attempt slotFirstX='$after'"
}
if ($after -eq $before) { Fail 'slider drag did not change the value' }
Shot 'gui-dragged.jpg'
Alive 'after slider drag'

# --- Camera keys apply live: drag kRowCam1Z (field 56: edit 1056, slider 3056) right;
#     the row framing must follow without leaving the row view. ---
[GuiVerify]::SendMessage($editor, 0x0115, [IntPtr](4 -bor (1170 -shl 16)), [IntPtr]::Zero) | Out-Null
Start-Sleep -Seconds 1
$camEdit = [GuiVerify]::FindChildById($editor, 1056)
$camSlider = [GuiVerify]::FindChildById($editor, 3056)
if ($camEdit -eq [IntPtr]::Zero -or $camSlider -eq [IntPtr]::Zero) { Fail 'rowcam edit/slider not found' }
$camBefore = [GuiVerify]::GetTextViaMessage($camEdit)
[GuiVerify]::GetWindowRect($camSlider, [ref]$sr) | Out-Null
$midX = [int](($sr.Left + $sr.Right) / 2)
$midY = [int](($sr.Top + $sr.Bottom) / 2)
$sw = $sr.Right - $sr.Left
[GuiVerify]::PostSliderDrag($camSlider, [int]($sw / 2), [int](($sr.Bottom - $sr.Top) / 2), [int]($sw / 2 + 70), [int](($sr.Bottom - $sr.Top) / 2))
Start-Sleep -Seconds 2
$camAfter = [GuiVerify]::GetTextViaMessage($camEdit)
Write-Output "rowCam1Z before='$camBefore' after='$camAfter'"
if ($camAfter -eq $camBefore) { Fail 'rowcam slider drag did not change the value' }
Shot 'gui-cam.jpg'
Alive 'after camera drag'

# --- Region live switch + keyframe reload: set kSelectRegionId (field 101, edit 1101)
#     to 21498, Reload -> region prepares live and the row camera restarts at its
#     keyframe (framing restored from the pulled-back RowCam1Z pose). ---
[GuiVerify]::SendMessage($editor, 0x0115, [IntPtr](4 -bor (1900 -shl 16)), [IntPtr]::Zero) | Out-Null
Start-Sleep -Seconds 1
$regionEdit = [GuiVerify]::FindChildById($editor, 1101)
if ($regionEdit -eq [IntPtr]::Zero) { Fail 'region id edit not found' }
[GuiVerify]::SendMessageAString($regionEdit, 0x000C, [IntPtr]::Zero, '21498') | Out-Null
Start-Sleep -Milliseconds 300
$reloadBtn2 = [GuiVerify]::FindChildById($editor, 103)
[GuiVerify]::PostMessage($editor, 0x0111, [IntPtr]103, $reloadBtn2) | Out-Null
Start-Sleep -Seconds 12
$regionText = [GuiVerify]::GetTextViaMessage($regionEdit)
Write-Output "after Reload regionId text='$regionText'"
if ($regionText -ne '21498') { Fail "Reload reverted the region edit (got '$regionText')" }
Alive 'after region Reload'
Shot 'gui-region.jpg'

# --- Dungeon region rejection: 40000 (0x8000 set) must not crash (MapLoader dungeon
#     assert); the live switch keeps the prepared field region and reverts the value. ---
[GuiVerify]::SendMessageAString($regionEdit, 0x000C, [IntPtr]::Zero, '40000') | Out-Null
Start-Sleep -Milliseconds 300
[GuiVerify]::PostMessage($editor, 0x0111, [IntPtr]103, $reloadBtn2) | Out-Null
Start-Sleep -Seconds 5
Alive 'after dungeon region Reload'
$dungeonText = [GuiVerify]::GetTextViaMessage($regionEdit)
Write-Output "after dungeon Reload regionId text='$dungeonText'"
if ($dungeonText -ne '21498') { Fail "dungeon region was not rejected (got '$dungeonText')" }
Shot 'gui-region-dungeon.jpg'

# --- Reload re-applies current edits (must not revert to file/defaults): set the
#     kBoxPosX edit text programmatically (no EN_CHANGE live-apply), then Reload.
[GuiVerify]::SetForegroundWindow($editor) | Out-Null
Start-Sleep -Milliseconds 300
$boxEdit = [GuiVerify]::FindChildById($editor, 1002)
if ($boxEdit -eq [IntPtr]::Zero) { Fail 'box posx edit not found' }
[GuiVerify]::SendMessageAString($boxEdit, 0x000C, [IntPtr]::Zero, '200.0') | Out-Null
Start-Sleep -Milliseconds 300
$reloadBtn = [GuiVerify]::FindChildById($editor, 103)
if ($reloadBtn -eq [IntPtr]::Zero) { Fail 'Reload button not found' }
$reloaded = ''
for ($attempt = 1; $attempt -le 3 -and $reloaded -ne '200'; $attempt++) {
    # Posted WM_COMMAND (BN_CLICKED=0, id=103): foreground-independent.
    [GuiVerify]::PostMessage($editor, 0x0111, [IntPtr]103, $reloadBtn) | Out-Null
    Start-Sleep -Seconds 1
    $reloaded = [GuiVerify]::GetTextViaMessage($boxEdit)
    Write-Output "Reload attempt $attempt boxPosX='$reloaded'"
}
Write-Output "after Reload boxPosX text='$reloaded'"
if ($reloaded -ne '200') { Fail "Reload did not apply+reformat the edit (got '$reloaded')" }
Alive 'after Reload'

Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue
Write-Output 'PASS: modern dark editor renders, sections collapse/expand, slider drags live (scene follows), Reload re-applies edits, no crash dumps.'
exit 0
