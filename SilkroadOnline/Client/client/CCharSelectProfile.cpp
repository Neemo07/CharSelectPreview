#include "CCharSelectProfile.h"

#include <stdio.h>      // fopen / fread / fprintf
#include <stdlib.h>     // strtod / strtol
#include <string.h>     // strstr / strlen

CCharSelectProfile CCharSelectProfile::s_instance;
bool               CCharSelectProfile::s_bLoaded = false;

CCharSelectProfile::CCharSelectProfile()
{
    ResetToDefaults();
}

// Every value is the one the original client hard-codes (CPSCharacterSelect.cpp statics and
// OnCreate literals). The applied-model strings are runtime state and stay untouched.
void CCharSelectProfile::ResetToDefaults()
{
    bBoxEnabled = true;
    strBoxModel = "res\\interface\\box.bsr";
    fBoxPosX = 155.0f; fBoxPosY = -20.0f; fBoxPosZ = 652.0f; fBoxYaw = 3.0f;
    nBoxAnimIndex = 0;
    fBoxAnimSpeed = 1.0f;

    bIdolEuropeEnabled = true;
    strIdolEuropeModel = "res\\interface\\interface_idol_europe.bsr";
    fIdolEuropePosX = 157.0f; fIdolEuropePosY = -20.0f; fIdolEuropePosZ = 654.4f; fIdolEuropeYaw = 3.31f;
    nIdolEuropeAnimIndex = 0;
    fIdolEuropeAnimSpeed = 1.0f;

    bIdolChinaEnabled = true;
    strIdolChinaModel = "res\\interface\\interface_idol_china.bsr";
    fIdolChinaPosX = 156.2f; fIdolChinaPosY = -20.0f; fIdolChinaPosZ = 651.6f; fIdolChinaYaw = 3.03f;
    nIdolChinaAnimIndex = 0;
    fIdolChinaAnimSpeed = 1.0f;

    bIdolLizardEnabled = true;
    strIdolLizardModel = "res\\interface\\interface_lizard.bsr";
    fIdolLizardPosX = 155.6f; fIdolLizardPosY = -20.0f; fIdolLizardPosZ = 651.6f; fIdolLizardYaw = 3.0f;
    nIdolLizardAnimIndex = 0;
    fIdolLizardAnimSpeed = 1.0f;

    bLizardPlayOnRaceIntro = true;

    fSlotFirstX = 95.0f; fSlotFirstY = -27.6f; fSlotFirstZ = 654.0f; fSlotFirstYaw = 3.2f;
    fSlotLastX = 29.0f; fSlotLastY = -27.6f; fSlotLastZ = 644.0f; fSlotLastYaw = 3.35f;

    fFocusDistance = 8.0f; fFocusYawBase = 0.3925f; fFocusOffsetX = 2.0f; fFocusOffsetZ = 2.0f;

    fRowCam0Time = 0.0f; fRowCam0X = 60.0f; fRowCam0Y = -15.0f; fRowCam0Z = 700.0f;
    fRowCam0Pitch = 0.1f; fRowCam0Yaw = 3.0f; fRowCam0Roll = 0.0f; fRowCam0Dist = 30.0f;
    fRowCam1Time = 5.0f; fRowCam1X = 60.0f; fRowCam1Y = -15.0f; fRowCam1Z = 660.0f;
    fRowCam1Pitch = 0.1f; fRowCam1Yaw = 3.0f; fRowCam1Roll = 0.0f; fRowCam1Dist = 30.0f;
    fRowCameraSeconds = 2.0f;

    fRaceCam0Time = 0.0f; fRaceCam0X = 60.0f; fRaceCam0Y = -15.0f; fRaceCam0Z = 660.0f;
    fRaceCam0Pitch = 0.1f; fRaceCam0Yaw = 3.0f; fRaceCam0Roll = 0.0f; fRaceCam0Dist = 30.0f;
    fRaceCam1Time = 5.0f; fRaceCam1X = 100.0f; fRaceCam1Y = 0.0f; fRaceCam1Z = 625.0f;
    fRaceCam1Pitch = -0.1f; fRaceCam1Yaw = 2.2f; fRaceCam1Roll = 0.0f; fRaceCam1Dist = 30.0f;
    fRaceCam2Time = 10.0f; fRaceCam2X = 150.0f; fRaceCam2Y = -10.0f; fRaceCam2Z = 642.0f;
    fRaceCam2Pitch = -0.01f; fRaceCam2Yaw = 1.8f; fRaceCam2Roll = 0.0f; fRaceCam2Dist = 30.0f;
    fRaceCam3Time = 15.0f; fRaceCam3X = 165.2f; fRaceCam3Y = -33.9f; fRaceCam3Z = 640.3f;
    fRaceCam3Pitch = 0.62f; fRaceCam3Yaw = 2.53f; fRaceCam3Roll = 0.0f; fRaceCam3Dist = 30.0f;
    fRaceCameraSeconds = 5.0f;

    fConfirmCamEuropeX = 168.5f; fConfirmCamEuropeY = -34.9f; fConfirmCamEuropeZ = 639.1f;
    fConfirmCamChinaX = 165.8f; fConfirmCamChinaY = -35.1f; fConfirmCamChinaZ = 636.7f;

    nSelectRegionId = 26961;    // 0x6951
    fRegionCentreX = 920.0f; fRegionCentreY = 0.0f; fRegionCentreZ = 920.0f;
}

