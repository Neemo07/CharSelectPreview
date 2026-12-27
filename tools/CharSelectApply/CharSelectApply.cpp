// CharSelectApply.exe (not in the original): applies charselect-profile.json to the
// ORIGINAL sro_client.exe and the PK2 set of a client folder, so the untouched game
// binary shows the edited character-select scene.
//
//   CharSelectApply.exe [clientDir]     (default: the exe's own folder)
//
// The exe patches are byte-pattern patches, verified before anything is written:
//   - the camera-key blocks and slot blocks (8 / 4 floats) are unique sequences in the
//     exe's .rdata (the dynamic-initializer pools of the original build),
//   - the box / idol / confirm float constants are single pooled floats, unique inside
//     the OnCreate pool window,
//   - the region id is two `push imm32` instructions, the region centre X/Z one shared
//     920.0f constant (also used by the title and create screens -- reported).
// Limitations of the original binary, reported as skipped: the shared -20.0 Y entry and
// the shared 651.6 China/Lizard Z entry cannot diverge per model, the 3.0 box/lizard
// yaws and the focus/duration literals are not uniquely locatable, and the profile's
// enabled/anim fields have no equivalent in the original code. Model changes are applied
// by swapping the .bsr entry bytes inside Data.pk2 (through the client's own
// GFXFileManager.dll, the mechanism Replacer.exe uses for SV.T).
//
// Re-runs are idempotent: charselect-apply-state.json records the values currently in
// the exe, and every patch searches for those (or the original defaults) first. The
// original exe is backed up once (sro_client_original_backup.exe) and each swapped pack
// entry's original bytes are recorded in charselect-entry-backup.bin; --restore puts
// both back.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "client/CCharSelectProfile.h" // charselect-profile.json (CHARSELECT_APPLY_TOOL build)
#include "AutoFileManager.h"           // Replacer's GFXFileManager.dll owner
#include "GFXFileManager/FileManager.h"

namespace
{
    // The file manager error callback of the original (a stub that always answers
    // "handled", so the error boxes of GFXFileManager.dll stay silent -- without a
    // callback the DLL shows modal dialogs and the tool hangs).
    int __cdecl FMErrorCallback(int /*nType*/, const char* /*pszText*/, const char* /*pszCaption*/)
    {
        return 1;
    }
    // File offsets of the OnCreate constant pool in the v1.188 sro_client.exe (.rdata,
    // where the raw file offset equals the RVA). Every patched single must occur exactly
    // once inside this window; a different client build fails verification instead of
    // patching wrong bytes.
    const size_t kPoolBegin = 0x957000;
    const size_t kPoolEnd = 0x958000;

    struct SPendingPatch
    {
        std::string         strName;
        size_t              nOffset;
        std::vector<BYTE>   abNew;
    };

    struct SApplyReport
    {
        std::vector<std::string> aApplied;
        std::vector<std::string> aSkipped;
        std::vector<std::string> aErrors;
        void Applied(const std::string& strName) { aApplied.push_back(strName); }
        void Skipped(const std::string& strName, const char* pszWhy)
        {
            char szLine[512];
            _snprintf_s(szLine, sizeof(szLine), _TRUNCATE, "%s: %s", strName.c_str(), pszWhy);
            aSkipped.push_back(szLine);
        }
        void Error(const std::string& strName, const char* pszWhy)
        {
            char szLine[512];
            _snprintf_s(szLine, sizeof(szLine), _TRUNCATE, "%s: %s", strName.c_str(), pszWhy);
            aErrors.push_back(szLine);
        }
    };

    std::vector<size_t> FindAll(const std::vector<BYTE>& aHaystack, const std::vector<BYTE>& aNeedle,
                                size_t nBegin, size_t nEnd)
    {
        std::vector<size_t> aHits;
        if ( aNeedle.empty() || nEnd > aHaystack.size() || nBegin >= nEnd )
            return aHits;
        size_t nLast = nEnd - aNeedle.size();
        for ( size_t i = nBegin; i <= nLast; ++i )
        {
            if ( memcmp(&aHaystack[i], &aNeedle[0], aNeedle.size()) == 0 )
                aHits.push_back(i);
        }
        return aHits;
    }

    std::vector<BYTE> FloatsToBytes(const float* pfValues, size_t nCount)
    {
        std::vector<BYTE> abBytes(nCount * sizeof(float));
        memcpy(&abBytes[0], pfValues, nCount * sizeof(float));
        return abBytes;
    }

    void CameraKeyFloats(const CPSCharacterSelect::SCameraKey& key, float afOut[8])
    {
        afOut[0] = key.fTime;
        afOut[1] = key.vPosition.x;
        afOut[2] = key.vPosition.y;
        afOut[3] = key.vPosition.z;
        afOut[4] = key.afTrack[0];
        afOut[5] = key.afTrack[1];
        afOut[6] = key.afTrack[2];
        afOut[7] = key.afTrack[3];
    }

    // One float-block patch (camera key / slot): the old bytes must occur exactly once in
    // the whole exe. Returns false (and records the error) when not.
    bool AddBlockPatch(const std::vector<BYTE>& aExe, const char* pszName,
                       const float* pfOld, const float* pfNew, size_t nFloats,
                       std::vector<SPendingPatch>& aPatches, SApplyReport& report)
    {
        std::vector<BYTE> abOld = FloatsToBytes(pfOld, nFloats);
        std::vector<size_t> aHits = FindAll(aExe, abOld, 0, aExe.size());
        if ( aHits.size() != 1 )
        {
            report.Error(pszName, "current value block not found exactly once in sro_client.exe (wrong client version, or exe restored by hand -- delete charselect-apply-state.json and retry)");
            return false;
        }
        if ( memcmp(pfOld, pfNew, nFloats * sizeof(float)) != 0 )
        {
            SPendingPatch patch;
            patch.strName = pszName;
            patch.nOffset = aHits[0];
            patch.abNew = FloatsToBytes(pfNew, nFloats);
            aPatches.push_back(patch);
            report.Applied(pszName);
        }
        else
        {
            report.Applied(std::string(pszName) + " (already current)");
        }
        return true;
    }

