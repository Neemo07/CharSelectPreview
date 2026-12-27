# CharSelectPreview

Standalone offline preview and editor for the Silkroad Online character-select scene.
Opens like the normal client from your own PK2 files, renders the real 3D scene
(character row, box, race idols, world region, UI), and lets you edit the whole scene
setting live — then apply the edits to your **original** `sro_client.exe` + PK2 set.

Built on the OpenVSRO clean-room C++ rewrite of the vSRO client (VC++ 2005 SP1, x86,
DirectX 9), with the preview mode, scene editor, dummy character creation, live
region switching, and the apply-to-original exporter added on top.

![Character select scene rendered offline from PK2](docs/images/charselect-preview.png)

## Features

![Modern dark editor with sliders](docs/images/gui-modern.jpg)

- **Offline preview mode** — skips the version check, login, and server entirely;
  boots straight into the character-select screen with demo characters standing on
  the box. Double-click `CharSelectPreview.exe` (or pass `charselect-preview`).
- **Modern scene editor** — dark themed Win32 window with one field per
  `charselect-profile.json` key: box, Europe/China/lizard idols (model, position,
  yaw, animation), character slots, row/race/focus/confirm cameras, and region.
  - Every section **collapses/expands** by clicking its header.
  - Every numeric field has a **slider** beside its number box; drags, wheel,
    arrow keys, and typing all apply **live** (model paths apply on focus loss).
  - Camera keys/durations also apply live: the current view's camera path is rebuilt
    from the current pose, so dragging glides the view instead of waiting for a
    state change.
- **Buttons**: Apply (push values + commit region), Save (write
  `charselect-profile.json` next to the exe), **Reload** (re-apply current edits and
  restart the scene keyframe flight — it does *not* re-read the file), Reset
  (original values).

![Idol Europe section collapsed](docs/images/gui-collapsed.jpg)

![Deletion reserved: kneeling character with countdown](docs/images/delete-after-confirm.jpg)

- **Dummy character creation, fully offline** — Create → race idol → customize
  (first choices preselected) → type a name → Name check answers locally → Create →
  confirmation → back on the row wearing the created gear. Created dummies persist
  for the session (row caps at the real 4). No hangs at the name-check or create
  steps (both are simulated locally instead of waiting for server acks).
- **Deletion with a one-minute wait** — Delete → confirm → the character kneels with
  the remain window counting down; after 60 seconds it is removed and the row
  respaces. **Restore** cancels within the minute.

![Row after creating a dummy (rightmost, with armor and weapon)](docs/images/create-final.jpg)

- **Live region switching** — `kSelectRegionId` / region centre apply on commit
  (slider release, leaving a field, Apply/Save/Reload/Reset) via
  `SetCurrentRegion` + `PrepareRegionArea`, no restart. Dungeon regions
  (id ≥ 32768) are rejected safely (they need portal-loaded dungeon info) and the
  previous field region stays loaded.

![Region 21498 switched live: its terrain replaces the harbor](docs/images/gui-region.jpg)

## Apply edits to the original client

`CharSelectApply.exe [clientDir]` reads `charselect-profile.json` and applies it to
your **original** `sro_client.exe` + `Data.pk2`:

- Byte-pattern patches of the exe's scene constants (camera-key/slot float blocks,
  box/idol/confirm pooled floats, region-id instructions, region centre), each
  verified unique in your binary before anything is written.
- `.bsr` model swaps inside `Data.pk2` through the game's own
  `GFXFileManager.dll` (the Replacer mechanism), with read-back verification.
- Idempotent re-runs via `charselect-apply-state.json`; the original exe is backed
  up once (`sro_client_original_backup.exe`) and swapped entries' original bytes are
  recorded in `charselect-entry-backup.bin`. `--restore` rolls both back.
- Original-binary limits are reported, not hidden: shared pooled constants
  (the single `-20.0` Y, the shared `651.6` China/Lizard Z, the shared `920.0`
  region centre also used by title/create screens), plus focus/duration literals
  and anim/enabled fields that have no patchable equivalent in the original exe.
  The rebuilt preview client honors all of them.

## Build

Requirements: Windows 10/11 x64, Python 3.8+ on PATH, the DirectX SDK (August 2009)
for the client link libraries. The VC++ 2005 SP1 compiler is fetched portably by the
setup script (nothing is installed system-wide). See `docs\INSTALL.md` for details.

```bat
powershell -ExecutionPolicy Bypass -File tools\setup.ps1 -Originals "D:\Your\ClientFolder"
build.cmd FAST=1 client charselectapply
```

Outputs land in `build\fast\bin\`: `CharSelectPreview.exe` (the preview client) and
`CharSelectApply.exe`. The client needs its DirectX 9 SDK libraries at link time
(`setup.ps1` wires `DXSDK_LIB` from the installed August 2009 SDK) and the client
resources are taken from your original `sro_client.exe` when `-Originals` is given
(the repo copies are used otherwise).

## Usage

1. Copy `build\fast\bin\CharSelectPreview.exe` into your PK2 client folder
   (next to `Data.pk2`, `Media.pk2`, `Map.pk2`, `GFXFileManager.dll`, …).
   Your original `sro_client.exe` is never touched.
2. Double-click it. It boots offline into the character-select scene; the scene
   editor opens beside it.
3. Edit values (sliders and number boxes apply live; checkboxes instantly), use
   **Save** to persist `charselect-profile.json` next to the exe.
4. Run `CharSelectApply.exe` in the client folder to apply the profile to the
   original exe + `Data.pk2`. `CharSelectApply.exe --restore` rolls it back.

Without a profile file the preview runs the original hard-coded scene values, and
the rebuilt client always applies the profile when present — preview and game
share one settings file.

## Layout

| Path | Content |
|---|---|
| `SilkroadOnline\Client\client\CCharSelectProfile.*` | `charselect-profile.json` model (defaults = original constants), load/save, statics application (not in the original) |
| `SilkroadOnline\Client\client\CCharSelectEditor.*` | Modern dark Win32 editor: collapsible sections, custom sliders, live apply (not in the original) |
| `SilkroadOnline\Client\client\CPSCharacterSelect.*` | Character-select screen: profile-driven box/idols/cameras/region, preview roster, dummy delete flow, live region switch + keyframe reload |
| `SilkroadOnline\Client\client\CGame.*` | Preview boot (`charselect-preview` token / exe name), offline guards (not in the original) |
| `tools\CharSelectApply\` | Exporter: patches the original exe constants + swaps `.bsr` entries |
| `targets.py`, `build.cmd` | Build description for the VS2005/Ninja build (`client`, `charselectapply`) |

The rest of the tree is the OpenVSRO client rewrite this preview builds on, trimmed
to the files the preview build actually uses (server modules removed; `targets.py`
keeps only the client, GFXFileManager, and exporter targets).

## Disclaimer

Educational/research project. Not affiliated with or endorsed by Joymax or any
publisher of Silkroad Online. "Silkroad Online" and related names are trademarks of
their respective owners. This repository contains no original binaries, game data,
or client files; you need your own legitimately obtained copy of the game to run it.