CCharSelectProfile& CCharSelectProfile::Get()
{
    if ( !s_bLoaded )
    {
        s_bLoaded = true;
        char szPath[MAX_PATH];
        if ( GetProfilePath(szPath, sizeof(szPath)) )
            s_instance.LoadFromFile(szPath);
    }
    return s_instance;
}

bool CCharSelectProfile::GetProfilePath(char* pszPath, DWORD cchPath)
{
    DWORD dwLength = GetModuleFileNameA(NULL, pszPath, cchPath);
    if ( !dwLength || dwLength >= cchPath )
        return false;
    char* pszSlash = pszPath + dwLength;
    while ( pszSlash > pszPath && *pszSlash != '\\' && *pszSlash != '/' )
        --pszSlash;
    if ( pszSlash == pszPath )
        return false;
    ++pszSlash;     // keep the separator
    const char* pszName = "charselect-profile.json";
    size_t cchName = strlen(pszName) + 1;
    if ( (size_t)(pszSlash - pszPath) + cchName > cchPath )
        return false;
    memcpy(pszSlash, pszName, cchName);
    return true;
}

// --- the tolerant JSON reader: find "key" then read the value after its ':' (no library) ---

namespace
{
    const char* FindValue(const char* pszText, const char* pszKey)
    {
        char szQuoted[64];
        _snprintf_s(szQuoted, sizeof(szQuoted), _TRUNCATE, "\"%s\"", pszKey);
        const char* pszFound = strstr(pszText, szQuoted);
        if ( !pszFound )
            return NULL;
        pszFound += strlen(szQuoted);
        while ( *pszFound == ' ' || *pszFound == '\t' || *pszFound == '\r' || *pszFound == '\n' )
            ++pszFound;
        if ( *pszFound != ':' )
            return NULL;
        ++pszFound;
        while ( *pszFound == ' ' || *pszFound == '\t' )
            ++pszFound;
        return pszFound;
    }

    bool ReadFloat(const char* pszText, const char* pszKey, float* pfOut)
    {
        const char* pszValue = FindValue(pszText, pszKey);
        if ( !pszValue )
            return false;
        char* pszEnd = NULL;
        double dValue = strtod(pszValue, &pszEnd);
        if ( pszEnd == pszValue )
            return false;
        *pfOut = (float)dValue;
        return true;
    }

    bool ReadInt(const char* pszText, const char* pszKey, int* pnOut)
    {
        const char* pszValue = FindValue(pszText, pszKey);
        if ( !pszValue )
            return false;
        char* pszEnd = NULL;
        long nValue = strtol(pszValue, &pszEnd, 10);
        if ( pszEnd == pszValue )
            return false;
        *pnOut = (int)nValue;
        return true;
    }

    bool ReadBool(const char* pszText, const char* pszKey, bool* pbOut)
    {
        const char* pszValue = FindValue(pszText, pszKey);
        if ( !pszValue )
            return false;
        if ( strncmp(pszValue, "true", 4) == 0 )
        {
            *pbOut = true;
            return true;
        }
        if ( strncmp(pszValue, "false", 5) == 0 )
        {
            *pbOut = false;
            return true;
        }
        return false;
    }

    bool ReadString(const char* pszText, const char* pszKey, std::string* pstrOut)
    {
        const char* pszValue = FindValue(pszText, pszKey);
        if ( !pszValue || *pszValue != '"' )
            return false;
        ++pszValue;
        std::string strValue;
        while ( *pszValue && *pszValue != '"' )
        {
            if ( *pszValue == '\\' && pszValue[1] )
                ++pszValue;     // keep the escaped char (\\ -> \, \" -> ")
            strValue += *pszValue++;
        }
        if ( *pszValue != '"' )
            return false;
        *pstrOut = strValue;
        return true;
    }

