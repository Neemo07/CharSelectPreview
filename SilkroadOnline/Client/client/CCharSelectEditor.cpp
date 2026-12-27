#include "CCharSelectEditor.h"

#include <stdio.h>      // _snprintf_s
#include <stdlib.h>     // strtod / strtol
#include <string.h>     // strlen / memset
#include <math.h>       // fabsf
#include "CCharSelectProfile.h"
#include "CPSCharacterSelect.h"   // ApplyLiveProfile

// The preview scene editor (not in the original), modernized: dark theme, collapsible
// sections, and a slider beside every numeric field. Numeric edits and slider drags
// apply live; model paths apply on focus loss. Owner-drawn throughout (buttons,
// section headers, checkboxes, sliders) so the client needs no extra dependencies.

namespace
{
    const char* const kEditorClass = "VSROCharSelectEditor";
    const char* const kSliderClass = "VSROCharSelectSlider";
    const int         kButtonsHeight = 38;

    const COLORREF kColorBg = RGB(32, 33, 36);
    const COLORREF kColorEditBg = RGB(38, 39, 43);
    const COLORREF kColorHeaderBg = RGB(43, 45, 52);
    const COLORREF kColorButtonBg = RGB(52, 54, 60);
    const COLORREF kColorAccent = RGB(0, 120, 215);
    const COLORREF kColorText = RGB(235, 235, 235);
    const COLORREF kColorTextDim = RGB(170, 172, 178);
    const COLORREF kColorTrack = RGB(62, 64, 70);

    const UINT WM_SLIDER_LIVE = WM_USER + 100;      // wParam: 1000+field, lParam: float bits
    const UINT WM_SLIDER_RELEASED = WM_USER + 101;  // wParam: 1000+field (drag ended: commit point)
    const UINT SLM_SETVALUE = WM_USER + 201;        // lParam: float bits
    const UINT SLM_SETRANGE_MIN = WM_USER + 202;    // lParam: float bits
    const UINT SLM_SETRANGE_MAX = WM_USER + 203;    // lParam: float bits
    const UINT SLM_SETFIELD = WM_USER + 204;        // wParam: field index

    float FloatFromBits(LPARAM lParam)
    {
        float fValue;
        DWORD dwBits = (DWORD)lParam;
        memcpy(&fValue, &dwBits, sizeof(fValue));
        return fValue;
    }

    LPARAM BitsFromFloat(float fValue)
    {
        DWORD dwBits;
        memcpy(&dwBits, &fValue, sizeof(dwBits));
        return (LPARAM)dwBits;
    }

    // --- the slider control -----------------------------------------------------------

    struct SSliderState
    {
        float fMin, fMax, fValue;
        bool  bInt;
        bool  bDragging;
        int   nFieldIndex;
    };

    float SliderSnap(SSliderState* pState, float fValue)
    {
        if ( fValue < pState->fMin )
            fValue = pState->fMin;
        if ( fValue > pState->fMax )
            fValue = pState->fMax;
        if ( pState->bInt )
            fValue = (float)(int)(fValue + 0.5f);
        else
            fValue = (float)((int)(fValue * 100.0f + (fValue >= 0.0f ? 0.5f : -0.5f))) / 100.0f;
        return fValue;
    }

    void SliderSetValue(HWND hwnd, SSliderState* pState, float fValue, bool bNotify)
    {
        fValue = SliderSnap(pState, fValue);
        if ( fValue == pState->fValue && !bNotify )
            return;
        pState->fValue = fValue;
        InvalidateRect(hwnd, NULL, FALSE);
        if ( bNotify && pState->nFieldIndex >= 0 )
        {
            HWND hwndRoot = GetAncestor(hwnd, GA_ROOT);
            if ( hwndRoot )
                SendMessageA(hwndRoot, WM_SLIDER_LIVE, (WPARAM)(1000 + pState->nFieldIndex), BitsFromFloat(fValue));
        }
    }

    void SliderSetFromX(HWND hwnd, SSliderState* pState, int x)
    {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int nPad = 10;
        int nSpan = (rc.right - 2 * nPad);
        if ( nSpan <= 0 )
            return;
        float fFrac = (float)(x - nPad) / (float)nSpan;
        if ( fFrac < 0.0f )
            fFrac = 0.0f;
        if ( fFrac > 1.0f )
            fFrac = 1.0f;
        SliderSetValue(hwnd, pState, pState->fMin + fFrac * (pState->fMax - pState->fMin), true);
    }

