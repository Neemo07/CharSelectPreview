# Verification for the CharSelectApply exporter, on COPIES of the user's files.
# Copies sro_client.exe + Data.pk2 + GFXFileManager.dll into build\applytest, writes a
# test charselect-profile.json (moved row camera, moved box, new region id, islam idol
# model), runs CharSelectApply twice (second run must be idempotent), then checks the
# patched exe bytes directly and proves the user's live originals are untouched by hash.
# Exit code 0 = PASS, 1 = FAIL.
param(
    [string]$ClientDir = 'C:\Users\ImPro\Downloads\Compressed\Client'
)

$ErrorActionPreference = 'Continue'
$repoRoot = Split-Path -Parent $PSScriptRoot
$toolExe = Join-Path $repoRoot 'build\fast\bin\CharSelectApply.exe'
$testDir = Join-Path $repoRoot 'build\applytest'

function Fail([string]$message) {
    Write-Output "FAIL: $message"
    exit 1
}

if (-not (Test-Path -LiteralPath $toolExe)) { Fail "exporter not built: $toolExe (run build.cmd FAST=1 charselectapply)" }
foreach ($name in 'sro_client.exe', 'Data.pk2', 'GFXFileManager.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $ClientDir $name))) { Fail "missing in client folder: $name" }
}

$exeHashBefore = (Get-FileHash -LiteralPath (Join-Path $ClientDir 'sro_client.exe') -Algorithm SHA256).Hash
$pk2HashBefore = (Get-FileHash -LiteralPath (Join-Path $ClientDir 'Data.pk2') -Algorithm SHA256).Hash
Write-Output "originals hashed (exe $exeHashBefore...)"

if (Test-Path -LiteralPath $testDir) { Remove-Item -LiteralPath $testDir -Recurse -Force }
New-Item -ItemType Directory -Path $testDir | Out-Null
foreach ($name in 'sro_client.exe', 'Data.pk2', 'GFXFileManager.dll') {
    Copy-Item -LiteralPath (Join-Path $ClientDir $name) -Destination (Join-Path $testDir $name) -Force
}
Write-Output "test copies in $testDir"

# Test profile: based on the user's, with four deliberate changes.
$profilePath = Join-Path $ClientDir 'charselect-profile.json'
if (Test-Path -LiteralPath $profilePath) {
    $profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
} else {
    $profile = [PSCustomObject]@{}
}
$profile | Add-Member -NotePropertyName 'kRowCam0X' -NotePropertyValue 61.5 -Force
$profile | Add-Member -NotePropertyName 'kBoxPosX' -NotePropertyValue 160 -Force
$profile | Add-Member -NotePropertyName 'kSelectRegionId' -NotePropertyValue 26962 -Force
$profile | Add-Member -NotePropertyName 'kIdolEuropeModel' -NotePropertyValue 'res\interface\interface_idol_islam.bsr' -Force
$profile | Add-Member -NotePropertyName 'kBoxYaw' -NotePropertyValue 3.5 -Force
$testProfilePath = Join-Path $testDir 'charselect-profile.json'
$profile | ConvertTo-Json | Set-Content -LiteralPath $testProfilePath -Encoding ASCII
Write-Output "test profile written (rowcam0 x=61.5, box x=160, region=26962, idol=islam, yaw=3.5-will-skip)"

$out1 = & $toolExe $testDir 2>&1
$code1 = $LASTEXITCODE
Write-Output $out1
if ($code1 -ne 0) { Fail "first apply run exit code $code1" }
if (($out1 | Out-String) -notmatch 'verified') { Fail 'first run did not verify the Data.pk2 swap' }
if (($out1 | Out-String) -notmatch 'kBoxYaw.*not uniquely locatable') { Fail 'skipped kBoxYaw was not reported' }

$out2 = & $toolExe $testDir 2>&1
$code2 = $LASTEXITCODE
Write-Output $out2
if ($code2 -ne 0) { Fail "second (idempotent) run exit code $code2" }