    void WriteEscaped(FILE* pFile, const std::string& strValue)
    {
        fputc('"', pFile);
        for ( size_t i = 0; i < strValue.size(); ++i )
        {
            char ch = strValue[i];
            if ( ch == '\\' || ch == '"' )
                fputc('\\', pFile);
            fputc(ch, pFile);
        }
        fputc('"', pFile);
    }

    struct SJsonWriter
    {
        FILE* pFile;
        bool  bFirst;
        SJsonWriter(FILE* pOut) : pFile(pOut), bFirst(true) {}
        void Separator()
        {
            if ( !bFirst )
                fputc(',', pFile);
            fputc('\n', pFile);
            bFirst = false;
        }
        void Float(const char* pszKey, float fValue)
        {
            Separator();
            fprintf(pFile, "  \"%s\": %.6g", pszKey, (double)fValue);
        }
        void Int(const char* pszKey, int nValue)
        {
            Separator();
            fprintf(pFile, "  \"%s\": %d", pszKey, nValue);
        }
        void Bool(const char* pszKey, bool bValue)
        {
            Separator();
            fprintf(pFile, "  \"%s\": %s", pszKey, bValue ? "true" : "false");
        }
        void String(const char* pszKey, const std::string& strValue)
        {
            Separator();
            fprintf(pFile, "  \"%s\": ", pszKey);
            WriteEscaped(pFile, strValue);
        }
    };
}