    LRESULT CALLBACK SliderWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        SSliderState* pState = (SSliderState*)(LONG_PTR)GetWindowLongA(hwnd, GWL_USERDATA);
        switch ( uMsg )
        {
        case WM_NCCREATE:
        {
            pState = new SSliderState;
            memset(pState, 0, sizeof(*pState));
            pState->fMin = 0.0f;
            pState->fMax = 1.0f;
            pState->nFieldIndex = -1;
            SetWindowLongA(hwnd, GWL_USERDATA, (LONG)(LONG_PTR)pState);
            return DefWindowProcA(hwnd, uMsg, wParam, lParam);
        }
        case WM_DESTROY:
            delete pState;
            SetWindowLongA(hwnd, GWL_USERDATA, 0);
            return 0;
        case SLM_SETVALUE:
            if ( pState )
                SliderSetValue(hwnd, pState, FloatFromBits(lParam), false);
            return 0;
        case SLM_SETRANGE_MIN:
            if ( pState )
                pState->fMin = FloatFromBits(lParam);
            return 0;
        case SLM_SETRANGE_MAX:
            if ( pState )
                pState->fMax = FloatFromBits(lParam);
            return 0;
        case SLM_SETFIELD:
            if ( pState )
            {
                pState->nFieldIndex = (int)wParam;
                pState->bInt = HIWORD(lParam) != 0;
            }
            return 0;
        case WM_PAINT:
        {
            if ( !pState )
                return DefWindowProcA(hwnd, uMsg, wParam, lParam);
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if ( rc.right <= 0 || rc.bottom <= 0 )
            {
                EndPaint(hwnd, &ps);
                return 0;
            }
            HDC hMem = CreateCompatibleDC(hdc);
            HBITMAP hBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
            HBITMAP hOld = (HBITMAP)SelectObject(hMem, hBitmap);

            HBRUSH hBrushBg = CreateSolidBrush(kColorBg);
            FillRect(hMem, &rc, hBrushBg);
            DeleteObject(hBrushBg);

            const int nPad = 10;
            const int nMid = rc.bottom / 2;
            int nSpan = rc.right - 2 * nPad;
            float fFrac = (pState->fMax > pState->fMin)
                ? (pState->fValue - pState->fMin) / (pState->fMax - pState->fMin) : 0.0f;
            if ( fFrac < 0.0f )
                fFrac = 0.0f;
            if ( fFrac > 1.0f )
                fFrac = 1.0f;
            int nThumbX = nPad + (int)(fFrac * (float)nSpan + 0.5f);

            HBRUSH hBrushTrack = CreateSolidBrush(kColorTrack);
            HPEN hPenTrack = CreatePen(PS_SOLID, 1, kColorTrack);
            HGDIOBJ hOldBrush = SelectObject(hMem, hBrushTrack);
            HGDIOBJ hOldPen = SelectObject(hMem, hPenTrack);
            RoundRect(hMem, nPad, nMid - 2, nPad + nSpan, nMid + 2, 4, 4);
            SelectObject(hMem, hOldBrush);
            SelectObject(hMem, hOldPen);
            DeleteObject(hBrushTrack);
            DeleteObject(hPenTrack);

            if ( nThumbX > nPad )
            {
                HBRUSH hBrushFill = CreateSolidBrush(kColorAccent);
                HPEN hPenFill = CreatePen(PS_SOLID, 1, kColorAccent);
                hOldBrush = SelectObject(hMem, hBrushFill);
                hOldPen = SelectObject(hMem, hPenFill);
                RoundRect(hMem, nPad, nMid - 2, nThumbX, nMid + 2, 4, 4);
                SelectObject(hMem, hOldBrush);
                SelectObject(hMem, hPenFill);
                DeleteObject(hBrushFill);
                DeleteObject(hPenFill);
            }

            int nRadius = pState->bDragging ? 9 : 8;
            HBRUSH hBrushThumb = CreateSolidBrush(RGB(240, 240, 240));
            HPEN hPenThumb = CreatePen(PS_SOLID, 1, pState->bDragging ? kColorAccent : RGB(150, 152, 158));
            hOldBrush = SelectObject(hMem, hBrushThumb);
            hOldPen = SelectObject(hMem, hPenThumb);
            Ellipse(hMem, nThumbX - nRadius, nMid - nRadius, nThumbX + nRadius, nMid + nRadius);
            SelectObject(hMem, hOldBrush);
            SelectObject(hMem, hPenThumb);
            DeleteObject(hBrushThumb);
            DeleteObject(hPenThumb);

            if ( GetFocus() == hwnd )
            {
                HPEN hPenFocus = CreatePen(PS_DOT, 1, kColorTextDim);
                hOldPen = SelectObject(hMem, hPenFocus);
                HGDIOBJ hOldBrushNull = SelectObject(hMem, GetStockObject(NULL_BRUSH));
                RoundRect(hMem, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, 6, 6);
                SelectObject(hMem, hOldBrushNull);
                SelectObject(hMem, hOldPen);
                DeleteObject(hPenFocus);
            }

            BitBlt(hdc, 0, 0, rc.right, rc.bottom, hMem, 0, 0, SRCCOPY);
            SelectObject(hMem, hOld);
            DeleteObject(hBitmap);
            DeleteDC(hMem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN:
            if ( pState )
            {
                SetCapture(hwnd);
                pState->bDragging = true;
                SetFocus(hwnd);
                SliderSetFromX(hwnd, pState, (short)LOWORD(lParam));
            }
            return 0;
        case WM_MOUSEMOVE:
            if ( pState && pState->bDragging )
                SliderSetFromX(hwnd, pState, (short)LOWORD(lParam));
            return 0;
        case WM_LBUTTONUP:
            if ( pState )
            {
                if ( pState->bDragging )
                {
                    pState->bDragging = false;
                    ReleaseCapture();
                    InvalidateRect(hwnd, NULL, FALSE);
                    if ( pState->nFieldIndex >= 0 )
                    {
                        HWND hwndRoot = GetAncestor(hwnd, GA_ROOT);
                        if ( hwndRoot )
                            SendMessageA(hwndRoot, WM_SLIDER_RELEASED, (WPARAM)(1000 + pState->nFieldIndex), 0);
                    }
                }
            }
            return 0;
        case WM_MOUSEWHEEL:
            // The wheel scrolls the pane (forward instead of eating the notch as a
            // value change -- every row has a slider, so wheel capture would drift
            // values while scrolling past them).
            PostMessageA(GetParent(hwnd), uMsg, wParam, lParam);
            return 0;
        case WM_KEYDOWN:
            if ( pState )
            {
                float fStep = (pState->fMax - pState->fMin) / 100.0f;
                if ( pState->bInt )
                    fStep = 1.0f;
                switch ( wParam )
                {
                case VK_LEFT: case VK_DOWN:
                    SliderSetValue(hwnd, pState, pState->fValue - fStep, true);
                    return 0;
                case VK_RIGHT: case VK_UP:
                    SliderSetValue(hwnd, pState, pState->fValue + fStep, true);
                    return 0;
                case VK_HOME:
                    SliderSetValue(hwnd, pState, pState->fMin, true);
                    return 0;
                case VK_END:
                    SliderSetValue(hwnd, pState, pState->fMax, true);
                    return 0;
                default:
                    break;
                }
            }
            return DefWindowProcA(hwnd, uMsg, wParam, lParam);
        case WM_KEYUP:
            if ( pState && pState->nFieldIndex >= 0 &&
                 (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_UP || wParam == VK_DOWN ||
                  wParam == VK_HOME || wParam == VK_END) )
            {
                HWND hwndRoot = GetAncestor(hwnd, GA_ROOT);
                if ( hwndRoot )
                    SendMessageA(hwndRoot, WM_SLIDER_RELEASED, (WPARAM)(1000 + pState->nFieldIndex), 0);
            }
            return 0;
        case WM_GETDLGCODE:
            return DLGC_WANTARROWS;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        return DefWindowProcA(hwnd, uMsg, wParam, lParam);
    }

    // --- fields and sections ----------------------------------------------------------

    enum EFieldKind { FIELD_FLOAT, FIELD_INT, FIELD_BOOL, FIELD_STRING };

    struct SEditorField
    {
        EFieldKind   eKind;
        const char*  pszLabel;
        float*       pfValue;
        int*         pnValue;
        bool*        pbValue;
        std::string* pstrValue;
        float        fMin, fMax;
        HWND         hwndLabel;
        HWND         hwndControl;   // the edit (numeric/string) or the checkbox
        HWND         hwndSlider;    // numeric fields only
        int          nSection;
    };

    struct SEditorSection
    {
        const char* pszTitle;
        HWND        hwndHeader;
        bool        bCollapsed;
        int         nFirstField;
    };

    const int kMaxFields = 160;
    const int kMaxSections = 16;
    SEditorField   s_aFields[kMaxFields];
    int            s_nFields = 0;
    SEditorSection s_aSections[kMaxSections];
    int            s_nSections = 0;

    HWND                 g_hwndEditor = NULL;
    HWND                 g_hwndPane = NULL;
    CPSCharacterSelect*  g_pSelect = NULL;
    int                  g_nContentHeight = 0;
    int                  g_nScrollPos = 0;
    HFONT                g_hFont = NULL;
    HFONT                g_hFontBold = NULL;
    HBRUSH               g_hBrushBg = NULL;
    HBRUSH               g_hBrushEdit = NULL;
    bool                 s_bSyncing = false;

    void FieldRange(const char* pszLabel, float fCurrent, float& fMin, float& fMax)
    {
        if ( strstr(pszLabel, "RegionId") ) { fMin = 0.0f; fMax = 65535.0f; return; }
        if ( strstr(pszLabel, "AnimIndex") ) { fMin = 0.0f; fMax = 31.0f; return; }
        if ( strstr(pszLabel, "AnimSpeed") ) { fMin = 0.05f; fMax = 4.0f; return; }
        if ( strstr(pszLabel, "FocusYawBase") ) { fMin = -1.0f; fMax = 1.5f; return; }
        if ( strstr(pszLabel, "FocusDistance") ) { fMin = 1.0f; fMax = 40.0f; return; }
        if ( strstr(pszLabel, "FocusOffset") ) { fMin = -12.0f; fMax = 12.0f; return; }
        if ( strstr(pszLabel, "Yaw") ) { fMin = 0.0f; fMax = 6.283f; return; }
        if ( strstr(pszLabel, "Pitch") ) { fMin = -1.6f; fMax = 1.6f; return; }
        if ( strstr(pszLabel, "Roll") ) { fMin = -3.2f; fMax = 3.2f; return; }
        if ( strstr(pszLabel, "Dist") ) { fMin = 1.0f; fMax = 120.0f; return; }
        if ( strstr(pszLabel, "Seconds") ) { fMin = 0.1f; fMax = 20.0f; return; }
        if ( strstr(pszLabel, "Time") ) { fMin = 0.0f; fMax = 30.0f; return; }
        if ( strstr(pszLabel, "PosY") || strstr(pszLabel, "FirstY") ||
             strstr(pszLabel, "LastY") || strstr(pszLabel, "CentreY") )
        {
            fMin = -90.0f; fMax = 45.0f; return;
        }
        fMin = fCurrent - 160.0f;
        fMax = fCurrent + 160.0f;
    }

    void AddField(EFieldKind eKind, const char* pszLabel, float* pfValue, int* pnValue, bool* pbValue,
                  std::string* pstrValue)
    {
        if ( s_nFields >= kMaxFields )
            return;
        SEditorField& field = s_aFields[s_nFields];
        field.eKind = eKind;
        field.pszLabel = pszLabel;
        field.pfValue = pfValue;
        field.pnValue = pnValue;
        field.pbValue = pbValue;
        field.pstrValue = pstrValue;
        field.fMin = 0.0f;
        field.fMax = 1.0f;
        if ( eKind == FIELD_FLOAT )
            FieldRange(pszLabel, *pfValue, field.fMin, field.fMax);
        else if ( eKind == FIELD_INT )
            FieldRange(pszLabel, (float)*pnValue, field.fMin, field.fMax);
        field.hwndLabel = NULL;
        field.hwndControl = NULL;
        field.hwndSlider = NULL;
        field.nSection = s_nSections > 0 ? s_nSections - 1 : -1;
        ++s_nFields;
        if ( s_nSections > 0 && s_aSections[s_nSections - 1].nFirstField < 0 )
            s_aSections[s_nSections - 1].nFirstField = s_nFields - 1;
    }

    void AddSection(const char* pszTitle)
    {
        if ( s_nSections >= kMaxSections )
            return;
        SEditorSection& section = s_aSections[s_nSections++];
        section.pszTitle = pszTitle;
        section.hwndHeader = NULL;
        section.bCollapsed = false;
        section.nFirstField = -1;
    }

    // Idol field labels are built from a prefix; keep them in a static pool (the literal
    // labels of the other fields already have static storage).
    char        s_aszLabelPool[64][64];
    int         s_nLabelPool = 0;
    const char* IdolLabel(const char* pszPrefix, const char* pszSuffix)
    {
        if ( s_nLabelPool >= 64 )
            return pszSuffix;
        char* pszLabel = s_aszLabelPool[s_nLabelPool++];
        _snprintf_s(pszLabel, 64, _TRUNCATE, "%s%s", pszPrefix, pszSuffix);
        return pszLabel;
    }

    void AddIdolFields(const char* pszPrefix, bool* pbEnabled, std::string* pstrModel,
                       float* pfX, float* pfY, float* pfZ, float* pfYaw, int* pnAnimIndex, float* pfAnimSpeed)
    {
        AddField(FIELD_BOOL, IdolLabel(pszPrefix, "Enabled"), NULL, NULL, pbEnabled, NULL);
        AddField(FIELD_STRING, IdolLabel(pszPrefix, "Model"), NULL, NULL, NULL, pstrModel);
        AddField(FIELD_FLOAT, IdolLabel(pszPrefix, "PosX"), pfX, NULL, NULL, NULL);
        AddField(FIELD_FLOAT, IdolLabel(pszPrefix, "PosY"), pfY, NULL, NULL, NULL);
        AddField(FIELD_FLOAT, IdolLabel(pszPrefix, "PosZ"), pfZ, NULL, NULL, NULL);
        AddField(FIELD_FLOAT, IdolLabel(pszPrefix, "Yaw"), pfYaw, NULL, NULL, NULL);
        AddField(FIELD_INT, IdolLabel(pszPrefix, "AnimIndex"), NULL, pnAnimIndex, NULL, NULL);
        AddField(FIELD_FLOAT, IdolLabel(pszPrefix, "AnimSpeed"), pfAnimSpeed, NULL, NULL, NULL);
    }

    void FormatFieldText(char* pszText, size_t cchText, const SEditorField& field)
    {
        switch ( field.eKind )
        {
        case FIELD_FLOAT:
            _snprintf_s(pszText, cchText, _TRUNCATE, "%.6g", (double)*field.pfValue);
            break;
        case FIELD_INT:
            _snprintf_s(pszText, cchText, _TRUNCATE, "%d", *field.pnValue);
            break;
        case FIELD_STRING:
            _snprintf_s(pszText, cchText, _TRUNCATE, "%s", field.pstrValue->c_str());
            break;
        default:
            pszText[0] = '\0';
            break;
        }
    }

    float FieldNumericValue(const SEditorField& field)
    {
        return field.eKind == FIELD_INT ? (float)*field.pnValue : *field.pfValue;
    }

    void RefreshControls()
    {
        char szText[512];
        s_bSyncing = true;
        for ( int i = 0; i < s_nFields; ++i )
        {
            SEditorField& field = s_aFields[i];
            if ( !field.hwndControl )
                continue;
            if ( field.eKind == FIELD_BOOL )
            {
                InvalidateRect(field.hwndControl, NULL, FALSE);
                continue;
            }
            FormatFieldText(szText, sizeof(szText), field);
            SetWindowTextA(field.hwndControl, szText);
            if ( field.hwndSlider )
                SendMessageA(field.hwndSlider, SLM_SETVALUE, 0, BitsFromFloat(FieldNumericValue(field)));
        }
        s_bSyncing = false;
    }

    // bIncludeStrings=false (live numeric edits): model paths apply only on focus loss,
    // so a half-typed path never unloads a model mid-edit.
    void ReadControls(bool bIncludeStrings = true)
    {
        char szText[512];
        for ( int i = 0; i < s_nFields; ++i )
        {
            SEditorField& field = s_aFields[i];
            if ( !field.hwndControl )
                continue;
            if ( field.eKind == FIELD_BOOL )
            {
                // The profile bool is the state: the click handler flips it directly
                // (owner-drawn buttons do not round-trip BM_GETCHECK reliably).
                continue;
            }
            GetWindowTextA(field.hwndControl, szText, sizeof(szText));
            if ( field.eKind == FIELD_FLOAT )
            {
                char* pszEnd = NULL;
                double dValue = strtod(szText, &pszEnd);
                if ( pszEnd != szText )
                    *field.pfValue = (float)dValue;
            }
            else if ( field.eKind == FIELD_INT )
            {
                char* pszEnd = NULL;
                long nValue = strtol(szText, &pszEnd, 10);
                if ( pszEnd != szText )
                    *field.pnValue = (int)nValue;
            }
            else if ( field.eKind == FIELD_STRING && bIncludeStrings )
            {
                *field.pstrValue = szText;
            }
        }
    }

    void ApplyFromControls(bool bIncludeStrings = true)
    {
        ReadControls(bIncludeStrings);
        if ( g_pSelect )
            g_pSelect->ApplyLiveProfile();
    }

    void UpdateScrollRange()
    {
        if ( !g_hwndEditor )
            return;
        RECT rcClient;
        GetClientRect(g_hwndEditor, &rcClient);
        int nPage = (rcClient.bottom - rcClient.top) - kButtonsHeight;
        if ( nPage < 1 )
            nPage = 1;
        SCROLLINFO si;
        si.cbSize = sizeof(si);
        si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
        si.nMin = 0;
        si.nMax = g_nContentHeight;
        si.nPage = (UINT)nPage;
        si.nPos = g_nScrollPos;
        SetScrollInfo(g_hwndEditor, SB_VERT, &si, TRUE);
    }

    void ScrollPaneTo(int nPos)
    {
        if ( g_nScrollPos == nPos )
            return;
        g_nScrollPos = nPos;
        if ( g_hwndPane )
            SetWindowPos(g_hwndPane, NULL, 0, -nPos, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        UpdateScrollRange();
    }

    void PositionButtons()
    {
        if ( !g_hwndEditor )
            return;
        RECT rcClient;
        GetClientRect(g_hwndEditor, &rcClient);
        int nWidth = rcClient.right - rcClient.left;
        int y = (rcClient.bottom - rcClient.top) - kButtonsHeight + 4;
        const int nButtonIds[4] = { 101, 102, 103, 104 };
        for ( int i = 0; i < 4; ++i )
        {
            HWND hwndButton = GetDlgItem(g_hwndEditor, nButtonIds[i]);
            if ( hwndButton )
                SetWindowPos(hwndButton, NULL, 8 + i * ((nWidth - 16) / 4), y,
                             (nWidth - 16) / 4 - 4, 26, SWP_NOZORDER);
        }
    }

    // Lay out every section header and field row from the collapsed states. Hidden
    // sections' controls are parked far below the pane (invisible, layout-consistent).
    void LayoutEditor()
    {
        if ( !g_hwndEditor || !g_hwndPane )
            return;
        RECT rcClient;
        GetClientRect(g_hwndEditor, &rcClient);
        int nWidth = rcClient.right - rcClient.left;
        int y = 8;
        for ( int s = 0; s < s_nSections; ++s )
        {
            SEditorSection& section = s_aSections[s];
            if ( section.hwndHeader )
                SetWindowPos(section.hwndHeader, NULL, 6, y, nWidth - 12, 24, SWP_NOZORDER);
            y += 28;
            bool bShow = !section.bCollapsed;
            for ( int i = section.nFirstField >= 0 ? section.nFirstField : s_nFields; i < s_nFields; ++i )
            {
                SEditorField& field = s_aFields[i];
                if ( field.nSection != s )
                    break;
                int nRowY = bShow ? y : 100000;
                if ( field.hwndLabel )
                    SetWindowPos(field.hwndLabel, NULL, 10, nRowY + 3, 150, 16, SWP_NOZORDER);
                if ( field.hwndControl )
                {
                    if ( field.eKind == FIELD_BOOL )
                        SetWindowPos(field.hwndControl, NULL, 164, nRowY, 24, 18, SWP_NOZORDER);
                    else if ( field.hwndSlider )
                        SetWindowPos(field.hwndControl, NULL, 164, nRowY, 80, 20, SWP_NOZORDER);
                    else
                        SetWindowPos(field.hwndControl, NULL, 164, nRowY, nWidth - 172, 20, SWP_NOZORDER);
                }
                if ( field.hwndSlider )
                    SetWindowPos(field.hwndSlider, NULL, 250, nRowY + 1, nWidth - 258, 18, SWP_NOZORDER);
                if ( bShow )
                    y += 22;
            }
            if ( bShow )
                y += 6;
        }
        g_nContentHeight = y + 8;

        int nMaxScroll = g_nContentHeight - ((rcClient.bottom - rcClient.top) - kButtonsHeight);
        if ( nMaxScroll < 0 )
            nMaxScroll = 0;
        if ( g_nScrollPos > nMaxScroll )
            g_nScrollPos = nMaxScroll;
        // The pane must stay content-tall (not viewport-tall): children are positioned
        // in content coordinates, so a viewport-height pane clips everything below it
        // forever, however far it scrolls. The editor's own client area does the
        // clipping; the action buttons (created after the pane) stay on top.
        SetWindowPos(g_hwndPane, NULL, 0, -g_nScrollPos, nWidth, g_nContentHeight, SWP_NOZORDER);
        PositionButtons();
        UpdateScrollRange();
    }

    // The pane is a plain STATIC: WM_DRAWITEM and the WM_CTLCOLOR* messages for its
    // children are delivered to the pane, not the editor. Forward them so the editor's
    // handlers (drawn headers/buttons/checkboxes, dark edits) actually run.
    WNDPROC g_pPaneOldProc = NULL;
    LRESULT CALLBACK PaneSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if ( uMsg == WM_MOUSEWHEEL )
        {
            // Post, don't send: scrolling moves this pane from inside its own wheel
            // handling, which leaves newly exposed children unpainted (black pane).
            HWND hwndParent = GetParent(hwnd);
            if ( hwndParent )
                PostMessageA(hwndParent, uMsg, wParam, lParam);
            return 0;
        }
        if ( uMsg == WM_DRAWITEM || uMsg == WM_CTLCOLOREDIT || uMsg == WM_CTLCOLORSTATIC ||
             uMsg == WM_CTLCOLORBTN || uMsg == WM_COMMAND )
        {
            HWND hwndParent = GetParent(hwnd);
            if ( hwndParent )
                return SendMessageA(hwndParent, uMsg, wParam, lParam);
        }
        return CallWindowProcA(g_pPaneOldProc, hwnd, uMsg, wParam, lParam);
    }

    void DrawSectionHeader(LPDRAWITEMSTRUCT pDis, int nSection)
    {
        SEditorSection& section = s_aSections[nSection];
        RECT rc = pDis->rcItem;
        HBRUSH hBrush = CreateSolidBrush(kColorHeaderBg);
        FillRect(pDis->hDC, &rc, hBrush);
        DeleteObject(hBrush);

        HBRUSH hBrushAccent = CreateSolidBrush(kColorAccent);
        RECT rcBar = { rc.left, rc.top, rc.left + 3, rc.bottom };
        FillRect(pDis->hDC, &rcBar, hBrushAccent);
        DeleteObject(hBrushAccent);

        int nMid = (rc.top + rc.bottom) / 2;
        HPEN hPen = CreatePen(PS_SOLID, 1, kColorTextDim);
        HBRUSH hBrushTri = CreateSolidBrush(kColorTextDim);
        HGDIOBJ hOldPen = SelectObject(pDis->hDC, hPen);
        HGDIOBJ hOldBrush = SelectObject(pDis->hDC, hBrushTri);
        POINT apt[3];
        if ( section.bCollapsed )
        {
            apt[0].x = rc.left + 12; apt[0].y = nMid - 5;
            apt[1].x = rc.left + 12; apt[1].y = nMid + 5;
            apt[2].x = rc.left + 20; apt[2].y = nMid;
        }
        else
        {
            apt[0].x = rc.left + 10; apt[0].y = nMid - 3;
            apt[1].x = rc.left + 22; apt[1].y = nMid - 3;
            apt[2].x = rc.left + 16; apt[2].y = nMid + 5;
        }
        Polygon(pDis->hDC, apt, 3);
        SelectObject(pDis->hDC, hOldBrush);
        SelectObject(pDis->hDC, hOldPen);
        DeleteObject(hPen);
        DeleteObject(hBrushTri);

        SetBkMode(pDis->hDC, TRANSPARENT);
        SetTextColor(pDis->hDC, kColorText);
        HGDIOBJ hOldFont = SelectObject(pDis->hDC, g_hFontBold ? g_hFontBold : g_hFont);
        RECT rcText = rc;
        rcText.left += 30;
        DrawTextA(pDis->hDC, section.pszTitle, -1, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(pDis->hDC, hOldFont);
    }

    void DrawActionButton(LPDRAWITEMSTRUCT pDis)
    {
        RECT rc = pDis->rcItem;
        bool bAccent = pDis->CtlID == 101;
        COLORREF colorBg = bAccent ? kColorAccent : kColorButtonBg;
        if ( pDis->itemState & ODS_SELECTED )
            colorBg = bAccent ? RGB(0, 95, 184) : RGB(40, 42, 48);
        HBRUSH hBrush = CreateSolidBrush(colorBg);
        FillRect(pDis->hDC, &rc, hBrush);
        DeleteObject(hBrush);
        const char* apszText[4] = { "Apply", "Save", "Reload", "Reset" };
        int nIndex = (int)pDis->CtlID - 101;
        if ( nIndex >= 0 && nIndex < 4 )
        {
            SetBkMode(pDis->hDC, TRANSPARENT);
            SetTextColor(pDis->hDC, RGB(255, 255, 255));
            HGDIOBJ hOldFont = SelectObject(pDis->hDC, g_hFontBold ? g_hFontBold : g_hFont);
            DrawTextA(pDis->hDC, apszText[nIndex], -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(pDis->hDC, hOldFont);
        }
    }

    void DrawCheckBox(LPDRAWITEMSTRUCT pDis)
    {
        RECT rc = pDis->rcItem;
        HBRUSH hBrushBg = CreateSolidBrush(kColorBg);
        FillRect(pDis->hDC, &rc, hBrushBg);
        DeleteObject(hBrushBg);
        RECT rcBox = { rc.left + 2, rc.top + 2, rc.left + 16, rc.top + 16 };
        // Owner-drawn pushbuttons do not report a reliable ODS_CHECKED; the profile
        // bool is the state (the click handler flips it and invalidates).
        int nField = (int)pDis->CtlID - 1000;
        bool bChecked = nField >= 0 && nField < s_nFields && s_aFields[nField].pbValue &&
                        *s_aFields[nField].pbValue;
        HBRUSH hBrushBox = CreateSolidBrush(bChecked ? kColorAccent : kColorEditBg);
        HPEN hPenBox = CreatePen(PS_SOLID, 1, RGB(150, 152, 158));
        HGDIOBJ hOldBrush = SelectObject(pDis->hDC, hBrushBox);
        HGDIOBJ hOldPen = SelectObject(pDis->hDC, hPenBox);
        RoundRect(pDis->hDC, rcBox.left, rcBox.top, rcBox.right, rcBox.bottom, 4, 4);
        SelectObject(pDis->hDC, hOldBrush);
        SelectObject(pDis->hDC, hOldPen);
        DeleteObject(hBrushBox);
        DeleteObject(hPenBox);
        if ( bChecked )
        {
            HPEN hPenTick = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
            hOldPen = SelectObject(pDis->hDC, hPenTick);
            POINT apt[3];
            apt[0].x = rcBox.left + 3; apt[0].y = (rcBox.top + rcBox.bottom) / 2;
            apt[1].x = rcBox.left + 6; apt[1].y = rcBox.bottom - 4;
            apt[2].x = rcBox.right - 3; apt[2].y = rcBox.top + 3;
            Polyline(pDis->hDC, apt, 3);
            SelectObject(pDis->hDC, hOldPen);
            DeleteObject(hPenTick);
        }
    }

    LRESULT CALLBACK EditorWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        switch ( uMsg )
        {
        case WM_CREATE:
        {
            g_hwndEditor = hwnd;    // LayoutEditor runs before CreateWindowEx returns
            g_hFont = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                  DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            if ( !g_hFont )
                g_hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            g_hFontBold = CreateFontA(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                      DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hBrushBg = CreateSolidBrush(kColorBg);
            g_hBrushEdit = CreateSolidBrush(kColorEditBg);
            RECT rcClient;
            GetClientRect(hwnd, &rcClient);
            g_hwndPane = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                                         0, 0, rcClient.right - rcClient.left, 100, hwnd, NULL,
                                         (HINSTANCE)GetWindowLongPtrA(hwnd, GWLP_HINSTANCE), NULL);
            g_pPaneOldProc = (WNDPROC)(LONG_PTR)SetWindowLongPtrA(g_hwndPane, GWLP_WNDPROC,
                                                                  (LONG_PTR)&PaneSubclassProc);
            CCharSelectProfile& profile = CCharSelectProfile::Get();
            s_nFields = 0;
            s_nSections = 0;
            AddSection("Box (characters stand on it)");
            AddIdolFields("kBox", &profile.bBoxEnabled, &profile.strBoxModel, &profile.fBoxPosX,
                          &profile.fBoxPosY, &profile.fBoxPosZ, &profile.fBoxYaw,
                          &profile.nBoxAnimIndex, &profile.fBoxAnimSpeed);
            AddSection("Idol Europe");
            AddIdolFields("kIdolEurope", &profile.bIdolEuropeEnabled, &profile.strIdolEuropeModel,
                          &profile.fIdolEuropePosX, &profile.fIdolEuropePosY, &profile.fIdolEuropePosZ,
                          &profile.fIdolEuropeYaw, &profile.nIdolEuropeAnimIndex, &profile.fIdolEuropeAnimSpeed);
            AddSection("Idol China");
            AddIdolFields("kIdolChina", &profile.bIdolChinaEnabled, &profile.strIdolChinaModel,
                          &profile.fIdolChinaPosX, &profile.fIdolChinaPosY, &profile.fIdolChinaPosZ,
                          &profile.fIdolChinaYaw, &profile.nIdolChinaAnimIndex, &profile.fIdolChinaAnimSpeed);
            AddSection("Idol Lizard");
            AddIdolFields("kIdolLizard", &profile.bIdolLizardEnabled, &profile.strIdolLizardModel,
                          &profile.fIdolLizardPosX, &profile.fIdolLizardPosY, &profile.fIdolLizardPosZ,
                          &profile.fIdolLizardYaw, &profile.nIdolLizardAnimIndex, &profile.fIdolLizardAnimSpeed);
            AddField(FIELD_BOOL, "kLizardPlayOnRaceIntro", NULL, NULL, &profile.bLizardPlayOnRaceIntro, NULL);

            AddSection("Character slots");
            AddField(FIELD_FLOAT, "kSlotFirstX", &profile.fSlotFirstX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotFirstY", &profile.fSlotFirstY, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotFirstZ", &profile.fSlotFirstZ, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotFirstYaw", &profile.fSlotFirstYaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotLastX", &profile.fSlotLastX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotLastY", &profile.fSlotLastY, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotLastZ", &profile.fSlotLastZ, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kSlotLastYaw", &profile.fSlotLastYaw, NULL, NULL, NULL);

            AddSection("Focus camera (chosen character)");
            AddField(FIELD_FLOAT, "kFocusDistance", &profile.fFocusDistance, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kFocusYawBase", &profile.fFocusYawBase, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kFocusOffsetX", &profile.fFocusOffsetX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kFocusOffsetZ", &profile.fFocusOffsetZ, NULL, NULL, NULL);

            AddSection("Row camera");
            AddField(FIELD_FLOAT, "kRowCam0Time", &profile.fRowCam0Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0X", &profile.fRowCam0X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Y", &profile.fRowCam0Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Z", &profile.fRowCam0Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Pitch", &profile.fRowCam0Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Yaw", &profile.fRowCam0Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Roll", &profile.fRowCam0Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam0Dist", &profile.fRowCam0Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Time", &profile.fRowCam1Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1X", &profile.fRowCam1X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Y", &profile.fRowCam1Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Z", &profile.fRowCam1Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Pitch", &profile.fRowCam1Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Yaw", &profile.fRowCam1Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Roll", &profile.fRowCam1Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCam1Dist", &profile.fRowCam1Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRowCameraSeconds", &profile.fRowCameraSeconds, NULL, NULL, NULL);

            AddSection("Race camera");
            AddField(FIELD_FLOAT, "kRaceCam0Time", &profile.fRaceCam0Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0X", &profile.fRaceCam0X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Y", &profile.fRaceCam0Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Z", &profile.fRaceCam0Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Pitch", &profile.fRaceCam0Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Yaw", &profile.fRaceCam0Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Roll", &profile.fRaceCam0Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam0Dist", &profile.fRaceCam0Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Time", &profile.fRaceCam1Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1X", &profile.fRaceCam1X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Y", &profile.fRaceCam1Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Z", &profile.fRaceCam1Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Pitch", &profile.fRaceCam1Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Yaw", &profile.fRaceCam1Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Roll", &profile.fRaceCam1Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam1Dist", &profile.fRaceCam1Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Time", &profile.fRaceCam2Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2X", &profile.fRaceCam2X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Y", &profile.fRaceCam2Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Z", &profile.fRaceCam2Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Pitch", &profile.fRaceCam2Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Yaw", &profile.fRaceCam2Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Roll", &profile.fRaceCam2Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam2Dist", &profile.fRaceCam2Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Time", &profile.fRaceCam3Time, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3X", &profile.fRaceCam3X, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Y", &profile.fRaceCam3Y, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Z", &profile.fRaceCam3Z, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Pitch", &profile.fRaceCam3Pitch, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Yaw", &profile.fRaceCam3Yaw, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Roll", &profile.fRaceCam3Roll, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCam3Dist", &profile.fRaceCam3Dist, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRaceCameraSeconds", &profile.fRaceCameraSeconds, NULL, NULL, NULL);

            AddSection("Confirm camera (chosen idol)");
            AddField(FIELD_FLOAT, "kConfirmCamEuropeX", &profile.fConfirmCamEuropeX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kConfirmCamEuropeY", &profile.fConfirmCamEuropeY, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kConfirmCamEuropeZ", &profile.fConfirmCamEuropeZ, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kConfirmCamChinaX", &profile.fConfirmCamChinaX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kConfirmCamChinaY", &profile.fConfirmCamChinaY, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kConfirmCamChinaZ", &profile.fConfirmCamChinaZ, NULL, NULL, NULL);

            AddSection("Region");
            AddField(FIELD_INT, "kSelectRegionId", NULL, &profile.nSelectRegionId, NULL, NULL);
            AddField(FIELD_FLOAT, "kRegionCentreX", &profile.fRegionCentreX, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRegionCentreY", &profile.fRegionCentreY, NULL, NULL, NULL);
            AddField(FIELD_FLOAT, "kRegionCentreZ", &profile.fRegionCentreZ, NULL, NULL, NULL);

            HINSTANCE hInstance = (HINSTANCE)GetWindowLongPtrA(hwnd, GWLP_HINSTANCE);
            for ( int s = 0; s < s_nSections; ++s )
            {
                s_aSections[s].hwndHeader = CreateWindowExA(0, "BUTTON", s_aSections[s].pszTitle,
                                                            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | BS_PUSHBUTTON,
                                                            6, 0, 100, 24, g_hwndPane,
                                                            (HMENU)(LONG_PTR)(2000 + s), hInstance, NULL);
                SendMessageA(s_aSections[s].hwndHeader, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            }
            for ( int i = 0; i < s_nFields; ++i )
            {
                SEditorField& field = s_aFields[i];
                field.hwndLabel = CreateWindowExA(0, "STATIC", field.pszLabel, WS_CHILD | WS_VISIBLE,
                                                  10, 0, 118, 16, g_hwndPane, NULL, hInstance, NULL);
                SendMessageA(field.hwndLabel, WM_SETFONT, (WPARAM)g_hFont, TRUE);
                if ( field.eKind == FIELD_BOOL )
                {
                    field.hwndControl = CreateWindowExA(0, "BUTTON", "",
                                                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | BS_PUSHBUTTON,
                                                        132, 0, 24, 18, g_hwndPane,
                                                        (HMENU)(LONG_PTR)(1000 + i), hInstance, NULL);
                }
                else
                {
                    field.hwndControl = CreateWindowExA(0, "EDIT", "",
                                                        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                                        132, 0, 92, 20, g_hwndPane,
                                                        (HMENU)(LONG_PTR)(1000 + i), hInstance, NULL);
                    SendMessageA(field.hwndControl, WM_SETFONT, (WPARAM)g_hFont, TRUE);
                    if ( field.eKind == FIELD_FLOAT || field.eKind == FIELD_INT )
                    {
                        field.hwndSlider = CreateWindowExA(0, kSliderClass, "",
                                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                                           230, 0, 200, 18, g_hwndPane,
                                                           (HMENU)(LONG_PTR)(3000 + i), hInstance, NULL);
                        SendMessageA(field.hwndSlider, SLM_SETRANGE_MIN, 0, BitsFromFloat(field.fMin));
                        SendMessageA(field.hwndSlider, SLM_SETRANGE_MAX, 0, BitsFromFloat(field.fMax));
                        SendMessageA(field.hwndSlider, SLM_SETFIELD, (WPARAM)i, (LPARAM)(field.eKind == FIELD_INT ? 0x10000 : 0));
                        SendMessageA(field.hwndSlider, SLM_SETVALUE, 0, BitsFromFloat(FieldNumericValue(field)));
                    }
                }
            }

            const char* apszButtons[4] = { "Apply", "Save", "Reload", "Reset" };
            const int anButtonIds[4] = { 101, 102, 103, 104 };
            for ( int i = 0; i < 4; ++i )
            {
                HWND hwndButton = CreateWindowExA(0, "BUTTON", apszButtons[i],
                                                  WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | BS_PUSHBUTTON,
                                                  8, 0, 90, 26, hwnd, (HMENU)(LONG_PTR)anButtonIds[i],
                                                  hInstance, NULL);
                SendMessageA(hwndButton, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            }
            RefreshControls();
            LayoutEditor();
            return 0;
        }
        case WM_SIZE:
            LayoutEditor();
            return 0;
        case WM_ERASEBKGND:
            if ( g_hBrushBg )
            {
                RECT rcAll = { 0, 0, 32767, 32767 };
                FillRect((HDC)wParam, &rcAll, g_hBrushBg);
                return 1;
            }
            return DefWindowProcA(hwnd, uMsg, wParam, lParam);
        case WM_CTLCOLOREDIT:
        {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, kColorText);
            SetBkColor(hdc, kColorEditBg);
            return (LRESULT)g_hBrushEdit;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, kColorTextDim);
            SetBkColor(hdc, kColorBg);
            return (LRESULT)g_hBrushBg;
        }
        case WM_DRAWITEM:
        {
            LPDRAWITEMSTRUCT pDis = (LPDRAWITEMSTRUCT)lParam;
            if ( pDis->CtlID >= 2000 && pDis->CtlID < 2000 + kMaxSections )
                DrawSectionHeader(pDis, (int)pDis->CtlID - 2000);
            else if ( pDis->CtlID >= 101 && pDis->CtlID <= 104 )
                DrawActionButton(pDis);
            else if ( pDis->CtlID >= 1000 )
                DrawCheckBox(pDis);
            return TRUE;
        }
        case WM_SLIDER_LIVE:
        {
            if ( s_bSyncing )
                return 0;
            int nField = (int)wParam - 1000;
            if ( nField < 0 || nField >= s_nFields )
                return 0;
            SEditorField& field = s_aFields[nField];
            float fValue = FloatFromBits(lParam);
            if ( field.eKind == FIELD_FLOAT )
                *field.pfValue = fValue;
            else if ( field.eKind == FIELD_INT )
                *field.pnValue = (int)(fValue + 0.5f);
            else
                return 0;
            char szText[64];
            FormatFieldText(szText, sizeof(szText), field);
            s_bSyncing = true;
            if ( field.hwndControl )
                SetWindowTextA(field.hwndControl, szText);
            s_bSyncing = false;
            ApplyFromControls(false);
            return 0;
        }
        case WM_SLIDER_RELEASED:
            // Commit point: values already applied live per tick; now the expensive
            // region switch (PrepareRegionArea) may run. Refresh so a rejected
            // switch (e.g. a dungeon region) snaps the controls back.
            ApplyFromControls(false);
            if ( g_pSelect )
                g_pSelect->ApplyLiveProfileWithRegion();
            RefreshControls();
            return 0;
        case WM_VSCROLL:
        {
            int nPos = g_nScrollPos;
            switch ( LOWORD(wParam) )
            {
            case SB_LINEUP:   nPos -= 20; break;
            case SB_LINEDOWN: nPos += 20; break;
            case SB_PAGEUP:   nPos -= 200; break;
            case SB_PAGEDOWN: nPos += 200; break;
            case SB_THUMBTRACK:
            case SB_THUMBPOSITION: nPos = HIWORD(wParam); break;
            default: break;
            }
            RECT rcClient;
            GetClientRect(hwnd, &rcClient);
            int nMax = g_nContentHeight - ((rcClient.bottom - rcClient.top) - kButtonsHeight);
            if ( nMax < 0 )
                nMax = 0;
            if ( nPos < 0 )
                nPos = 0;
            if ( nPos > nMax )
                nPos = nMax;
            ScrollPaneTo(nPos);
            return 0;
        }
        case WM_MOUSEWHEEL:
        {
            int nDelta = (short)HIWORD(wParam);
            int nPos = g_nScrollPos - (nDelta / 120) * 60;
            RECT rcClient;
            GetClientRect(hwnd, &rcClient);
            int nMax = g_nContentHeight - ((rcClient.bottom - rcClient.top) - kButtonsHeight);
            if ( nMax < 0 )
                nMax = 0;
            if ( nPos < 0 )
                nPos = 0;
            if ( nPos > nMax )
                nPos = nMax;
            ScrollPaneTo(nPos);
            return 0;
        }
        case WM_COMMAND:
        {
            int nId = LOWORD(wParam);
            int nCode = HIWORD(wParam);
            if ( nId >= 2000 && nId < 2000 + kMaxSections )
            {
                int nSection = nId - 2000;
                if ( nSection >= 0 && nSection < s_nSections )
                {
                    s_aSections[nSection].bCollapsed = !s_aSections[nSection].bCollapsed;
                    if ( s_aSections[nSection].hwndHeader )
                        InvalidateRect(s_aSections[nSection].hwndHeader, NULL, FALSE);
                    LayoutEditor();
                }
                return 0;
            }
            if ( nId >= 1000 )
            {
                // Live preview while editing: numbers and checkboxes apply on change,
                // model paths on focus loss (never a half-typed path).
                int nField = nId - 1000;
                if ( nField >= 0 && nField < s_nFields )
                {
                    SEditorField& field = s_aFields[nField];
                    if ( field.eKind == FIELD_BOOL && nCode == BN_CLICKED )
                    {
                        *field.pbValue = !*field.pbValue;
                        InvalidateRect(field.hwndControl, NULL, FALSE);
                        ApplyFromControls(false);
                    }
                    else if ( field.eKind == FIELD_STRING && nCode == EN_KILLFOCUS )
                        ApplyFromControls();
                    else if ( (field.eKind == FIELD_FLOAT || field.eKind == FIELD_INT) && nCode == EN_CHANGE )
                    {
                        if ( !s_bSyncing )
                            ApplyFromControls(false);
                    }
                    else if ( (field.eKind == FIELD_FLOAT || field.eKind == FIELD_INT) && nCode == EN_KILLFOCUS )
                    {
                        ApplyFromControls(false);
                        if ( g_pSelect )
                            g_pSelect->ApplyLiveProfileWithRegion();
                        RefreshControls();
                    }
                }
                return 0;
            }
            CCharSelectProfile& profile = CCharSelectProfile::Get();
            if ( nId == 101 )         // Apply
            {
                ApplyFromControls();
                if ( g_pSelect )
                    g_pSelect->ApplyLiveProfileWithRegion();
            }
            else if ( nId == 102 )    // Save
            {
                ReadControls();
                char szPath[MAX_PATH];
                if ( CCharSelectProfile::GetProfilePath(szPath, sizeof(szPath)) )
                    profile.SaveToFile(szPath);
                if ( g_pSelect )
                    g_pSelect->ApplyLiveProfileWithRegion();
            }
            else if ( nId == 103 )    // Reload: re-apply edits and restart the scene keyframe
            {
                // Deliberately NOT a file reload: that would discard unsaved edits back
                // to the saved/defaults values. Reset (104) owns the defaults path.
                ApplyFromControls();
                if ( g_pSelect )
                    g_pSelect->ReloadSceneKeyframe();
                RefreshControls();
            }
            else if ( nId == 104 )    // Reset
            {
                profile.ResetToDefaults();
                RefreshControls();
                if ( g_pSelect )
                    g_pSelect->ApplyLiveProfileWithRegion();
            }
            return 0;
        }
        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_DESTROY:
            if ( g_hwndPane && g_pPaneOldProc )
            {
                SetWindowLongPtrA(g_hwndPane, GWLP_WNDPROC, (LONG_PTR)g_pPaneOldProc);
                g_pPaneOldProc = NULL;
            }
            if ( g_hFont )
            {
                DeleteObject(g_hFont);
                g_hFont = NULL;
            }
            if ( g_hFontBold )
            {
                DeleteObject(g_hFontBold);
                g_hFontBold = NULL;
            }
            if ( g_hBrushBg )
            {
                DeleteObject(g_hBrushBg);
                g_hBrushBg = NULL;
            }
            if ( g_hBrushEdit )
            {
                DeleteObject(g_hBrushEdit);
                g_hBrushEdit = NULL;
            }
            g_hwndEditor = NULL;
            g_hwndPane = NULL;
            g_pSelect = NULL;
            s_nFields = 0;
            s_nSections = 0;
            s_nLabelPool = 0;
            return 0;
        }
        return DefWindowProcA(hwnd, uMsg, wParam, lParam);
    }
}

bool CharSelectEditor_Create(CPSCharacterSelect* pSelect)
{
    g_pSelect = pSelect;
    if ( g_hwndEditor )
    {
        ShowWindow(g_hwndEditor, SW_SHOW);
        SetForegroundWindow(g_hwndEditor);
        return true;
    }

    HINSTANCE hInstance = GetModuleHandleA(NULL);

    WNDCLASSEXA wcSlider;
    memset(&wcSlider, 0, sizeof(wcSlider));
    wcSlider.cbSize = sizeof(wcSlider);
    wcSlider.style = CS_HREDRAW | CS_VREDRAW;
    wcSlider.lpfnWndProc = SliderWndProc;
    wcSlider.hInstance = hInstance;
    wcSlider.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(32512));
    wcSlider.hbrBackground = NULL;
    wcSlider.lpszClassName = kSliderClass;
    if ( !RegisterClassExA(&wcSlider) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
        return false;

    WNDCLASSEXA wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = EditorWndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = hInstance;
    wc.hIcon = NULL;
    wc.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = kEditorClass;
    if ( !RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
        return false;

    int nScreenW = GetSystemMetrics(SM_CXSCREEN);
    int nScreenH = GetSystemMetrics(SM_CYSCREEN);
    int nX = nScreenW - 510;
    if ( nX < 0 )
        nX = 0;
    int nHeight = 760;
    if ( nHeight > nScreenH - 50 )
        nHeight = nScreenH - 50;
    if ( nHeight < 300 )
        nHeight = 300;
    // WS_EX_COMPOSITED (0x02000000L; the VC2005 headers guard the name behind a newer
    // _WIN32_WINNT than the client build sets): the tall scrolling pane moves under the
    // fixed action buttons; without double buffering their old images smear down the
    // pane while scrolling.
    g_hwndEditor = CreateWindowExA(0x02000000L, kEditorClass, "CharSelect Scene Editor",
                                   WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VSCROLL,
                                   nX, 10, 500, nHeight, NULL, NULL, hInstance, NULL);
    if ( !g_hwndEditor )
        return false;
    ShowWindow(g_hwndEditor, SW_SHOW);
    UpdateWindow(g_hwndEditor);
    return true;
}

void CharSelectEditor_Destroy()
{
    if ( g_hwndEditor )
        DestroyWindow(g_hwndEditor);
}

void CharSelectEditor_Raise()
{
    if ( g_hwndEditor )
    {
        BringWindowToTop(g_hwndEditor);
        SetForegroundWindow(g_hwndEditor);
    }
}