    // One pooled-float patch: the old float must occur exactly once in the pool window.
    bool AddSinglePatch(const std::vector<BYTE>& aExe, const char* pszName, float fOld, float fNew,
                        size_t nBegin, size_t nEnd,
                        std::vector<SPendingPatch>& aPatches, SApplyReport& report)
    {
        std::vector<BYTE> abOld = FloatsToBytes(&fOld, 1);
        std::vector<size_t> aHits = FindAll(aExe, abOld, nBegin, nEnd);
        if ( aHits.size() != 1 )
        {
            report.Error(pszName, "current pooled float not found exactly once in the expected pool window (wrong client version?)");
            return false;
        }
        if ( fOld != fNew )
        {
            SPendingPatch patch;
            patch.strName = pszName;
            patch.nOffset = aHits[0];
            patch.abNew = FloatsToBytes(&fNew, 1);
            aPatches.push_back(patch);
            report.Applied(pszName);
        }
        else
        {
            report.Applied(std::string(pszName) + " (already current)");
        }
        return true;
    }

    void Single(const std::vector<BYTE>& aExe, const char* pszName, float fOld, float fNew,
                std::vector<SPendingPatch>& aPatches, SApplyReport& report, float* pfApplied)
    {
        if ( AddSinglePatch(aExe, pszName, fOld, fNew, kPoolBegin, kPoolEnd, aPatches, report) )
            *pfApplied = fNew;
    }

    bool ReadWholeFile(const char* pszPath, std::vector<BYTE>& aOut)
    {
        FILE* pFile = NULL;
        if ( fopen_s(&pFile, pszPath, "rb") != 0 || !pFile )
            return false;
        fseek(pFile, 0, SEEK_END);
        long lSize = ftell(pFile);
        if ( lSize <= 0 )
        {
            fclose(pFile);
            return false;
        }
        fseek(pFile, 0, SEEK_SET);
        aOut.resize((size_t)lSize);
        size_t cchRead = fread(&aOut[0], 1, (size_t)lSize, pFile);
        fclose(pFile);
        return cchRead == (size_t)lSize;
    }

    bool WritePatch(const char* pszPath, const SPendingPatch& patch)
    {
        FILE* pFile = NULL;
        if ( fopen_s(&pFile, pszPath, "r+b") != 0 || !pFile )
            return false;
        bool bOk = fseek(pFile, (long)patch.nOffset, SEEK_SET) == 0 &&
                   fwrite(&patch.abNew[0], 1, patch.abNew.size(), pFile) == patch.abNew.size();
        fclose(pFile);
        return bOk;
    }

    void JoinPath(char* pszPath, size_t cchPath, const char* pszDir, const char* pszName)
    {
        _snprintf_s(pszPath, cchPath, _TRUNCATE, "%s\\%s", pszDir, pszName);
    }

    bool GetExeDir(char* pszDir, size_t cchSize)
    {
        DWORD dwLength = GetModuleFileNameA(NULL, pszDir, (DWORD)cchSize);
        if ( !dwLength )
            return false;
        char* pszSlash = pszDir + dwLength;
        while ( pszSlash > pszDir && *pszSlash != '\\' && *pszSlash != '/' )
            --pszSlash;
        if ( pszSlash == pszDir )
        {
            strcpy(pszDir, ".");
            return true;
        }
        *pszSlash = '\0';
        return pszDir[0] != '\0';
    }

    bool ReadPackEntry(IFileManager* pFM, const char* pszPath, std::vector<BYTE>& aOut)
    {
        HANDLE hFile = pFM->Open(pszPath, GENERIC_READ, 0);
        if ( hFile == INVALID_HANDLE_VALUE )
            return false;
        aOut.clear();
        for ( ;; )
        {
            BYTE abChunk[8192];
            DWORD dwRead = 0;
            if ( !pFM->Read(hFile, abChunk, sizeof(abChunk), &dwRead) )
            {
                pFM->Close(hFile);
                return false;
            }
            if ( !dwRead )
                break;
            aOut.insert(aOut.end(), abChunk, abChunk + dwRead);
        }
        pFM->Close(hFile);
        return true;
    }

    // Per-entry backups of the swapped .bsr entries (a few hundred bytes each), so a swap
    // can be rolled back with --restore without copying the whole 3.2 GB pack. Format:
    // repeated [u32 nameLen][name][u32 dataLen][data].
    struct SEntryRecord
    {
        std::string       strName;
        std::vector<BYTE> aBytes;
    };

    bool ReadEntryBackup(const char* pszPath, std::vector<SEntryRecord>& aRecords)
    {
        aRecords.clear();
        FILE* pFile = NULL;
        if ( fopen_s(&pFile, pszPath, "rb") != 0 || !pFile )
            return false;
        for ( ;; )
        {
            DWORD dwNameLen = 0;
            if ( fread(&dwNameLen, 4, 1, pFile) != 1 || dwNameLen == 0 || dwNameLen > 512 )
                break;
            SEntryRecord record;
            record.strName.resize(dwNameLen);
            if ( dwNameLen && fread(&record.strName[0], 1, dwNameLen, pFile) != dwNameLen )
                break;
            DWORD dwDataLen = 0;
            if ( fread(&dwDataLen, 4, 1, pFile) != 1 || dwDataLen > 0x1000000 )
                break;
            record.aBytes.resize(dwDataLen);
            if ( dwDataLen && fread(&record.aBytes[0], 1, dwDataLen, pFile) != dwDataLen )
                break;
            aRecords.push_back(record);
        }
        fclose(pFile);
        return true;
    }