bool CCharSelectProfile::LoadFromFile(const char* pszPath)
{
    FILE* pFile = NULL;
    if ( fopen_s(&pFile, pszPath, "rb") != 0 || !pFile )
        return false;
    fseek(pFile, 0, SEEK_END);
    long lSize = ftell(pFile);
    if ( lSize <= 0 || lSize > 0x100000 )
    {
        fclose(pFile);
        return false;
    }
    fseek(pFile, 0, SEEK_SET);
    char* pszText = new char[lSize + 1];
    size_t cchRead = fread(pszText, 1, (size_t)lSize, pFile);
    fclose(pFile);
    pszText[cchRead] = '\0';

    ReadBool(pszText, "kBoxEnabled", &bBoxEnabled);
    ReadString(pszText, "kBoxModel", &strBoxModel);
    ReadFloat(pszText, "kBoxPosX", &fBoxPosX);
    ReadFloat(pszText, "kBoxPosY", &fBoxPosY);
    ReadFloat(pszText, "kBoxPosZ", &fBoxPosZ);
    ReadFloat(pszText, "kBoxYaw", &fBoxYaw);
    ReadInt(pszText, "kBoxAnimIndex", &nBoxAnimIndex);
    ReadFloat(pszText, "kBoxAnimSpeed", &fBoxAnimSpeed);

    ReadBool(pszText, "kIdolEuropeEnabled", &bIdolEuropeEnabled);
    ReadString(pszText, "kIdolEuropeModel", &strIdolEuropeModel);
    ReadFloat(pszText, "kIdolEuropePosX", &fIdolEuropePosX);
    ReadFloat(pszText, "kIdolEuropePosY", &fIdolEuropePosY);
    ReadFloat(pszText, "kIdolEuropePosZ", &fIdolEuropePosZ);
    ReadFloat(pszText, "kIdolEuropeYaw", &fIdolEuropeYaw);
    ReadInt(pszText, "kIdolEuropeAnimIndex", &nIdolEuropeAnimIndex);
    ReadFloat(pszText, "kIdolEuropeAnimSpeed", &fIdolEuropeAnimSpeed);

    ReadBool(pszText, "kIdolChinaEnabled", &bIdolChinaEnabled);
    ReadString(pszText, "kIdolChinaModel", &strIdolChinaModel);
    ReadFloat(pszText, "kIdolChinaPosX", &fIdolChinaPosX);
    ReadFloat(pszText, "kIdolChinaPosY", &fIdolChinaPosY);
    ReadFloat(pszText, "kIdolChinaPosZ", &fIdolChinaPosZ);
    ReadFloat(pszText, "kIdolChinaYaw", &fIdolChinaYaw);
    ReadInt(pszText, "kIdolChinaAnimIndex", &nIdolChinaAnimIndex);
    ReadFloat(pszText, "kIdolChinaAnimSpeed", &fIdolChinaAnimSpeed);

    ReadBool(pszText, "kIdolLizardEnabled", &bIdolLizardEnabled);
    ReadString(pszText, "kIdolLizardModel", &strIdolLizardModel);
    ReadFloat(pszText, "kIdolLizardPosX", &fIdolLizardPosX);
    ReadFloat(pszText, "kIdolLizardPosY", &fIdolLizardPosY);
    ReadFloat(pszText, "kIdolLizardPosZ", &fIdolLizardPosZ);
    ReadFloat(pszText, "kIdolLizardYaw", &fIdolLizardYaw);
    ReadInt(pszText, "kIdolLizardAnimIndex", &nIdolLizardAnimIndex);
    ReadFloat(pszText, "kIdolLizardAnimSpeed", &fIdolLizardAnimSpeed);

    ReadBool(pszText, "kLizardPlayOnRaceIntro", &bLizardPlayOnRaceIntro);

    ReadFloat(pszText, "kSlotFirstX", &fSlotFirstX);
    ReadFloat(pszText, "kSlotFirstY", &fSlotFirstY);
    ReadFloat(pszText, "kSlotFirstZ", &fSlotFirstZ);
    ReadFloat(pszText, "kSlotFirstYaw", &fSlotFirstYaw);
    ReadFloat(pszText, "kSlotLastX", &fSlotLastX);
    ReadFloat(pszText, "kSlotLastY", &fSlotLastY);
    ReadFloat(pszText, "kSlotLastZ", &fSlotLastZ);
    ReadFloat(pszText, "kSlotLastYaw", &fSlotLastYaw);

    ReadFloat(pszText, "kFocusDistance", &fFocusDistance);
    ReadFloat(pszText, "kFocusYawBase", &fFocusYawBase);
    ReadFloat(pszText, "kFocusOffsetX", &fFocusOffsetX);
    ReadFloat(pszText, "kFocusOffsetZ", &fFocusOffsetZ);

    ReadFloat(pszText, "kRowCam0Time", &fRowCam0Time);
    ReadFloat(pszText, "kRowCam0X", &fRowCam0X);
    ReadFloat(pszText, "kRowCam0Y", &fRowCam0Y);
    ReadFloat(pszText, "kRowCam0Z", &fRowCam0Z);
    ReadFloat(pszText, "kRowCam0Pitch", &fRowCam0Pitch);
    ReadFloat(pszText, "kRowCam0Yaw", &fRowCam0Yaw);
    ReadFloat(pszText, "kRowCam0Roll", &fRowCam0Roll);
    ReadFloat(pszText, "kRowCam0Dist", &fRowCam0Dist);
    ReadFloat(pszText, "kRowCam1Time", &fRowCam1Time);
    ReadFloat(pszText, "kRowCam1X", &fRowCam1X);
    ReadFloat(pszText, "kRowCam1Y", &fRowCam1Y);
    ReadFloat(pszText, "kRowCam1Z", &fRowCam1Z);
    ReadFloat(pszText, "kRowCam1Pitch", &fRowCam1Pitch);
    ReadFloat(pszText, "kRowCam1Yaw", &fRowCam1Yaw);
    ReadFloat(pszText, "kRowCam1Roll", &fRowCam1Roll);
    ReadFloat(pszText, "kRowCam1Dist", &fRowCam1Dist);
    ReadFloat(pszText, "kRowCameraSeconds", &fRowCameraSeconds);

    ReadFloat(pszText, "kRaceCam0Time", &fRaceCam0Time);
    ReadFloat(pszText, "kRaceCam0X", &fRaceCam0X);
    ReadFloat(pszText, "kRaceCam0Y", &fRaceCam0Y);
    ReadFloat(pszText, "kRaceCam0Z", &fRaceCam0Z);
    ReadFloat(pszText, "kRaceCam0Pitch", &fRaceCam0Pitch);
    ReadFloat(pszText, "kRaceCam0Yaw", &fRaceCam0Yaw);
    ReadFloat(pszText, "kRaceCam0Roll", &fRaceCam0Roll);
    ReadFloat(pszText, "kRaceCam0Dist", &fRaceCam0Dist);
    ReadFloat(pszText, "kRaceCam1Time", &fRaceCam1Time);
    ReadFloat(pszText, "kRaceCam1X", &fRaceCam1X);
    ReadFloat(pszText, "kRaceCam1Y", &fRaceCam1Y);
    ReadFloat(pszText, "kRaceCam1Z", &fRaceCam1Z);
    ReadFloat(pszText, "kRaceCam1Pitch", &fRaceCam1Pitch);
    ReadFloat(pszText, "kRaceCam1Yaw", &fRaceCam1Yaw);
    ReadFloat(pszText, "kRaceCam1Roll", &fRaceCam1Roll);
    ReadFloat(pszText, "kRaceCam1Dist", &fRaceCam1Dist);
    ReadFloat(pszText, "kRaceCam2Time", &fRaceCam2Time);
    ReadFloat(pszText, "kRaceCam2X", &fRaceCam2X);
    ReadFloat(pszText, "kRaceCam2Y", &fRaceCam2Y);
    ReadFloat(pszText, "kRaceCam2Z", &fRaceCam2Z);
    ReadFloat(pszText, "kRaceCam2Pitch", &fRaceCam2Pitch);
    ReadFloat(pszText, "kRaceCam2Yaw", &fRaceCam2Yaw);
    ReadFloat(pszText, "kRaceCam2Roll", &fRaceCam2Roll);
    ReadFloat(pszText, "kRaceCam2Dist", &fRaceCam2Dist);
    ReadFloat(pszText, "kRaceCam3Time", &fRaceCam3Time);
    ReadFloat(pszText, "kRaceCam3X", &fRaceCam3X);
    ReadFloat(pszText, "kRaceCam3Y", &fRaceCam3Y);
    ReadFloat(pszText, "kRaceCam3Z", &fRaceCam3Z);
    ReadFloat(pszText, "kRaceCam3Pitch", &fRaceCam3Pitch);
    ReadFloat(pszText, "kRaceCam3Yaw", &fRaceCam3Yaw);
    ReadFloat(pszText, "kRaceCam3Roll", &fRaceCam3Roll);
    ReadFloat(pszText, "kRaceCam3Dist", &fRaceCam3Dist);
    ReadFloat(pszText, "kRaceCameraSeconds", &fRaceCameraSeconds);

    ReadFloat(pszText, "kConfirmCamEuropeX", &fConfirmCamEuropeX);
    ReadFloat(pszText, "kConfirmCamEuropeY", &fConfirmCamEuropeY);
    ReadFloat(pszText, "kConfirmCamEuropeZ", &fConfirmCamEuropeZ);
    ReadFloat(pszText, "kConfirmCamChinaX", &fConfirmCamChinaX);
    ReadFloat(pszText, "kConfirmCamChinaY", &fConfirmCamChinaY);
    ReadFloat(pszText, "kConfirmCamChinaZ", &fConfirmCamChinaZ);

    ReadInt(pszText, "kSelectRegionId", &nSelectRegionId);
    ReadFloat(pszText, "kRegionCentreX", &fRegionCentreX);
    ReadFloat(pszText, "kRegionCentreY", &fRegionCentreY);
    ReadFloat(pszText, "kRegionCentreZ", &fRegionCentreZ);

    delete[] pszText;
    return true;
}