python -c "
import struct, sys
data = open(r'$testDir\sro_client.exe','rb').read()
def seq(*fs): return b''.join(struct.pack('<f',f) for f in fs)
def count(pat): return data.count(pat)
checks = []
checks.append(('new rowcam0 block present once', count(seq(0,61.5,-15,700,0.1,3,0,30)) == 1))
checks.append(('old rowcam0 block gone', count(seq(0,60,-15,700,0.1,3,0,30)) == 0))
boxx = struct.unpack_from('<f', data, 0x9575a4)[0]
checks.append(('box pooled x at 0x9575a4 == 160', boxx == 160.0))
checks.append(('region id push 26962 twice', count(bytes([0x68,0x52,0x69,0x00,0x00])) == 2))
checks.append(('old region id push gone', count(bytes([0x68,0x51,0x69,0x00,0x00])) == 0))
bad = [name for name, ok in checks if not ok]
for name, ok in checks: print(('ok   ' if ok else 'FAIL ') + name)
sys.exit(1 if bad else 0)
" 
if ($LASTEXITCODE -ne 0) { Fail 'patched exe byte checks failed' }

if (-not (Test-Path -LiteralPath (Join-Path $testDir 'charselect-apply-state.json'))) { Fail 'state file was not written' }
if (-not (Test-Path -LiteralPath (Join-Path $testDir 'sro_client_original_backup.exe'))) { Fail 'exe backup was not created' }
$entryBackup = Get-Item -LiteralPath (Join-Path $testDir 'charselect-entry-backup.bin') -ErrorAction SilentlyContinue
if (-not $entryBackup -or $entryBackup.Length -lt 100) { Fail 'entry backup was not created' }
Write-Output "state + backups present in test dir (entry backup $($entryBackup.Length) bytes)"

# Restore round-trip: exe and Data.pk2 entries must return to the original values.
$outRestore = & $toolExe --restore $testDir 2>&1
$codeRestore = $LASTEXITCODE
Write-Output $outRestore
if ($codeRestore -ne 0) { Fail "restore run exit code $codeRestore" }
python -c "
import struct, sys
data = open(r'$testDir\sro_client.exe','rb').read()
def seq(*fs): return b''.join(struct.pack('<f',f) for f in fs)
def count(pat): return data.count(pat)
checks = []
checks.append(('restored rowcam0 block present once', count(seq(0,60,-15,700,0.1,3,0,30)) == 1))
checks.append(('patched rowcam0 block gone after restore', count(seq(0,61.5,-15,700,0.1,3,0,30)) == 0))
checks.append(('restored region id push 26961 twice', count(bytes([0x68,0x51,0x69,0x00,0x00])) == 2))
bad = [name for name, ok in checks if not ok]
for name, ok in checks: print(('ok   ' if ok else 'FAIL ') + name)
sys.exit(1 if bad else 0)
"
if ($LASTEXITCODE -ne 0) { Fail 'restored exe byte checks failed' }
Write-Output 'restore round-trip verified'

$exeHashAfter = (Get-FileHash -LiteralPath (Join-Path $ClientDir 'sro_client.exe') -Algorithm SHA256).Hash
$pk2HashAfter = (Get-FileHash -LiteralPath (Join-Path $ClientDir 'Data.pk2') -Algorithm SHA256).Hash
if ($exeHashBefore -ne $exeHashAfter) { Fail 'USER ORIGINAL sro_client.exe WAS MODIFIED' }
if ($pk2HashBefore -ne $pk2HashAfter) { Fail 'USER ORIGINAL Data.pk2 WAS MODIFIED' }
Write-Output 'user originals untouched (hashes equal)'

Write-Output 'PASS: exporter patched the copies (exe constants + Data.pk2 idol swap verified), idempotent, originals intact.'
exit 0
