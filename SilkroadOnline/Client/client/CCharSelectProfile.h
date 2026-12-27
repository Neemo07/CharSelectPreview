#pragma once

#include <windows.h>          // WORD
#include <d3dx9math.h>        // D3DXVECTOR3
#include <string>             // std::string (model paths)
#ifndef CHARSELECT_APPLY_TOOL
#include "CPSCharacterSelect.h"   // SCameraKey
#else
// The apply tool (tools\CharSelectApply) only needs the camera-key layout -- 8 floats in
// the same order -- so it mirrors the type instead of pulling the client header web into
// a console program. The client build uses the real CPSCharacterSelect::SCameraKey.
class CPSCharacterSelect
{
public:
    struct SCameraKey
    {
        float       fTime;
        D3DXVECTOR3 vPosition;
        float       afTrack[4];
    };
};
#endif

// CCharSelectProfile (not in the original): the character-select scene settings, held in
// charselect-profile.json next to the exe. Every default is the value the original client
// hard-codes in CPSCharacterSelect.cpp, so a missing or partial file changes nothing. The
// preview mode (g_bCharSelectPreview) edits these fields live; the normal client applies
// them through ApplyStatics() and the OnCreate model loading, so both run the same scene.
class CCharSelectProfile
{
public:
    enum { IDOL_EUROPE = 0, IDOL_CHINA = 1, IDOL_LIZARD = 2, IDOL_COUNT_ALL = 3 };

    CCharSelectProfile();   // every field at the original client's value

    void ResetToDefaults();

    // The one instance: loaded from the profile file on first use (defaults when absent).
    static CCharSelectProfile& Get();
    // "<exe dir>\charselect-profile.json".
    static bool GetProfilePath(char* pszPath, DWORD cchPath);

    bool LoadFromFile(const char* pszPath);
    bool SaveToFile(const char* pszPath) const;

    // Push the camera keys, slot placements and the focus / confirm / region statics of
    // CPSCharacterSelect to the profile values. Called by the CPSCharacterSelect ctor and
    // again by ApplyLiveProfile() after an editor Apply.
    void ApplyStatics() const;

    bool        IdolEnabled(int nIdol) const;
    const std::string& IdolModel(int nIdol) const;
    D3DXVECTOR3 IdolPosition(int nIdol) const;
    float       IdolYaw(int nIdol) const;
    int         IdolAnimIndex(int nIdol) const;
    float       IdolAnimSpeed(int nIdol) const;
    std::string& AppliedIdolModel(int nIdol);

    CPSCharacterSelect::SCameraKey RowCameraKey(int nIndex) const;
    CPSCharacterSelect::SCameraKey RaceCameraKey(int nIndex) const;

    // The box the characters stand on (res\interface\box.bsr in the original).
    bool        bBoxEnabled;
    std::string strBoxModel;
    float       fBoxPosX, fBoxPosY, fBoxPosZ, fBoxYaw;
    int         nBoxAnimIndex;
    float       fBoxAnimSpeed;
    std::string strAppliedBoxModel;     // runtime only: model last loaded into m_box

    // The race idols and the lizard decoration.
    bool        bIdolEuropeEnabled;
    std::string strIdolEuropeModel;
    float       fIdolEuropePosX, fIdolEuropePosY, fIdolEuropePosZ, fIdolEuropeYaw;
    int         nIdolEuropeAnimIndex;
    float       fIdolEuropeAnimSpeed;

    bool        bIdolChinaEnabled;
    std::string strIdolChinaModel;
    float       fIdolChinaPosX, fIdolChinaPosY, fIdolChinaPosZ, fIdolChinaYaw;
    int         nIdolChinaAnimIndex;
    float       fIdolChinaAnimSpeed;

    bool        bIdolLizardEnabled;
    std::string strIdolLizardModel;
    float       fIdolLizardPosX, fIdolLizardPosY, fIdolLizardPosZ, fIdolLizardYaw;
    int         nIdolLizardAnimIndex;
    float       fIdolLizardAnimSpeed;

    bool        bLizardPlayOnRaceIntro; // the move animation when the race camera arrives
    std::string strAppliedIdolModel[IDOL_COUNT_ALL];   // runtime only

    // Where the characters stand: the first and last slot of a page.
    float       fSlotFirstX, fSlotFirstY, fSlotFirstZ, fSlotFirstYaw;
    float       fSlotLastX, fSlotLastY, fSlotLastZ, fSlotLastYaw;

    // The camera move to a chosen character (SetSelectedCharacter).
    float       fFocusDistance, fFocusYawBase, fFocusOffsetX, fFocusOffsetZ;

    // The row camera path (far, near) and its duration in seconds.
    float       fRowCam0Time, fRowCam0X, fRowCam0Y, fRowCam0Z;
    float       fRowCam0Pitch, fRowCam0Yaw, fRowCam0Roll, fRowCam0Dist;
    float       fRowCam1Time, fRowCam1X, fRowCam1Y, fRowCam1Z;
    float       fRowCam1Pitch, fRowCam1Yaw, fRowCam1Roll, fRowCam1Dist;
    float       fRowCameraSeconds;

    // The race camera path (4 keys) and its duration in seconds.
    float       fRaceCam0Time, fRaceCam0X, fRaceCam0Y, fRaceCam0Z;
    float       fRaceCam0Pitch, fRaceCam0Yaw, fRaceCam0Roll, fRaceCam0Dist;
    float       fRaceCam1Time, fRaceCam1X, fRaceCam1Y, fRaceCam1Z;
    float       fRaceCam1Pitch, fRaceCam1Yaw, fRaceCam1Roll, fRaceCam1Dist;
    float       fRaceCam2Time, fRaceCam2X, fRaceCam2Y, fRaceCam2Z;
    float       fRaceCam2Pitch, fRaceCam2Yaw, fRaceCam2Roll, fRaceCam2Dist;
    float       fRaceCam3Time, fRaceCam3X, fRaceCam3Y, fRaceCam3Z;
    float       fRaceCam3Pitch, fRaceCam3Yaw, fRaceCam3Roll, fRaceCam3Dist;
    float       fRaceCameraSeconds;

    // The camera move to a confirmed idol (ConfirmRaceSelection).
    float       fConfirmCamEuropeX, fConfirmCamEuropeY, fConfirmCamEuropeZ;
    float       fConfirmCamChinaX, fConfirmCamChinaY, fConfirmCamChinaZ;

    // The world region behind the screen.
    int         nSelectRegionId;
    float       fRegionCentreX, fRegionCentreY, fRegionCentreZ;

private:
    static CCharSelectProfile s_instance;
    static bool               s_bLoaded;
};