bool CCharSelectProfile::SaveToFile(const char* pszPath) const
{
    FILE* pFile = NULL;
    if ( fopen_s(&pFile, pszPath, "wb") != 0 || !pFile )
        return false;
    SJsonWriter writer(pFile);
    fputs("{\n", pFile);

    writer.Bool("kBoxEnabled", bBoxEnabled);
    writer.String("kBoxModel", strBoxModel);
    writer.Float("kBoxPosX", fBoxPosX);
    writer.Float("kBoxPosY", fBoxPosY);
    writer.Float("kBoxPosZ", fBoxPosZ);
    writer.Float("kBoxYaw", fBoxYaw);
    writer.Int("kBoxAnimIndex", nBoxAnimIndex);
    writer.Float("kBoxAnimSpeed", fBoxAnimSpeed);

    writer.Bool("kIdolEuropeEnabled", bIdolEuropeEnabled);
    writer.String("kIdolEuropeModel", strIdolEuropeModel);
    writer.Float("kIdolEuropePosX", fIdolEuropePosX);
    writer.Float("kIdolEuropePosY", fIdolEuropePosY);
    writer.Float("kIdolEuropePosZ", fIdolEuropePosZ);
    writer.Float("kIdolEuropeYaw", fIdolEuropeYaw);
    writer.Int("kIdolEuropeAnimIndex", nIdolEuropeAnimIndex);
    writer.Float("kIdolEuropeAnimSpeed", fIdolEuropeAnimSpeed);

    writer.Bool("kIdolChinaEnabled", bIdolChinaEnabled);
    writer.String("kIdolChinaModel", strIdolChinaModel);
    writer.Float("kIdolChinaPosX", fIdolChinaPosX);
    writer.Float("kIdolChinaPosY", fIdolChinaPosY);
    writer.Float("kIdolChinaPosZ", fIdolChinaPosZ);
    writer.Float("kIdolChinaYaw", fIdolChinaYaw);
    writer.Int("kIdolChinaAnimIndex", nIdolChinaAnimIndex);
    writer.Float("kIdolChinaAnimSpeed", fIdolChinaAnimSpeed);

    writer.Bool("kIdolLizardEnabled", bIdolLizardEnabled);
    writer.String("kIdolLizardModel", strIdolLizardModel);
    writer.Float("kIdolLizardPosX", fIdolLizardPosX);
    writer.Float("kIdolLizardPosY", fIdolLizardPosY);
    writer.Float("kIdolLizardPosZ", fIdolLizardPosZ);
    writer.Float("kIdolLizardYaw", fIdolLizardYaw);
    writer.Int("kIdolLizardAnimIndex", nIdolLizardAnimIndex);
    writer.Float("kIdolLizardAnimSpeed", fIdolLizardAnimSpeed);

    writer.Bool("kLizardPlayOnRaceIntro", bLizardPlayOnRaceIntro);

    writer.Float("kSlotFirstX", fSlotFirstX);
    writer.Float("kSlotFirstY", fSlotFirstY);
    writer.Float("kSlotFirstZ", fSlotFirstZ);
    writer.Float("kSlotFirstYaw", fSlotFirstYaw);
    writer.Float("kSlotLastX", fSlotLastX);
    writer.Float("kSlotLastY", fSlotLastY);
    writer.Float("kSlotLastZ", fSlotLastZ);
    writer.Float("kSlotLastYaw", fSlotLastYaw);

    writer.Float("kFocusDistance", fFocusDistance);
    writer.Float("kFocusYawBase", fFocusYawBase);
    writer.Float("kFocusOffsetX", fFocusOffsetX);
    writer.Float("kFocusOffsetZ", fFocusOffsetZ);

    writer.Float("kRowCam0Time", fRowCam0Time);
    writer.Float("kRowCam0X", fRowCam0X);
    writer.Float("kRowCam0Y", fRowCam0Y);
    writer.Float("kRowCam0Z", fRowCam0Z);
    writer.Float("kRowCam0Pitch", fRowCam0Pitch);
    writer.Float("kRowCam0Yaw", fRowCam0Yaw);
    writer.Float("kRowCam0Roll", fRowCam0Roll);
    writer.Float("kRowCam0Dist", fRowCam0Dist);
    writer.Float("kRowCam1Time", fRowCam1Time);
    writer.Float("kRowCam1X", fRowCam1X);
    writer.Float("kRowCam1Y", fRowCam1Y);
    writer.Float("kRowCam1Z", fRowCam1Z);
    writer.Float("kRowCam1Pitch", fRowCam1Pitch);
    writer.Float("kRowCam1Yaw", fRowCam1Yaw);
    writer.Float("kRowCam1Roll", fRowCam1Roll);
    writer.Float("kRowCam1Dist", fRowCam1Dist);
    writer.Float("kRowCameraSeconds", fRowCameraSeconds);

    writer.Float("kRaceCam0Time", fRaceCam0Time);
    writer.Float("kRaceCam0X", fRaceCam0X);
    writer.Float("kRaceCam0Y", fRaceCam0Y);
    writer.Float("kRaceCam0Z", fRaceCam0Z);
    writer.Float("kRaceCam0Pitch", fRaceCam0Pitch);
    writer.Float("kRaceCam0Yaw", fRaceCam0Yaw);
    writer.Float("kRaceCam0Roll", fRaceCam0Roll);
    writer.Float("kRaceCam0Dist", fRaceCam0Dist);
    writer.Float("kRaceCam1Time", fRaceCam1Time);
    writer.Float("kRaceCam1X", fRaceCam1X);
    writer.Float("kRaceCam1Y", fRaceCam1Y);
    writer.Float("kRaceCam1Z", fRaceCam1Z);
    writer.Float("kRaceCam1Pitch", fRaceCam1Pitch);
    writer.Float("kRaceCam1Yaw", fRaceCam1Yaw);
    writer.Float("kRaceCam1Roll", fRaceCam1Roll);
    writer.Float("kRaceCam1Dist", fRaceCam1Dist);
    writer.Float("kRaceCam2Time", fRaceCam2Time);
    writer.Float("kRaceCam2X", fRaceCam2X);
    writer.Float("kRaceCam2Y", fRaceCam2Y);
    writer.Float("kRaceCam2Z", fRaceCam2Z);
    writer.Float("kRaceCam2Pitch", fRaceCam2Pitch);
    writer.Float("kRaceCam2Yaw", fRaceCam2Yaw);
    writer.Float("kRaceCam2Roll", fRaceCam2Roll);
    writer.Float("kRaceCam2Dist", fRaceCam2Dist);
    writer.Float("kRaceCam3Time", fRaceCam3Time);
    writer.Float("kRaceCam3X", fRaceCam3X);
    writer.Float("kRaceCam3Y", fRaceCam3Y);
    writer.Float("kRaceCam3Z", fRaceCam3Z);
    writer.Float("kRaceCam3Pitch", fRaceCam3Pitch);
    writer.Float("kRaceCam3Yaw", fRaceCam3Yaw);
    writer.Float("kRaceCam3Roll", fRaceCam3Roll);
    writer.Float("kRaceCam3Dist", fRaceCam3Dist);
    writer.Float("kRaceCameraSeconds", fRaceCameraSeconds);

    writer.Float("kConfirmCamEuropeX", fConfirmCamEuropeX);
    writer.Float("kConfirmCamEuropeY", fConfirmCamEuropeY);
    writer.Float("kConfirmCamEuropeZ", fConfirmCamEuropeZ);
    writer.Float("kConfirmCamChinaX", fConfirmCamChinaX);
    writer.Float("kConfirmCamChinaY", fConfirmCamChinaY);
    writer.Float("kConfirmCamChinaZ", fConfirmCamChinaZ);

    writer.Int("kSelectRegionId", nSelectRegionId);
    writer.Float("kRegionCentreX", fRegionCentreX);
    writer.Float("kRegionCentreY", fRegionCentreY);
    writer.Float("kRegionCentreZ", fRegionCentreZ);

    fputs("\n}\n", pFile);
    bool bOk = fclose(pFile) == 0;
    return bOk;
}