    bool EnsureEntryBackup(IFileManager* pFM, const char* pszTarget, const char* pszBackupPath)
    {
        std::vector<SEntryRecord> aRecords;
        ReadEntryBackup(pszBackupPath, aRecords);
        for ( size_t i = 0; i < aRecords.size(); ++i )
        {
            if ( aRecords[i].strName == pszTarget )
                return true;
        }
        std::vector<BYTE> aBytes;
        if ( !ReadPackEntry(pFM, pszTarget, aBytes) )
            return false;
        FILE* pFile = NULL;
        if ( fopen_s(&pFile, pszBackupPath, "ab") != 0 || !pFile )
            return false;
        DWORD dwNameLen = (DWORD)strlen(pszTarget);
        DWORD dwDataLen = (DWORD)aBytes.size();
        bool bOk = fwrite(&dwNameLen, 4, 1, pFile) == 1 &&
                   fwrite(pszTarget, 1, dwNameLen, pFile) == dwNameLen &&
                   fwrite(&dwDataLen, 4, 1, pFile) == 1 &&
                   (dwDataLen == 0 || fwrite(&aBytes[0], 1, dwDataLen, pFile) == dwDataLen);
        fclose(pFile);
        return bOk;
    }

    bool ReadLooseFile(const char* pszPath, std::vector<BYTE>& aOut)
    {
        FILE* pFile = NULL;
        if ( fopen_s(&pFile, pszPath, "rb") != 0 || !pFile )
            return false;
        fseek(pFile, 0, SEEK_END);
        long lSize = ftell(pFile);
        if ( lSize <= 0 )
        {
            fclose(pFile);
            return false;
        }
        fseek(pFile, 0, SEEK_SET);
        aOut.resize((size_t)lSize);
        size_t cchRead = fread(&aOut[0], 1, (size_t)lSize, pFile);
        fclose(pFile);
        return cchRead == (size_t)lSize;
    }

    // Replace one entry's bytes inside the pack and read it back to prove the swap. The
    // source comes from the same pack, or from a loose file (absolute path, or relative
    // to the client folder -- e.g. an extracted CharSelectAssets tree).
    bool SwapPackEntry(IFileManager* pFM, const char* pszSource, const char* pszTarget, const char* pszClientDir,
                       const char* pszPackName)
    {
        std::vector<BYTE> aBytes;
        if ( !ReadPackEntry(pFM, pszSource, aBytes) || aBytes.empty() )
        {
            char szLoosePath[MAX_PATH];
            JoinPath(szLoosePath, sizeof(szLoosePath), pszClientDir, pszSource);
            if ( !ReadLooseFile(pszSource, aBytes) && !ReadLooseFile(szLoosePath, aBytes) )
            {
                printf("  FAIL: source %s is neither in %s nor a loose file\n", pszSource, pszPackName);
                return false;
            }
            printf("  source is a loose file: %s\n", pszSource);
        }
        HANDLE hFile = pFM->CreateWriteFile(pszTarget, (DWORD)aBytes.size());
        if ( hFile == INVALID_HANDLE_VALUE )
        {
            printf("  FAIL: cannot create entry %s in %s\n", pszTarget, pszPackName);
            return false;
        }
        DWORD dwWritten = 0;
        bool bOk = pFM->Write(hFile, &aBytes[0], (DWORD)aBytes.size(), &dwWritten) &&
                   dwWritten == (DWORD)aBytes.size();
        pFM->Close(hFile);
        if ( !bOk )
        {
            printf("  FAIL: writing %s into %s\n", pszTarget, pszPackName);
            return false;
        }
        std::vector<BYTE> aVerify;
        if ( !ReadPackEntry(pFM, pszTarget, aVerify) || aVerify != aBytes )
        {
            printf("  FAIL: read-back of %s does not match the source bytes\n", pszTarget);
            return false;
        }
        printf("  %s: %s <- %s (%d bytes, verified)\n", pszPackName, pszTarget, pszSource, (int)aBytes.size());
        return true;
    }

