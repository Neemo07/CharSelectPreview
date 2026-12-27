#pragma once

class CPSCharacterSelect;

// Not in the original: the preview-mode scene editor. A plain Win32 window with one
// labelled field per charselect-profile.json key (box, idols, lizard, slots, cameras,
// region), created by CPSCharacterSelect::OnCreate in preview mode and destroyed by
// OnDestroy. Apply pushes the values into the live screen, Save also writes the profile
// file next to the exe, Reload re-applies the current edits and restarts the scene
// keyframe camera path (it does not re-read the file), Reset restores the original
// values. Region changes commit on slider release / focus loss / buttons, not per
// drag tick. Closing the window only hides it; destroying the screen closes it.
bool CharSelectEditor_Create(CPSCharacterSelect* pSelect);
void CharSelectEditor_Destroy();
// Bring the editor above the game window (called after the game window is shown).
void CharSelectEditor_Raise();