#ifndef CHARSELECT_APPLY_TOOL
// The client build pushes the profile onto the CPSCharacterSelect statics; the apply tool
// (which patches the original exe instead) excludes this function and its link dependencies.
void CCharSelectProfile::ApplyStatics() const
{
    CPSCharacterSelect::s_aRowCameraKeys[0] = RowCameraKey(0);
    CPSCharacterSelect::s_aRowCameraKeys[1] = RowCameraKey(1);
    for ( int i = 0; i < 4; ++i )
        CPSCharacterSelect::s_aRaceCameraKeys[i] = RaceCameraKey(i);

    CPSCharacterSelect::s_slotFirst.vPosition = D3DXVECTOR3(fSlotFirstX, fSlotFirstY, fSlotFirstZ);
    CPSCharacterSelect::s_slotFirst.fYaw = fSlotFirstYaw;
    CPSCharacterSelect::s_slotLast.vPosition = D3DXVECTOR3(fSlotLastX, fSlotLastY, fSlotLastZ);
    CPSCharacterSelect::s_slotLast.fYaw = fSlotLastYaw;

    CPSCharacterSelect::s_fFocusDistance = fFocusDistance;
    CPSCharacterSelect::s_fFocusYawBase = fFocusYawBase;
    CPSCharacterSelect::s_fFocusOffsetX = fFocusOffsetX;
    CPSCharacterSelect::s_fFocusOffsetZ = fFocusOffsetZ;

    CPSCharacterSelect::s_vConfirmCamEurope = D3DXVECTOR3(fConfirmCamEuropeX, fConfirmCamEuropeY, fConfirmCamEuropeZ);
    CPSCharacterSelect::s_vConfirmCamChina = D3DXVECTOR3(fConfirmCamChinaX, fConfirmCamChinaY, fConfirmCamChinaZ);

    CPSCharacterSelect::s_wSelectRegionId = (WORD)nSelectRegionId;
    CPSCharacterSelect::s_vRegionCentre = D3DXVECTOR3(fRegionCentreX, fRegionCentreY, fRegionCentreZ);

    CPSCharacterSelect::s_fRowCameraSeconds = fRowCameraSeconds;
    CPSCharacterSelect::s_fRaceCameraSeconds = fRaceCameraSeconds;
}
#endif