    // --restore: put back the original sro_client.exe (from its backup copy) and every
    // swapped Data.pk2 entry (from charselect-entry-backup.bin), then drop the state file.
    int RestoreClient(const char* pszClientDir)
    {
        char szExePath[MAX_PATH], szExeBackupPath[MAX_PATH], szStatePath[MAX_PATH];
        char szDataPath[MAX_PATH], szDllPath[MAX_PATH], szEntryBackupPath[MAX_PATH];
        JoinPath(szExePath, sizeof(szExePath), pszClientDir, "sro_client.exe");
        JoinPath(szExeBackupPath, sizeof(szExeBackupPath), pszClientDir, "sro_client_original_backup.exe");
        JoinPath(szStatePath, sizeof(szStatePath), pszClientDir, "charselect-apply-state.json");
        JoinPath(szDataPath, sizeof(szDataPath), pszClientDir, "Data.pk2");
        JoinPath(szDllPath, sizeof(szDllPath), pszClientDir, "GFXFileManager.dll");
        JoinPath(szEntryBackupPath, sizeof(szEntryBackupPath), pszClientDir, "charselect-entry-backup.bin");

        bool bRestored = false;
        if ( GetFileAttributesA(szExeBackupPath) != INVALID_FILE_ATTRIBUTES )
        {
            if ( !CopyFileA(szExeBackupPath, szExePath, FALSE) )
            {
                printf("FAIL: cannot restore sro_client.exe from its backup\n");
                return 1;
            }
            printf("restored sro_client.exe from sro_client_original_backup.exe\n");
            bRestored = true;
        }
        DeleteFileA(szStatePath);

        std::vector<SEntryRecord> aRecords;
        if ( ReadEntryBackup(szEntryBackupPath, aRecords) && !aRecords.empty() )
        {
            CAutoFileManager autoFM;
            if ( !autoFM.LoadDll(szDllPath) )
            {
                printf("FAIL: cannot load %s\n", szDllPath);
                return 1;
            }
            IFileManager* pFM = autoFM.CreateObject(szDataPath, 1, 1, (DWORD)FMErrorCallback, "169841");
            if ( !pFM )
            {
                printf("FAIL: cannot open %s read/write through GFXFileManager.dll\n", szDataPath);
                return 1;
            }
            bool bOk = true;
            for ( size_t i = 0; i < aRecords.size() && bOk; ++i )
            {
                const SEntryRecord& record = aRecords[i];
                HANDLE hFile = pFM->CreateWriteFile(record.strName.c_str(), (DWORD)record.aBytes.size());
                if ( hFile == INVALID_HANDLE_VALUE )
                {
                    printf("FAIL: cannot recreate entry %s in Data.pk2\n", record.strName.c_str());
                    bOk = false;
                    break;
                }
                DWORD dwWritten = 0;
                bOk = pFM->Write(hFile, &record.aBytes[0], (DWORD)record.aBytes.size(), &dwWritten) &&
                      dwWritten == (DWORD)record.aBytes.size();
                pFM->Close(hFile);
                if ( !bOk )
                {
                    printf("FAIL: restoring entry %s into Data.pk2\n", record.strName.c_str());
                    break;
                }
                std::vector<BYTE> aVerify;
                if ( !ReadPackEntry(pFM, record.strName.c_str(), aVerify) || aVerify != record.aBytes )
                {
                    printf("FAIL: read-back of restored %s does not match\n", record.strName.c_str());
                    bOk = false;
                    break;
                }
                printf("  Data.pk2: restored %s (%d bytes, verified)\n", record.strName.c_str(), (int)record.aBytes.size());
            }
            autoFM.ReleaseObject(pFM);
            if ( !bOk )
                return 1;
            bRestored = true;
        }

        if ( !bRestored )
            printf("nothing to restore (no backups found in %s)\n", pszClientDir);
        else
            printf("restored. sro_client.exe and Data.pk2 in %s are back to the original scene.\n", pszClientDir);
        return 0;
    }
}

// Diagnostic: CharSelectApply --dump <pk2> <entry> <outFile>
// Writes one pack entry to a loose file (read-only open).
int DumpEntry(int argc, char* argv[])
{
    if ( argc != 5 )
    {
        printf("usage: CharSelectApply --dump <pk2> <entry> <outFile>\n");
        return 2;
    }
    const char* pszPack = argv[2];
    char szDllPath[MAX_PATH];
    _snprintf_s(szDllPath, sizeof(szDllPath), _TRUNCATE, "%s", pszPack);
    char* pszSlash = szDllPath + strlen(szDllPath);
    while ( pszSlash > szDllPath && *pszSlash != '\\' && *pszSlash != '/' )
        --pszSlash;
    if ( pszSlash > szDllPath )
        strcpy(pszSlash + 1, "GFXFileManager.dll");
    else
        _snprintf_s(szDllPath, sizeof(szDllPath), _TRUNCATE, "GFXFileManager.dll");

    CAutoFileManager autoFM;
    if ( !autoFM.LoadDll(szDllPath) )
    {
        printf("FAIL: cannot load %s\n", szDllPath);
        return 1;
    }
    IFileManager* pFM = autoFM.CreateObject(pszPack, 1, 0, (DWORD)FMErrorCallback, "169841");
    if ( !pFM )
    {
        printf("FAIL: cannot open %s read-only\n", pszPack);
        return 1;
    }
    std::vector<BYTE> aBytes;
    bool bOk = ReadPackEntry(pFM, argv[3], aBytes);
    autoFM.ReleaseObject(pFM);
    if ( !bOk )
    {
        printf("FAIL: entry %s not readable in %s\n", argv[3], pszPack);
        return 1;
    }
    FILE* pFile = NULL;
    if ( fopen_s(&pFile, argv[4], "wb") != 0 || !pFile )
    {
        printf("FAIL: cannot write %s\n", argv[4]);
        return 1;
    }
    bool bWrote = aBytes.empty() || fwrite(&aBytes[0], 1, aBytes.size(), pFile) == aBytes.size();
    fclose(pFile);
    printf("%s -> %s (%d bytes)\n", argv[3], argv[4], (int)aBytes.size());
    return bWrote ? 0 : 1;
}