bool CCharSelectProfile::IdolEnabled(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return bIdolEuropeEnabled;
    case IDOL_CHINA:  return bIdolChinaEnabled;
    case IDOL_LIZARD: return bIdolLizardEnabled;
    }
    return false;
}

const std::string& CCharSelectProfile::IdolModel(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return strIdolEuropeModel;
    case IDOL_CHINA:  return strIdolChinaModel;
    case IDOL_LIZARD: return strIdolLizardModel;
    }
    static const std::string s_strEmpty;
    return s_strEmpty;
}

D3DXVECTOR3 CCharSelectProfile::IdolPosition(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return D3DXVECTOR3(fIdolEuropePosX, fIdolEuropePosY, fIdolEuropePosZ);
    case IDOL_CHINA:  return D3DXVECTOR3(fIdolChinaPosX, fIdolChinaPosY, fIdolChinaPosZ);
    case IDOL_LIZARD: return D3DXVECTOR3(fIdolLizardPosX, fIdolLizardPosY, fIdolLizardPosZ);
    }
    return D3DXVECTOR3(0.0f, 0.0f, 0.0f);
}

float CCharSelectProfile::IdolYaw(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return fIdolEuropeYaw;
    case IDOL_CHINA:  return fIdolChinaYaw;
    case IDOL_LIZARD: return fIdolLizardYaw;
    }
    return 0.0f;
}

int CCharSelectProfile::IdolAnimIndex(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return nIdolEuropeAnimIndex;
    case IDOL_CHINA:  return nIdolChinaAnimIndex;
    case IDOL_LIZARD: return nIdolLizardAnimIndex;
    }
    return 0;
}

float CCharSelectProfile::IdolAnimSpeed(int nIdol) const
{
    switch ( nIdol )
    {
    case IDOL_EUROPE: return fIdolEuropeAnimSpeed;
    case IDOL_CHINA:  return fIdolChinaAnimSpeed;
    case IDOL_LIZARD: return fIdolLizardAnimSpeed;
    }
    return 1.0f;
}

std::string& CCharSelectProfile::AppliedIdolModel(int nIdol)
{
    if ( nIdol >= 0 && nIdol < IDOL_COUNT_ALL )
        return strAppliedIdolModel[nIdol];
    static std::string s_strDummy;
    return s_strDummy;
}

CPSCharacterSelect::SCameraKey CCharSelectProfile::RowCameraKey(int nIndex) const
{
    CPSCharacterSelect::SCameraKey key;
    if ( nIndex == 0 )
    {
        key.fTime = fRowCam0Time;
        key.vPosition = D3DXVECTOR3(fRowCam0X, fRowCam0Y, fRowCam0Z);
        key.afTrack[0] = fRowCam0Pitch; key.afTrack[1] = fRowCam0Yaw;
        key.afTrack[2] = fRowCam0Roll;  key.afTrack[3] = fRowCam0Dist;
    }
    else
    {
        key.fTime = fRowCam1Time;
        key.vPosition = D3DXVECTOR3(fRowCam1X, fRowCam1Y, fRowCam1Z);
        key.afTrack[0] = fRowCam1Pitch; key.afTrack[1] = fRowCam1Yaw;
        key.afTrack[2] = fRowCam1Roll;  key.afTrack[3] = fRowCam1Dist;
    }
    return key;
}

CPSCharacterSelect::SCameraKey CCharSelectProfile::RaceCameraKey(int nIndex) const
{
    CPSCharacterSelect::SCameraKey key;
    switch ( nIndex )
    {
    case 0:
        key.fTime = fRaceCam0Time;
        key.vPosition = D3DXVECTOR3(fRaceCam0X, fRaceCam0Y, fRaceCam0Z);
        key.afTrack[0] = fRaceCam0Pitch; key.afTrack[1] = fRaceCam0Yaw;
        key.afTrack[2] = fRaceCam0Roll;  key.afTrack[3] = fRaceCam0Dist;
        break;
    case 1:
        key.fTime = fRaceCam1Time;
        key.vPosition = D3DXVECTOR3(fRaceCam1X, fRaceCam1Y, fRaceCam1Z);
        key.afTrack[0] = fRaceCam1Pitch; key.afTrack[1] = fRaceCam1Yaw;
        key.afTrack[2] = fRaceCam1Roll;  key.afTrack[3] = fRaceCam1Dist;
        break;
    case 2:
        key.fTime = fRaceCam2Time;
        key.vPosition = D3DXVECTOR3(fRaceCam2X, fRaceCam2Y, fRaceCam2Z);
        key.afTrack[0] = fRaceCam2Pitch; key.afTrack[1] = fRaceCam2Yaw;
        key.afTrack[2] = fRaceCam2Roll;  key.afTrack[3] = fRaceCam2Dist;
        break;
    default:
        key.fTime = fRaceCam3Time;
        key.vPosition = D3DXVECTOR3(fRaceCam3X, fRaceCam3Y, fRaceCam3Z);
        key.afTrack[0] = fRaceCam3Pitch; key.afTrack[1] = fRaceCam3Yaw;
        key.afTrack[2] = fRaceCam3Roll;  key.afTrack[3] = fRaceCam3Dist;
        break;
    }
    return key;
}