// Diagnostic: CharSelectApply --probe <pk2> <entry> [entry...]
// Opens the pack read-only through the GFXFileManager.dll next to it and reports which
// entries can be read (and their size). Exit code 0 always; the output is the result.
int ProbePack(int argc, char* argv[])
{
    if ( argc < 4 )
    {
        printf("usage: CharSelectApply --probe <pk2> <entry> [entry...]\n");
        return 2;
    }
    const char* pszPack = argv[2];
    char szDllPath[MAX_PATH];
    _snprintf_s(szDllPath, sizeof(szDllPath), _TRUNCATE, "%s", pszPack);
    char* pszSlash = szDllPath + strlen(szDllPath);
    while ( pszSlash > szDllPath && *pszSlash != '\\' && *pszSlash != '/' )
        --pszSlash;
    if ( pszSlash > szDllPath )
        strcpy(pszSlash + 1, "GFXFileManager.dll");
    else
        _snprintf_s(szDllPath, sizeof(szDllPath), _TRUNCATE, "GFXFileManager.dll");

    CAutoFileManager autoFM;
    if ( !autoFM.LoadDll(szDllPath) )
    {
        printf("FAIL: cannot load %s\n", szDllPath);
        return 1;
    }
    IFileManager* pFM = autoFM.CreateObject(pszPack, 1, 0, (DWORD)FMErrorCallback, "169841");
    if ( !pFM )
    {
        printf("FAIL: cannot open %s read-only\n", pszPack);
        return 1;
    }
    for ( int i = 3; i < argc; ++i )
    {
        std::vector<BYTE> aBytes;
        if ( ReadPackEntry(pFM, argv[i], aBytes) )
            printf("OK   %s (%d bytes)\n", argv[i], (int)aBytes.size());
        else
            printf("FAIL %s\n", argv[i]);
    }
    autoFM.ReleaseObject(pFM);
    return 0;
}

int main(int argc, char* argv[])
{
    if ( argc >= 2 && strcmp(argv[1], "--probe") == 0 )
        return ProbePack(argc, argv);
    if ( argc >= 2 && strcmp(argv[1], "--dump") == 0 )
        return DumpEntry(argc, argv);
    if ( argc >= 2 && strcmp(argv[1], "--restore") == 0 )
    {
        char szDir[MAX_PATH];
        if ( argc == 3 )
            _snprintf_s(szDir, sizeof(szDir), _TRUNCATE, "%s", argv[2]);
        else if ( argc == 2 )
        {
            if ( !GetExeDir(szDir, sizeof(szDir)) )
                return 2;
        }
        else
        {
            printf("usage: CharSelectApply --restore [clientDir]\n");
            return 2;
        }
        return RestoreClient(szDir);
    }
    char szClientDir[MAX_PATH];
    if ( argc == 2 )
    {
        _snprintf_s(szClientDir, sizeof(szClientDir), _TRUNCATE, "%s", argv[1]);
    }
    else if ( argc == 1 )
    {
        DWORD dwLength = GetModuleFileNameA(NULL, szClientDir, sizeof(szClientDir));
        if ( !dwLength )
            return 2;
        char* pszSlash = szClientDir + dwLength;
        while ( pszSlash > szClientDir && *pszSlash != '\\' && *pszSlash != '/' )
            --pszSlash;
        *pszSlash = '\0';
        if ( szClientDir[0] == '\0' )
            strcpy(szClientDir, ".");
    }
    else
    {
        printf("usage: CharSelectApply.exe [clientDir] | --restore [clientDir] | --probe <pk2> <entry>...\n");
        return 2;
    }

    char szExePath[MAX_PATH], szProfilePath[MAX_PATH], szStatePath[MAX_PATH];
    char szDataPath[MAX_PATH], szDllPath[MAX_PATH];
    JoinPath(szExePath, sizeof(szExePath), szClientDir, "sro_client.exe");
    JoinPath(szProfilePath, sizeof(szProfilePath), szClientDir, "charselect-profile.json");
    JoinPath(szStatePath, sizeof(szStatePath), szClientDir, "charselect-apply-state.json");
    JoinPath(szDataPath, sizeof(szDataPath), szClientDir, "Data.pk2");
    JoinPath(szDllPath, sizeof(szDllPath), szClientDir, "GFXFileManager.dll");

    CCharSelectProfile profile;
    if ( !profile.LoadFromFile(szProfilePath) )
        printf("note: %s not found or empty -- applying the original values\n", szProfilePath);

    CCharSelectProfile oldProfile;
    bool bHasState = oldProfile.LoadFromFile(szStatePath);
    if ( !bHasState )
        printf("note: no apply state yet -- searching the exe for the original values\n");

    // The profile as it will be recorded in the state file: fields that could not be
    // patched in the original keep their currently-applied values.
    CCharSelectProfile applied(oldProfile);

    std::vector<BYTE> aExe;
    if ( !ReadWholeFile(szExePath, aExe) )
    {
        printf("FAIL: cannot read %s\n", szExePath);
        return 1;
    }

    SApplyReport report;
    std::vector<SPendingPatch> aPatches;

    // Camera key blocks.
    {
        float afOld[8], afNew[8];
        CameraKeyFloats(oldProfile.RowCameraKey(0), afOld);
        CameraKeyFloats(profile.RowCameraKey(0), afNew);
        if ( AddBlockPatch(aExe, "kRowCam0", afOld, afNew, 8, aPatches, report) )
        {
            applied.fRowCam0Time = profile.fRowCam0Time;
            applied.fRowCam0X = profile.fRowCam0X; applied.fRowCam0Y = profile.fRowCam0Y; applied.fRowCam0Z = profile.fRowCam0Z;
            applied.fRowCam0Pitch = profile.fRowCam0Pitch; applied.fRowCam0Yaw = profile.fRowCam0Yaw;
            applied.fRowCam0Roll = profile.fRowCam0Roll; applied.fRowCam0Dist = profile.fRowCam0Dist;
        }
        CameraKeyFloats(oldProfile.RowCameraKey(1), afOld);
        CameraKeyFloats(profile.RowCameraKey(1), afNew);
        if ( AddBlockPatch(aExe, "kRowCam1", afOld, afNew, 8, aPatches, report) )
        {
            applied.fRowCam1Time = profile.fRowCam1Time;
            applied.fRowCam1X = profile.fRowCam1X; applied.fRowCam1Y = profile.fRowCam1Y; applied.fRowCam1Z = profile.fRowCam1Z;
            applied.fRowCam1Pitch = profile.fRowCam1Pitch; applied.fRowCam1Yaw = profile.fRowCam1Yaw;
            applied.fRowCam1Roll = profile.fRowCam1Roll; applied.fRowCam1Dist = profile.fRowCam1Dist;
        }
        for ( int i = 0; i < 4; ++i )
        {
            char szName[32];
            _snprintf_s(szName, sizeof(szName), _TRUNCATE, "kRaceCam%d", i);
            CameraKeyFloats(oldProfile.RaceCameraKey(i), afOld);
            CameraKeyFloats(profile.RaceCameraKey(i), afNew);
            if ( !AddBlockPatch(aExe, szName, afOld, afNew, 8, aPatches, report) )
                continue;
            const CCharSelectProfile& src = profile;
            CCharSelectProfile& dst = applied;
            switch ( i )
            {
            case 0:
                dst.fRaceCam0Time = src.fRaceCam0Time;
                dst.fRaceCam0X = src.fRaceCam0X; dst.fRaceCam0Y = src.fRaceCam0Y; dst.fRaceCam0Z = src.fRaceCam0Z;
                dst.fRaceCam0Pitch = src.fRaceCam0Pitch; dst.fRaceCam0Yaw = src.fRaceCam0Yaw;
                dst.fRaceCam0Roll = src.fRaceCam0Roll; dst.fRaceCam0Dist = src.fRaceCam0Dist;
                break;
            case 1:
                dst.fRaceCam1Time = src.fRaceCam1Time;
                dst.fRaceCam1X = src.fRaceCam1X; dst.fRaceCam1Y = src.fRaceCam1Y; dst.fRaceCam1Z = src.fRaceCam1Z;
                dst.fRaceCam1Pitch = src.fRaceCam1Pitch; dst.fRaceCam1Yaw = src.fRaceCam1Yaw;
                dst.fRaceCam1Roll = src.fRaceCam1Roll; dst.fRaceCam1Dist = src.fRaceCam1Dist;
                break;
            case 2:
                dst.fRaceCam2Time = src.fRaceCam2Time;
                dst.fRaceCam2X = src.fRaceCam2X; dst.fRaceCam2Y = src.fRaceCam2Y; dst.fRaceCam2Z = src.fRaceCam2Z;
                dst.fRaceCam2Pitch = src.fRaceCam2Pitch; dst.fRaceCam2Yaw = src.fRaceCam2Yaw;
                dst.fRaceCam2Roll = src.fRaceCam2Roll; dst.fRaceCam2Dist = src.fRaceCam2Dist;
                break;
            default:
                dst.fRaceCam3Time = src.fRaceCam3Time;
                dst.fRaceCam3X = src.fRaceCam3X; dst.fRaceCam3Y = src.fRaceCam3Y; dst.fRaceCam3Z = src.fRaceCam3Z;
                dst.fRaceCam3Pitch = src.fRaceCam3Pitch; dst.fRaceCam3Yaw = src.fRaceCam3Yaw;
                dst.fRaceCam3Roll = src.fRaceCam3Roll; dst.fRaceCam3Dist = src.fRaceCam3Dist;
                break;
            }
        }
    }

    // Slot blocks.
    {
        float afOld[4] = { oldProfile.fSlotFirstX, oldProfile.fSlotFirstY, oldProfile.fSlotFirstZ, oldProfile.fSlotFirstYaw };
        float afNew[4] = { profile.fSlotFirstX, profile.fSlotFirstY, profile.fSlotFirstZ, profile.fSlotFirstYaw };
        if ( AddBlockPatch(aExe, "kSlotFirst", afOld, afNew, 4, aPatches, report) )
        {
            applied.fSlotFirstX = profile.fSlotFirstX; applied.fSlotFirstY = profile.fSlotFirstY;
            applied.fSlotFirstZ = profile.fSlotFirstZ; applied.fSlotFirstYaw = profile.fSlotFirstYaw;
        }
        float afOldLast[4] = { oldProfile.fSlotLastX, oldProfile.fSlotLastY, oldProfile.fSlotLastZ, oldProfile.fSlotLastYaw };
        float afNewLast[4] = { profile.fSlotLastX, profile.fSlotLastY, profile.fSlotLastZ, profile.fSlotLastYaw };
        if ( AddBlockPatch(aExe, "kSlotLast", afOldLast, afNewLast, 4, aPatches, report) )
        {
            applied.fSlotLastX = profile.fSlotLastX; applied.fSlotLastY = profile.fSlotLastY;
            applied.fSlotLastZ = profile.fSlotLastZ; applied.fSlotLastYaw = profile.fSlotLastYaw;
        }
    }

    // Pooled singles: box and idols.
    Single(aExe, "kBoxPosX", oldProfile.fBoxPosX, profile.fBoxPosX, aPatches, report, &applied.fBoxPosX);
    Single(aExe, "kBoxPosZ", oldProfile.fBoxPosZ, profile.fBoxPosZ, aPatches, report, &applied.fBoxPosZ);
    Single(aExe, "kIdolEuropePosX", oldProfile.fIdolEuropePosX, profile.fIdolEuropePosX, aPatches, report, &applied.fIdolEuropePosX);
    Single(aExe, "kIdolEuropePosZ", oldProfile.fIdolEuropePosZ, profile.fIdolEuropePosZ, aPatches, report, &applied.fIdolEuropePosZ);
    Single(aExe, "kIdolEuropeYaw", oldProfile.fIdolEuropeYaw, profile.fIdolEuropeYaw, aPatches, report, &applied.fIdolEuropeYaw);
    Single(aExe, "kIdolChinaPosX", oldProfile.fIdolChinaPosX, profile.fIdolChinaPosX, aPatches, report, &applied.fIdolChinaPosX);
    Single(aExe, "kIdolChinaYaw", oldProfile.fIdolChinaYaw, profile.fIdolChinaYaw, aPatches, report, &applied.fIdolChinaYaw);
    Single(aExe, "kIdolLizardPosX", oldProfile.fIdolLizardPosX, profile.fIdolLizardPosX, aPatches, report, &applied.fIdolLizardPosX);

    // The confirm-camera singles.
    Single(aExe, "kConfirmCamEuropeX", oldProfile.fConfirmCamEuropeX, profile.fConfirmCamEuropeX, aPatches, report, &applied.fConfirmCamEuropeX);
    Single(aExe, "kConfirmCamEuropeY", oldProfile.fConfirmCamEuropeY, profile.fConfirmCamEuropeY, aPatches, report, &applied.fConfirmCamEuropeY);
    Single(aExe, "kConfirmCamEuropeZ", oldProfile.fConfirmCamEuropeZ, profile.fConfirmCamEuropeZ, aPatches, report, &applied.fConfirmCamEuropeZ);
    Single(aExe, "kConfirmCamChinaX", oldProfile.fConfirmCamChinaX, profile.fConfirmCamChinaX, aPatches, report, &applied.fConfirmCamChinaX);
    Single(aExe, "kConfirmCamChinaY", oldProfile.fConfirmCamChinaY, profile.fConfirmCamChinaY, aPatches, report, &applied.fConfirmCamChinaY);
    Single(aExe, "kConfirmCamChinaZ", oldProfile.fConfirmCamChinaZ, profile.fConfirmCamChinaZ, aPatches, report, &applied.fConfirmCamChinaZ);

    // Shared entries: one pooled -20.0 for every Y, one 651.6 for China/Lizard Z.
    if ( profile.fBoxPosY == profile.fIdolEuropePosY &&
         profile.fBoxPosY == profile.fIdolChinaPosY &&
         profile.fBoxPosY == profile.fIdolLizardPosY )
    {
        if ( AddSinglePatch(aExe, "kBoxPosY/kIdol*PosY (shared)", oldProfile.fBoxPosY, profile.fBoxPosY,
                            kPoolBegin, kPoolEnd, aPatches, report) )
        {
            applied.fBoxPosY = profile.fBoxPosY;
            applied.fIdolEuropePosY = profile.fIdolEuropePosY;
            applied.fIdolChinaPosY = profile.fIdolChinaPosY;
            applied.fIdolLizardPosY = profile.fIdolLizardPosY;
        }
    }
    else
    {
        report.Skipped("kBoxPosY/kIdol*PosY", "the original pools one -20.0 entry for all four Y values; they cannot diverge");
    }
    if ( profile.fIdolChinaPosZ == profile.fIdolLizardPosZ )
    {
        if ( AddSinglePatch(aExe, "kIdolChinaPosZ/kIdolLizardPosZ (shared)", oldProfile.fIdolChinaPosZ,
                            profile.fIdolChinaPosZ, kPoolBegin, kPoolEnd, aPatches, report) )
        {
            applied.fIdolChinaPosZ = profile.fIdolChinaPosZ;
            applied.fIdolLizardPosZ = profile.fIdolLizardPosZ;
        }
    }
    else
    {
        report.Skipped("kIdolChinaPosZ/kIdolLizardPosZ", "the original pools one 651.6 entry for both Z values; they cannot diverge");
    }

    // Region id: two `push imm32` instructions.
    if ( profile.nSelectRegionId == oldProfile.nSelectRegionId )
    {
        report.Applied("kSelectRegionId (already current)");
        applied.nSelectRegionId = profile.nSelectRegionId;
    }
    else
    {
        BYTE abNeedle[5];
        abNeedle[0] = 0x68;
        memcpy(&abNeedle[1], &oldProfile.nSelectRegionId, 4);
        std::vector<BYTE> abPattern(abNeedle, abNeedle + sizeof(abNeedle));
        std::vector<size_t> aHits = FindAll(aExe, abPattern, 0, aExe.size());
        if ( aHits.size() != 2 )
        {
            report.Error("kSelectRegionId", "the two push instructions for the current region id were not found exactly twice");
        }
        else
        {
            for ( size_t i = 0; i < aHits.size(); ++i )
            {
                SPendingPatch patch;
                patch.strName = "kSelectRegionId";
                patch.nOffset = aHits[i] + 1;
                patch.abNew.resize(4);
                memcpy(&patch.abNew[0], &profile.nSelectRegionId, 4);
                aPatches.push_back(patch);
            }
            report.Applied("kSelectRegionId");
            applied.nSelectRegionId = profile.nSelectRegionId;
        }
    }

    // Region centre: one shared 920.0f for X and Z (all outer screens use it).
    if ( profile.fRegionCentreX == profile.fRegionCentreZ )
    {
        if ( AddSinglePatch(aExe, "kRegionCentreX/Z (shared, also title/create)", oldProfile.fRegionCentreX,
                            profile.fRegionCentreX, 0, aExe.size(), aPatches, report) )
        {
            applied.fRegionCentreX = profile.fRegionCentreX;
            applied.fRegionCentreZ = profile.fRegionCentreZ;
        }
    }
    else
    {
        report.Skipped("kRegionCentreX/Z", "the original pools one 920.0 entry for X and Z; they cannot diverge");
    }
    report.Skipped("kRegionCentreY", "0.0 is not locatable in the original; the centre Y stays 0");
    report.Skipped("kBoxYaw/kIdolLizardYaw", "3.0 is not uniquely locatable in the original pool");
    report.Skipped("kFocus*/kRowCameraSeconds/kRaceCameraSeconds", "instruction literals in the original code, not patchable constants");
    report.Skipped("k*AnimIndex/k*AnimSpeed/k*Enabled", "no equivalent in the original binary (model swaps below still apply)");

    if ( !report.aErrors.empty() )
    {
        printf("FAIL: verification failed, nothing was written:\n");
        for ( size_t i = 0; i < report.aErrors.size(); ++i )
            printf("  %s\n", report.aErrors[i].c_str());
        return 1;
    }

    // Model swaps in Data.pk2 (the res\interface\*.bsr entries live there, resolved by the
    // resource manager across packs; before the exe write, so a pack failure aborts cleanly).
    {
        CCharSelectProfile def;
        struct SModelSwap { const char* pszTarget; const std::string* pstrProfileModel; const std::string* pstrDefaultModel; };
        const SModelSwap aSwaps[4] =
        {
            { "res\\interface\\box.bsr", &profile.strBoxModel, &def.strBoxModel },
            { "res\\interface\\interface_idol_europe.bsr", &profile.strIdolEuropeModel, &def.strIdolEuropeModel },
            { "res\\interface\\interface_idol_china.bsr", &profile.strIdolChinaModel, &def.strIdolChinaModel },
            { "res\\interface\\interface_lizard.bsr", &profile.strIdolLizardModel, &def.strIdolLizardModel },
        };
        bool bAnySwap = false;
        for ( int i = 0; i < 4; ++i )
            bAnySwap = bAnySwap || (*aSwaps[i].pstrProfileModel != *aSwaps[i].pstrDefaultModel);
        if ( bAnySwap )
        {
            // Per-entry backups (not a 3.2 GB pack copy): each entry's original bytes are
            // recorded before its first swap, for --restore.
            char szEntryBackupPath[MAX_PATH];
            JoinPath(szEntryBackupPath, sizeof(szEntryBackupPath), szClientDir, "charselect-entry-backup.bin");
            CAutoFileManager autoFM;
            if ( !autoFM.LoadDll(szDllPath) )
            {
                printf("FAIL: cannot load %s\n", szDllPath);
                return 1;
            }
            IFileManager* pFM = autoFM.CreateObject(szDataPath, 1, 1, (DWORD)FMErrorCallback, "169841");
            if ( !pFM )
            {
                printf("FAIL: cannot open %s read/write through GFXFileManager.dll\n", szDataPath);
                return 1;
            }
            bool bOk = true;
            for ( int i = 0; i < 4 && bOk; ++i )
            {
                if ( *aSwaps[i].pstrProfileModel == *aSwaps[i].pstrDefaultModel )
                    continue;
                if ( !EnsureEntryBackup(pFM, aSwaps[i].pszTarget, szEntryBackupPath) )
                {
                    printf("FAIL: cannot record the original bytes of %s (entry backup)\n", aSwaps[i].pszTarget);
                    return 1;
                }
                bOk = SwapPackEntry(pFM, aSwaps[i].pstrProfileModel->c_str(), aSwaps[i].pszTarget, szClientDir, "Data.pk2");
            }
            autoFM.ReleaseObject(pFM);
            if ( !bOk )
            {
                printf("FAIL: Data.pk2 swap failed; sro_client.exe was not patched\n");
                return 1;
            }
        }
    }

    // Exe patches.
    if ( !aPatches.empty() )
    {
        char szBackupPath[MAX_PATH];
        JoinPath(szBackupPath, sizeof(szBackupPath), szClientDir, "sro_client_original_backup.exe");
        if ( GetFileAttributesA(szBackupPath) == INVALID_FILE_ATTRIBUTES )
        {
            printf("backing up sro_client.exe -> sro_client_original_backup.exe\n");
            if ( !CopyFileA(szExePath, szBackupPath, TRUE) )
            {
                printf("FAIL: cannot back up sro_client.exe\n");
                return 1;
            }
        }
        for ( size_t i = 0; i < aPatches.size(); ++i )
        {
            if ( !WritePatch(szExePath, aPatches[i]) )
            {
                printf("FAIL: writing patch %s at offset 0x%X\n", aPatches[i].strName.c_str(), (unsigned)aPatches[i].nOffset);
                return 1;
            }
        }
        printf("patched %d edit(s) into sro_client.exe\n", (int)aPatches.size());
    }
    else
    {
        printf("sro_client.exe already carries these values\n");
    }

    if ( !applied.SaveToFile(szStatePath) )
    {
        printf("FAIL: cannot write state file %s (exe/pack changes are applied; delete any stale state file)\n", szStatePath);
        return 1;
    }

    printf("applied:\n");
    for ( size_t i = 0; i < report.aApplied.size(); ++i )
        printf("  %s\n", report.aApplied[i].c_str());
    if ( !report.aSkipped.empty() )
    {
        printf("skipped (original-binary limits):\n");
        for ( size_t i = 0; i < report.aSkipped.size(); ++i )
            printf("  %s\n", report.aSkipped[i].c_str());
    }
    printf("done. The original sro_client.exe + Data.pk2 in %s now show the edited scene.\n", szClientDir);
    return 0;
}
