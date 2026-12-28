#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0601
#define _WIN32_IE    0x0600

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "resource.h"

#define APP_NAME            L"Simple Notes"
#define WINDOW_CLASS_NAME   L"SimpleNotesGlassWindow"
#define MAX_FILE_BYTES      (64u * 1024u * 1024u)
#define EDIT_SUBCLASS_ID    1
#define ZOOM_MIN            25
#define ZOOM_MAX            500
#define ZOOM_STEP           10
#define DEFAULT_FONT_PT     11
#define DEFAULT_FONT_NAME   L"Segoe UI"

/* DWM & Windows 10/11 Undocumented Accent definitions for native glassmorphism */
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMSBT_MAINWINDOW
#define DWMSBT_MAINWINDOW 2
#endif
#ifndef DWMSBT_TRANSIENTWINDOW
#define DWMSBT_TRANSIENTWINDOW 3
#endif

typedef enum {
    ENC_UTF8 = 0,
    ENC_UTF8_BOM,
    ENC_UTF16_LE,
    ENC_ANSI
} FileEncoding;

typedef UINT (WINAPI *GetDpiForWindowProc)(HWND);
typedef HRESULT (WINAPI *DwmSetWindowAttributeProc)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *DwmExtendFrameIntoClientAreaProc)(HWND, const MARGINS *);

typedef struct {
    int   AccentState;
    int   AccentFlags;
    DWORD GradientColor;
    int   AnimationId;
} ACCENT_POLICY;

typedef struct {
    int   Attribute;
    PVOID Data;
    ULONG SizeOfData;
} WINDOWCOMPOSITIONATTRIBDATA;

typedef BOOL (WINAPI *SetWindowCompositionAttributeProc)(HWND, WINDOWCOMPOSITIONATTRIBDATA *);

/* Toolbar pill definitions */
#define IDM_VIEW_DARKMODE   3007

typedef struct {
    int         id;
    const WCHAR *label;
    int         widthDp;
    RECT        rc;
    bool        isToggle;
} PillButton;

static PillButton g_pills[] = {
    { IDM_FILE_NEW,        L"New",       56, {0}, false },
    { IDM_FILE_OPEN,       L"Open",      60, {0}, false },
    { IDM_FILE_SAVE,       L"Save",      58, {0}, false },
    { IDM_FILE_SAVEAS,     L"Save As",   74, {0}, false },
    { IDM_FORMAT_WORDWRAP, L"Wrap",      60, {0}, true  },
    { IDM_FORMAT_FONT,     L"Font",      58, {0}, false },
    { IDM_VIEW_DARKMODE,   L"Dark",      60, {0}, true  },
    { IDM_VIEW_ZOOMOUT,    L"-",         34, {0}, false },
    { IDM_VIEW_ZOOMRESET,  L"100%",      52, {0}, false },
    { IDM_VIEW_ZOOMIN,     L"+",         34, {0}, false },
};
#define NUM_PILLS ((int)(sizeof(g_pills) / sizeof(g_pills[0])))

/* Application state */
static HINSTANCE    g_hInst          = NULL;
static HWND         g_hMainWnd       = NULL;
static HWND         g_hEdit          = NULL;
static HFONT        g_hFont          = NULL;
static HFONT        g_hUiFont        = NULL;
static HFONT        g_hUiBoldFont    = NULL;
static HACCEL       g_hAccel         = NULL;
static HBRUSH       g_hEditBrush     = NULL;

static WCHAR        g_filePath[MAX_PATH] = {0};
static bool         g_hasFile        = false;
static bool         g_isDirty        = false;
static bool         g_wordWrap       = true;
static bool         g_showStatusBar  = true;
static bool         g_darkMode       = true;
static FileEncoding g_encoding       = ENC_UTF8;

static LOGFONTW     g_baseLogFont    = {0};
static int          g_baseFontPt     = DEFAULT_FONT_PT;
static int          g_zoomPct        = 100;
static UINT         g_dpi            = 96;

static int          g_hoverPill      = -1;
static int          g_pressPill      = -1;
static bool         g_trackingMouse  = false;

static RECT         g_rcCard         = {0};
static RECT         g_rcStatus       = {0};
static WCHAR        g_statusPos[64]  = L"Ln 1, Col 1";
static WCHAR        g_statusCnt[64]  = L"0 words  ·  0 chars";
static WCHAR        g_statusZoom[32] = L"100%";
static WCHAR        g_statusEnc[32]  = L"UTF-8";

/* Color Palette */
static COLORREF BgOuterColor(void)      { return g_darkMode ? RGB(15, 20, 32)    : RGB(230, 237, 248); }
static COLORREF CardBgColor(void)       { return g_darkMode ? RGB(24, 32, 48)    : RGB(255, 255, 255); }
static COLORREF CardBorderColor(void)   { return g_darkMode ? RGB(68, 86, 120)   : RGB(200, 212, 232); }
static COLORREF TextColor(void)         { return g_darkMode ? RGB(236, 242, 252) : RGB(24, 32, 48); }
static COLORREF MutedTextColor(void)    { return g_darkMode ? RGB(152, 168, 196) : RGB(88, 102, 128); }
static COLORREF PillBgColor(void)       { return g_darkMode ? RGB(34, 44, 66)    : RGB(244, 247, 253); }
static COLORREF PillHoverColor(void)    { return g_darkMode ? RGB(52, 68, 100)   : RGB(224, 234, 250); }
static COLORREF PillPressColor(void)    { return g_darkMode ? RGB(40, 56, 86)    : RGB(206, 220, 244); }
static COLORREF PillBorderColor(void)   { return g_darkMode ? RGB(74, 94, 130)   : RGB(204, 216, 236); }
static COLORREF AccentColor(void)       { return g_darkMode ? RGB(78, 140, 255)  : RGB(37, 99, 235); }
static COLORREF AccentTextColor(void)   { return RGB(255, 255, 255); }

static UINT GetWindowDpiSafe(HWND hwnd) {
    static GetDpiForWindowProc pGetDpiForWindow = NULL;
    static bool checked = false;
    if (!checked) {
        HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
        if (hUser32) {
            FARPROC fp = GetProcAddress(hUser32, "GetDpiForWindow");
            if (fp) memcpy(&pGetDpiForWindow, &fp, sizeof(pGetDpiForWindow));
        }
        checked = true;
    }
    if (pGetDpiForWindow && hwnd) {
        UINT d = pGetDpiForWindow(hwnd);
        if (d > 0) return d;
    }
    HDC hdc = GetDC(hwnd);
    UINT dpi = 96;
    if (hdc) {
        int y = GetDeviceCaps(hdc, LOGPIXELSY);
        if (y > 0) dpi = (UINT)y;
        ReleaseDC(hwnd, hdc);
    }
    return dpi;
}

static int ScaleDpi(int px) {
    return MulDiv(px, (int)g_dpi, 96);
}

static void ApplyGlassBackdrop(HWND hwnd) {
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (hDwm) {
        DwmSetWindowAttributeProc pSetAttr = NULL;
        DwmExtendFrameIntoClientAreaProc pExtend = NULL;
        FARPROC fp1 = GetProcAddress(hDwm, "DwmSetWindowAttribute");
        FARPROC fp2 = GetProcAddress(hDwm, "DwmExtendFrameIntoClientArea");
        if (fp1) memcpy(&pSetAttr, &fp1, sizeof(pSetAttr));
        if (fp2) memcpy(&pExtend, &fp2, sizeof(pExtend));

        if (pSetAttr) {
            BOOL dark = g_darkMode ? TRUE : FALSE;
            pSetAttr(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

            DWORD corner = DWMWCP_ROUND;
            pSetAttr(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

            DWORD backdrop = DWMSBT_TRANSIENTWINDOW; /* Acrylic glass on Win11 */
            pSetAttr(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
        }
        if (pExtend) {
            MARGINS m = { 1, 1, 1, 1 };
            pExtend(hwnd, &m);
        }
        FreeLibrary(hDwm);
    }

    /* Windows 10 acrylic blur fallback */
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        SetWindowCompositionAttributeProc pSetWca = NULL;
        FARPROC fp = GetProcAddress(hUser, "SetWindowCompositionAttribute");
        if (fp) memcpy(&pSetWca, &fp, sizeof(pSetWca));
        if (pSetWca) {
            ACCENT_POLICY accent;
            ZeroMemory(&accent, sizeof(accent));
            accent.AccentState = 4; /* ACCENT_ENABLE_ACRYLICBLURBEHIND */
            accent.AccentFlags = 2;
            accent.GradientColor = g_darkMode ? 0xD020140F : 0xD0F8EDE6; /* AABBGGRR */
            WINDOWCOMPOSITIONATTRIBDATA data;
            data.Attribute = 19; /* WCA_ACCENT_POLICY */
            data.Data = &accent;
            data.SizeOfData = sizeof(accent);
            pSetWca(hwnd, &data);
        }
    }
}

static const WCHAR *EncodingLabel(FileEncoding enc) {
    switch (enc) {
        case ENC_UTF8:     return L"UTF-8";
        case ENC_UTF8_BOM: return L"UTF-8 BOM";
        case ENC_UTF16_LE: return L"UTF-16 LE";
        case ENC_ANSI:     return L"ANSI";
        default:           return L"UTF-8";
    }
}

static const WCHAR *GetFileNamePart(const WCHAR *path) {
    const WCHAR *slash = wcsrchr(path, L'\\');
    const WCHAR *fslash = wcsrchr(path, L'/');
    const WCHAR *sep = slash;
    if (fslash && (!sep || fslash > sep)) sep = fslash;
    return sep ? sep + 1 : path;
}

static void ShowLastErrorBox(HWND hwnd, const WCHAR *prefix, DWORD err) {
    WCHAR *sysMsg = NULL;
    FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPWSTR)&sysMsg, 0, NULL);

    WCHAR msg[1024];
    if (sysMsg) {
        _snwprintf(msg, ARRAYSIZE(msg), L"%ls\n\n%ls", prefix, sysMsg);
        msg[ARRAYSIZE(msg) - 1] = L'\0';
        LocalFree(sysMsg);
    } else {
        _snwprintf(msg, ARRAYSIZE(msg), L"%ls\n\nError code: %lu", prefix, (unsigned long)err);
        msg[ARRAYSIZE(msg) - 1] = L'\0';
    }
    MessageBoxW(hwnd, msg, APP_NAME, MB_OK | MB_ICONERROR);
}

static void UpdateWindowTitle(void) {
    WCHAR title[MAX_PATH + 64];
    const WCHAR *name = g_hasFile ? GetFileNamePart(g_filePath) : L"Untitled";
    _snwprintf(title, ARRAYSIZE(title), L"%ls%ls - %ls",
               g_isDirty ? L"● " : L"", name, APP_NAME);
    title[ARRAYSIZE(title) - 1] = L'\0';
    SetWindowTextW(g_hMainWnd, title);
}

static int CountWords(const WCHAR *text, int len) {
    int words = 0;
    bool inWord = false;
    for (int i = 0; i < len; i++) {
        WCHAR c = text[i];
        bool isWs = (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n');
        if (!isWs && !inWord) {
            words++;
            inWord = true;
        } else if (isWs) {
            inWord = false;
        }
    }
    return words;
}

static void UpdateStatusBar(void) {
    if (!g_hEdit) return;

    DWORD selStart = 0, selEnd = 0;
    SendMessageW(g_hEdit, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);

    LRESULT lineIdx = SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)selEnd, 0);
    LRESULT lineStart = SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)lineIdx, 0);
    long long lineNum = (long long)lineIdx + 1;
    long long colNum = (lineStart >= 0) ? ((long long)selEnd - (long long)lineStart + 1) : 1;
    if (colNum < 1) colNum = 1;

    int charLen = GetWindowTextLengthW(g_hEdit);
    int words = 0;
    if (charLen > 0 && charLen < 2000000) {
        WCHAR *tmp = (WCHAR *)malloc(((size_t)charLen + 1) * sizeof(WCHAR));
        if (tmp) {
            GetWindowTextW(g_hEdit, tmp, charLen + 1);
            words = CountWords(tmp, charLen);
            free(tmp);
        }
    }

    _snwprintf(g_statusPos, ARRAYSIZE(g_statusPos), L"Ln %lld, Col %lld", lineNum, colNum);
    g_statusPos[ARRAYSIZE(g_statusPos) - 1] = L'\0';

    _snwprintf(g_statusCnt, ARRAYSIZE(g_statusCnt), L"%d %ls  ·  %d %ls",
               words, (words == 1 ? L"word" : L"words"),
               charLen, (charLen == 1 ? L"char" : L"chars"));
    g_statusCnt[ARRAYSIZE(g_statusCnt) - 1] = L'\0';

    _snwprintf(g_statusZoom, ARRAYSIZE(g_statusZoom), L"%d%%", g_zoomPct);
    g_statusZoom[ARRAYSIZE(g_statusZoom) - 1] = L'\0';

    _snwprintf(g_statusEnc, ARRAYSIZE(g_statusEnc), L"%ls", EncodingLabel(g_encoding));
    g_statusEnc[ARRAYSIZE(g_statusEnc) - 1] = L'\0';

    if (g_hMainWnd && g_showStatusBar) {
        InvalidateRect(g_hMainWnd, &g_rcStatus, FALSE);
    }
}

static void RebuildThemeBrush(void) {
    if (g_hEditBrush) DeleteObject(g_hEditBrush);
    g_hEditBrush = CreateSolidBrush(CardBgColor());
}

static void LayoutChildren(int clientWidth, int clientHeight) {
    int pad = ScaleDpi(14);
    int topBarH = ScaleDpi(44);
    int gap = ScaleDpi(6);
    int pillH = ScaleDpi(30);
    int statusH = g_showStatusBar ? ScaleDpi(30) : 0;

    int x = pad;
    int pillY = (topBarH + ScaleDpi(8) - pillH) / 2;
    for (int i = 0; i < NUM_PILLS; i++) {
        int w = ScaleDpi(g_pills[i].widthDp);
        /* Right-align zoom & theme pills when space allows */
        if (i == 6) {
            int rightW = 0;
            for (int j = 6; j < NUM_PILLS; j++) {
                rightW += ScaleDpi(g_pills[j].widthDp) + (j > 6 ? gap : 0);
            }
            int rx = clientWidth - pad - rightW;
            if (rx > x + gap) x = rx;
        }
        g_pills[i].rc.left   = x;
        g_pills[i].rc.top    = pillY;
        g_pills[i].rc.right  = x + w;
        g_pills[i].rc.bottom = pillY + pillH;
        x += w + gap;
    }

    int cardTop = topBarH + ScaleDpi(8);
    int cardBottom = clientHeight - statusH - ScaleDpi(10);
    if (cardBottom < cardTop + ScaleDpi(40)) cardBottom = cardTop + ScaleDpi(40);

    g_rcCard.left   = pad;
    g_rcCard.top    = cardTop;
    g_rcCard.right  = clientWidth - pad;
    g_rcCard.bottom = cardBottom;

    g_rcStatus.left   = pad;
    g_rcStatus.top    = cardBottom + ScaleDpi(4);
    g_rcStatus.right  = clientWidth - pad;
    g_rcStatus.bottom = clientHeight - ScaleDpi(4);

    if (g_hEdit) {
        int innerPadX = ScaleDpi(16);
        int innerPadY = ScaleDpi(12);
        int ex = g_rcCard.left + innerPadX;
        int ey = g_rcCard.top + innerPadY;
        int ew = (g_rcCard.right - g_rcCard.left) - innerPadX * 2;
        int eh = (g_rcCard.bottom - g_rcCard.top) - innerPadY * 2;
        if (ew < 10) ew = 10;
        if (eh < 10) eh = 10;
        MoveWindow(g_hEdit, ex, ey, ew, eh, TRUE);
    }
}

static void RebuildFonts(void) {
    int zoomedPt = MulDiv(g_baseFontPt, g_zoomPct, 100);
    if (zoomedPt < 4) zoomedPt = 4;

    LOGFONTW lf = g_baseLogFont;
    lf.lfHeight = -MulDiv(zoomedPt, (int)g_dpi, 72);
    lf.lfQuality = CLEARTYPE_QUALITY;

    HFONT newFont = CreateFontIndirectW(&lf);
    if (newFont) {
        if (g_hEdit) SendMessageW(g_hEdit, WM_SETFONT, (WPARAM)newFont, TRUE);
        if (g_hFont) DeleteObject(g_hFont);
        g_hFont = newFont;
    }

    LOGFONTW uf;
    ZeroMemory(&uf, sizeof(uf));
    uf.lfHeight = -MulDiv(9, (int)g_dpi, 72);
    uf.lfWeight = FW_NORMAL;
    uf.lfCharSet = DEFAULT_CHARSET;
    uf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(uf.lfFaceName, L"Segoe UI", LF_FACESIZE - 1);
    HFONT newUi = CreateFontIndirectW(&uf);
    if (newUi) {
        if (g_hUiFont) DeleteObject(g_hUiFont);
        g_hUiFont = newUi;
    }

    uf.lfWeight = FW_SEMIBOLD;
    HFONT newUiBold = CreateFontIndirectW(&uf);
    if (newUiBold) {
        if (g_hUiBoldFont) DeleteObject(g_hUiBoldFont);
        g_hUiBoldFont = newUiBold;
    }
}

static void SetZoom(int newZoom) {
    if (newZoom < ZOOM_MIN) newZoom = ZOOM_MIN;
    if (newZoom > ZOOM_MAX) newZoom = ZOOM_MAX;
    if (newZoom == g_zoomPct) return;
    g_zoomPct = newZoom;
    RebuildFonts();
    UpdateStatusBar();
    if (g_hMainWnd) InvalidateRect(g_hMainWnd, NULL, FALSE);
}

static void DrawRoundedRect(HDC hdc, const RECT *rc, int radius, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, radius, radius);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

static void PaintGlassUI(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    /* Background fill */
    HBRUSH bgBr = CreateSolidBrush(BgOuterColor());
    FillRect(mem, &rc, bgBr);
    DeleteObject(bgBr);

    /* Top subtle accent glow line */
    HBRUSH accentLine = CreateSolidBrush(AccentColor());
    RECT topLine = { 0, 0, w, ScaleDpi(2) };
    FillRect(mem, &topLine, accentLine);
    DeleteObject(accentLine);

    /* Draw Glass Pill Toolbar Buttons */
    SetBkMode(mem, TRANSPARENT);
    int pillRad = ScaleDpi(12);
    for (int i = 0; i < NUM_PILLS; i++) {
        const PillButton *p = &g_pills[i];
        bool isActive = (p->id == IDM_FORMAT_WORDWRAP && g_wordWrap) ||
                        (p->id == IDM_VIEW_DARKMODE && g_darkMode);
        bool isHover  = (i == g_hoverPill);
        bool isPress  = (i == g_pressPill);

        COLORREF fill   = isActive ? AccentColor()
                        : isPress  ? PillPressColor()
                        : isHover  ? PillHoverColor()
                                   : PillBgColor();
        COLORREF border = isActive ? AccentColor() : PillBorderColor();
        COLORREF txtCol = isActive ? AccentTextColor() : TextColor();

        DrawRoundedRect(mem, &p->rc, pillRad, fill, border);

        const WCHAR *label = p->label;
        if (p->id == IDM_VIEW_ZOOMRESET) label = g_statusZoom;
        else if (p->id == IDM_VIEW_DARKMODE) label = g_darkMode ? L"Dark" : L"Light";

        HGDIOBJ oldFont = SelectObject(mem, isActive ? g_hUiBoldFont : g_hUiFont);
        SetTextColor(mem, txtCol);
        RECT tr = p->rc;
        DrawTextW(mem, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, oldFont);
    }

    /* Draw Main Glass Editor Card */
    int cardRad = ScaleDpi(16);
    DrawRoundedRect(mem, &g_rcCard, cardRad, CardBgColor(), CardBorderColor());

    /* Draw Bottom Status Bar */
    if (g_showStatusBar) {
        HGDIOBJ oldFont = SelectObject(mem, g_hUiFont);
        SetTextColor(mem, MutedTextColor());

        RECT rLeft = g_rcStatus;
        rLeft.left += ScaleDpi(6);
        DrawTextW(mem, g_statusPos, -1, &rLeft, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT rCenter = g_rcStatus;
        DrawTextW(mem, g_statusCnt, -1, &rCenter, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        WCHAR rightTxt[80];
        _snwprintf(rightTxt, ARRAYSIZE(rightTxt), L"%ls   ·   %ls", g_statusZoom, g_statusEnc);
        rightTxt[ARRAYSIZE(rightTxt) - 1] = L'\0';
        RECT rRight = g_rcStatus;
        rRight.right -= ScaleDpi(6);
        DrawTextW(mem, rightTxt, -1, &rRight, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(mem, oldFont);
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT CALLBACK EditSubclassProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    (void)uIdSubclass;
    (void)dwRefData;

    switch (msg) {
        case WM_MOUSEWHEEL:
            if (GET_KEYSTATE_WPARAM(wParam) & MK_CONTROL) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta > 0) SetZoom(g_zoomPct + ZOOM_STEP);
                else if (delta < 0) SetZoom(g_zoomPct - ZOOM_STEP);
                return 0;
            }
            break;

        case WM_KEYUP:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP: {
            LRESULT res = DefSubclassProc(hwnd, msg, wParam, lParam);
            UpdateStatusBar();
            return res;
        }

        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, EditSubclassProc, EDIT_SUBCLASS_ID);
            break;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

static bool CreateEditControl(HWND hParent, const WCHAR *initialText) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL | ES_WANTRETURN;
    if (!g_wordWrap) {
        style |= WS_HSCROLL | ES_AUTOHSCROLL;
    }

    HWND hNew = CreateWindowExW(
        0, L"EDIT", initialText ? initialText : L"",
        style, 0, 0, 100, 100,
        hParent, (HMENU)(INT_PTR)IDC_EDIT, g_hInst, NULL);
    if (!hNew) return false;

    g_hEdit = hNew;
    SendMessageW(g_hEdit, EM_SETLIMITTEXT, 0, 0);
    if (g_hFont) SendMessageW(g_hEdit, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    SetWindowSubclass(g_hEdit, EditSubclassProc, EDIT_SUBCLASS_ID, 0);
    return true;
}

static void ToggleDarkMode(void) {
    g_darkMode = !g_darkMode;
    RebuildThemeBrush();
    ApplyGlassBackdrop(g_hMainWnd);
    if (g_hEdit) InvalidateRect(g_hEdit, NULL, TRUE);
    InvalidateRect(g_hMainWnd, NULL, TRUE);
}

static void ToggleWordWrap(void) {
    if (!g_hEdit) return;

    int len = GetWindowTextLengthW(g_hEdit);
    WCHAR *text = (WCHAR *)malloc(((size_t)len + 1) * sizeof(WCHAR));
    if (!text) return;
    GetWindowTextW(g_hEdit, text, len + 1);

    DWORD selStart = 0, selEnd = 0;
    SendMessageW(g_hEdit, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);
    BOOL modified = (BOOL)SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0);

    HWND hOld = g_hEdit;
    g_wordWrap = !g_wordWrap;

    if (CreateEditControl(g_hMainWnd, text)) {
        DestroyWindow(hOld);
        SendMessageW(g_hEdit, EM_SETSEL, (WPARAM)selStart, (LPARAM)selEnd);
        SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
        SendMessageW(g_hEdit, EM_SETMODIFY, (WPARAM)modified, 0);
        g_isDirty = (modified != FALSE);

        RECT rc;
        GetClientRect(g_hMainWnd, &rc);
        LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
        SetFocus(g_hEdit);
        InvalidateRect(g_hMainWnd, NULL, FALSE);
        UpdateStatusBar();
    } else {
        g_wordWrap = !g_wordWrap;
        g_hEdit = hOld;
    }

    free(text);
}

static WCHAR *NormalizeToCRLF(const WCHAR *src, size_t srcLen) {
    size_t outLen = 0;
    for (size_t i = 0; i < srcLen; i++) {
        if (src[i] == L'\r') {
            outLen += 2;
            if (i + 1 < srcLen && src[i + 1] == L'\n') i++;
        } else if (src[i] == L'\n') {
            outLen += 2;
        } else {
            outLen += 1;
        }
    }

    WCHAR *out = (WCHAR *)malloc((outLen + 1) * sizeof(WCHAR));
    if (!out) return NULL;

    size_t j = 0;
    for (size_t i = 0; i < srcLen; i++) {
        if (src[i] == L'\r') {
            out[j++] = L'\r';
            out[j++] = L'\n';
            if (i + 1 < srcLen && src[i + 1] == L'\n') i++;
        } else if (src[i] == L'\n') {
            out[j++] = L'\r';
            out[j++] = L'\n';
        } else {
            out[j++] = src[i];
        }
    }
    out[j] = L'\0';
    return out;
}

static void SanitizeEmbeddedNuls(WCHAR *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == L'\0') buf[i] = L' ';
    }
}

static bool LoadFileFromPath(const WCHAR *path) {
    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        ShowLastErrorBox(g_hMainWnd, L"Could not open file.", GetLastError());
        return false;
    }

    LARGE_INTEGER liSize;
    if (!GetFileSizeEx(hFile, &liSize)) {
        DWORD err = GetLastError();
        CloseHandle(hFile);
        ShowLastErrorBox(g_hMainWnd, L"Could not read file size.", err);
        return false;
    }

    if (liSize.QuadPart < 0 || (uint64_t)liSize.QuadPart > MAX_FILE_BYTES) {
        CloseHandle(hFile);
        MessageBoxW(g_hMainWnd, L"File is too large to open (limit is 64 MB).",
                    APP_NAME, MB_OK | MB_ICONWARNING);
        return false;
    }

    size_t fileSize = (size_t)liSize.QuadPart;
    unsigned char *raw = (unsigned char *)malloc(fileSize + 2);
    if (!raw) {
        CloseHandle(hFile);
        MessageBoxW(g_hMainWnd, L"Out of memory while opening file.", APP_NAME, MB_OK | MB_ICONERROR);
        return false;
    }

    size_t totalRead = 0;
    while (totalRead < fileSize) {
        DWORD chunk = (DWORD)((fileSize - totalRead) > (1u << 24) ? (1u << 24) : (fileSize - totalRead));
        DWORD readBytes = 0;
        if (!ReadFile(hFile, raw + totalRead, chunk, &readBytes, NULL)) {
            DWORD err = GetLastError();
            free(raw);
            CloseHandle(hFile);
            ShowLastErrorBox(g_hMainWnd, L"Could not read file.", err);
            return false;
        }
        if (readBytes == 0) break;
        totalRead += readBytes;
    }
    CloseHandle(hFile);
    raw[totalRead] = 0;
    raw[totalRead + 1] = 0;

    FileEncoding enc = ENC_UTF8;
    const unsigned char *payload = raw;
    size_t payloadLen = totalRead;
    WCHAR *wide = NULL;
    size_t wideLen = 0;

    if (totalRead >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) {
        enc = ENC_UTF8_BOM;
        payload = raw + 3;
        payloadLen = totalRead - 3;
    } else if (totalRead >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        enc = ENC_UTF16_LE;
        payload = raw + 2;
        payloadLen = (totalRead - 2) & ~(size_t)1;
    }

    if (enc == ENC_UTF16_LE) {
        wideLen = payloadLen / 2;
        wide = (WCHAR *)malloc((wideLen + 1) * sizeof(WCHAR));
        if (!wide) {
            free(raw);
            return false;
        }
        if (payloadLen > 0) memcpy(wide, payload, payloadLen);
        wide[wideLen] = L'\0';
    } else if (payloadLen == 0) {
        wide = (WCHAR *)calloc(1, sizeof(WCHAR));
        wideLen = 0;
        if (!wide) {
            free(raw);
            return false;
        }
    } else {
        UINT cp = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        int needed = MultiByteToWideChar(cp, flags, (const char *)payload, (int)payloadLen, NULL, 0);
        if (needed == 0 && enc == ENC_UTF8) {
            cp = CP_ACP;
            flags = 0;
            enc = ENC_ANSI;
            needed = MultiByteToWideChar(cp, flags, (const char *)payload, (int)payloadLen, NULL, 0);
        } else if (needed == 0) {
            flags = 0;
            needed = MultiByteToWideChar(cp, flags, (const char *)payload, (int)payloadLen, NULL, 0);
        }
        if (needed <= 0) {
            free(raw);
            MessageBoxW(g_hMainWnd, L"Could not decode text file.", APP_NAME, MB_OK | MB_ICONERROR);
            return false;
        }
        wide = (WCHAR *)malloc(((size_t)needed + 1) * sizeof(WCHAR));
        if (!wide) {
            free(raw);
            return false;
        }
        MultiByteToWideChar(cp, flags, (const char *)payload, (int)payloadLen, wide, needed);
        wide[needed] = L'\0';
        wideLen = (size_t)needed;
    }

    free(raw);
    SanitizeEmbeddedNuls(wide, wideLen);
    WCHAR *normalized = NormalizeToCRLF(wide, wideLen);
    free(wide);
    if (!normalized) return false;

    SetWindowTextW(g_hEdit, normalized);
    free(normalized);

    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(g_hEdit, EM_SETSEL, 0, 0);

    wcsncpy(g_filePath, path, MAX_PATH - 1);
    g_filePath[MAX_PATH - 1] = L'\0';
    g_hasFile = true;
    g_isDirty = false;
    g_encoding = enc;

    UpdateWindowTitle();
    UpdateStatusBar();
    return true;
}

static bool WriteAllBytes(HANDLE hFile, const unsigned char *data, size_t len) {
    size_t writtenTotal = 0;
    while (writtenTotal < len) {
        DWORD chunk = (DWORD)((len - writtenTotal) > (1u << 24) ? (1u << 24) : (len - writtenTotal));
        DWORD written = 0;
        if (!WriteFile(hFile, data + writtenTotal, chunk, &written, NULL) || written == 0) {
            return false;
        }
        writtenTotal += written;
    }
    return true;
}

static bool SaveFileToPath(const WCHAR *path) {
    int textLen = GetWindowTextLengthW(g_hEdit);
    WCHAR *text = (WCHAR *)malloc(((size_t)textLen + 1) * sizeof(WCHAR));
    if (!text) return false;
    GetWindowTextW(g_hEdit, text, textLen + 1);

    HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        free(text);
        ShowLastErrorBox(g_hMainWnd, L"Could not save file.", err);
        return false;
    }

    bool ok = true;
    DWORD lastErr = 0;

    if (g_encoding == ENC_UTF16_LE) {
        const unsigned char bom[2] = {0xFF, 0xFE};
        if (!WriteAllBytes(hFile, bom, 2) ||
            (textLen > 0 && !WriteAllBytes(hFile, (const unsigned char *)text, (size_t)textLen * sizeof(WCHAR)))) {
            ok = false;
            lastErr = GetLastError();
        }
    } else {
        UINT cp = (g_encoding == ENC_ANSI) ? CP_ACP : CP_UTF8;
        if (g_encoding == ENC_UTF8_BOM) {
            const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
            if (!WriteAllBytes(hFile, bom, 3)) {
                ok = false;
                lastErr = GetLastError();
            }
        }
        if (ok && textLen > 0) {
            int outBytes = WideCharToMultiByte(cp, 0, text, textLen, NULL, 0, NULL, NULL);
            if (outBytes <= 0) {
                ok = false;
                lastErr = GetLastError();
            } else {
                unsigned char *buf = (unsigned char *)malloc((size_t)outBytes);
                if (!buf) {
                    ok = false;
                    lastErr = ERROR_OUTOFMEMORY;
                } else {
                    WideCharToMultiByte(cp, 0, text, textLen, (char *)buf, outBytes, NULL, NULL);
                    if (!WriteAllBytes(hFile, buf, (size_t)outBytes)) {
                        ok = false;
                        lastErr = GetLastError();
                    }
                    free(buf);
                }
            }
        }
    }

    CloseHandle(hFile);
    free(text);

    if (!ok) {
        ShowLastErrorBox(g_hMainWnd, L"Could not write to file.", lastErr);
        return false;
    }

    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    wcsncpy(g_filePath, path, MAX_PATH - 1);
    g_filePath[MAX_PATH - 1] = L'\0';
    g_hasFile = true;
    g_isDirty = false;
    UpdateWindowTitle();
    UpdateStatusBar();
    return true;
}

static bool DoSaveAs(void) {
    WCHAR path[MAX_PATH] = {0};
    if (g_hasFile) wcsncpy(path, g_filePath, MAX_PATH - 1);
    else wcscpy(path, L"note.txt");

    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_hMainWnd;
    ofn.lpstrFilter = L"Text Documents (*.txt)\0*.txt\0Markdown (*.md)\0*.md\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"txt";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    if (!GetSaveFileNameW(&ofn)) return false;
    return SaveFileToPath(path);
}

static bool DoSave(void) {
    if (g_hasFile) return SaveFileToPath(g_filePath);
    return DoSaveAs();
}

static bool ConfirmSaveChanges(void) {
    if (!g_isDirty) return true;
    WCHAR msg[MAX_PATH + 80];
    const WCHAR *name = g_hasFile ? GetFileNamePart(g_filePath) : L"Untitled";
    _snwprintf(msg, ARRAYSIZE(msg), L"Do you want to save changes to %ls?", name);
    msg[ARRAYSIZE(msg) - 1] = L'\0';

    int choice = MessageBoxW(g_hMainWnd, msg, APP_NAME, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (choice == IDYES) return DoSave();
    if (choice == IDNO) return true;
    return false;
}

static void DoNew(void) {
    if (!ConfirmSaveChanges()) return;
    SetWindowTextW(g_hEdit, L"");
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    g_filePath[0] = L'\0';
    g_hasFile = false;
    g_isDirty = false;
    g_encoding = ENC_UTF8;
    UpdateWindowTitle();
    UpdateStatusBar();
}

static void DoOpen(void) {
    if (!ConfirmSaveChanges()) return;
    WCHAR path[MAX_PATH] = {0};
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_hMainWnd;
    ofn.lpstrFilter = L"Text Documents (*.txt;*.md;*.log)\0*.txt;*.md;*.log\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return;
    LoadFileFromPath(path);
}

static void DoSelectFont(void) {
    CHOOSEFONTW cf;
    LOGFONTW lf = g_baseLogFont;
    lf.lfHeight = -MulDiv(g_baseFontPt, (int)g_dpi, 72);

    ZeroMemory(&cf, sizeof(cf));
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner   = g_hMainWnd;
    cf.lpLogFont   = &lf;
    cf.Flags       = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT;

    if (ChooseFontW(&cf)) {
        g_baseLogFont = lf;
        if (cf.iPointSize > 0) {
            g_baseFontPt = cf.iPointSize / 10;
            if (g_baseFontPt < 6) g_baseFontPt = 6;
        }
        g_zoomPct = 100;
        RebuildFonts();
        UpdateStatusBar();
        InvalidateRect(g_hMainWnd, NULL, FALSE);
    }
}

static void DoInsertTimeDate(void) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    WCHAR timeBuf[64], dateBuf[64], combined[160];
    GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, timeBuf, ARRAYSIZE(timeBuf));
    GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, dateBuf, ARRAYSIZE(dateBuf));
    _snwprintf(combined, ARRAYSIZE(combined), L"%ls %ls", timeBuf, dateBuf);
    combined[ARRAYSIZE(combined) - 1] = L'\0';
    SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)combined);
    UpdateStatusBar();
}

static void InitDefaultFont(void) {
    ZeroMemory(&g_baseLogFont, sizeof(g_baseLogFont));
    g_baseLogFont.lfWeight = FW_NORMAL;
    g_baseLogFont.lfCharSet = DEFAULT_CHARSET;
    g_baseLogFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
    g_baseLogFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    g_baseLogFont.lfQuality = CLEARTYPE_QUALITY;
    g_baseLogFont.lfPitchAndFamily = DEFAULT_PITCH | FF_SWISS;
    wcsncpy(g_baseLogFont.lfFaceName, DEFAULT_FONT_NAME, LF_FACESIZE - 1);
    g_baseFontPt = DEFAULT_FONT_PT;
}

static int HitTestPill(int x, int y) {
    POINT pt = { x, y };
    for (int i = 0; i < NUM_PILLS; i++) {
        if (PtInRect(&g_pills[i].rc, pt)) return i;
    }
    return -1;
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hMainWnd = hwnd;
            g_dpi = GetWindowDpiSafe(hwnd);
            InitDefaultFont();
            RebuildThemeBrush();
            RebuildFonts();
            ApplyGlassBackdrop(hwnd);

            if (!CreateEditControl(hwnd, L"")) return -1;

            DragAcceptFiles(hwnd, TRUE);

            RECT rc;
            GetClientRect(hwnd, &rc);
            LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
            UpdateWindowTitle();
            UpdateStatusBar();
            SetFocus(g_hEdit);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; /* Double-buffered in WM_PAINT */

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintGlassUI(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = (HDC)wParam;
            SetTextColor(hdcEdit, TextColor());
            SetBkColor(hdcEdit, CardBgColor());
            return (LRESULT)g_hEditBrush;
        }

        case WM_MOUSEMOVE: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
            int idx = HitTestPill(x, y);
            if (idx != g_hoverPill) {
                g_hoverPill = idx;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, idx >= 0 ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            g_trackingMouse = false;
            if (g_hoverPill != -1 || g_pressPill != -1) {
                g_hoverPill = -1;
                g_pressPill = -1;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            int idx = HitTestPill((int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam));
            if (idx >= 0) {
                g_pressPill = idx;
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            break;
        }

        case WM_LBUTTONUP: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            int pressed = g_pressPill;
            if (pressed >= 0) {
                ReleaseCapture();
                g_pressPill = -1;
                int released = HitTestPill(x, y);
                InvalidateRect(hwnd, NULL, FALSE);
                if (released == pressed) {
                    SendMessageW(hwnd, WM_COMMAND, (WPARAM)g_pills[pressed].id, 0);
                }
                SetFocus(g_hEdit);
                return 0;
            }
            break;
        }

        case WM_SETFOCUS:
            if (g_hEdit) SetFocus(g_hEdit);
            return 0;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                LayoutChildren(LOWORD(lParam), HIWORD(lParam));
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_DPICHANGED: {
            UINT newDpi = HIWORD(wParam);
            if (newDpi > 0) g_dpi = newDpi;
            const RECT *suggested = (const RECT *)lParam;
            SetWindowPos(hwnd, NULL,
                         suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            RebuildFonts();
            RECT rc;
            GetClientRect(hwnd, &rc);
            LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
            InvalidateRect(hwnd, NULL, FALSE);
            UpdateStatusBar();
            return 0;
        }

        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wParam;
            WCHAR droppedPath[MAX_PATH] = {0};
            if (DragQueryFileW(hDrop, 0, droppedPath, MAX_PATH) > 0) {
                DWORD attrs = GetFileAttributesW(droppedPath);
                if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                    if (ConfirmSaveChanges()) LoadFileFromPath(droppedPath);
                }
            }
            DragFinish(hDrop);
            return 0;
        }

        case WM_COMMAND: {
            WORD id = LOWORD(wParam);
            WORD code = HIWORD(wParam);

            if (lParam != 0 && (HWND)lParam == g_hEdit) {
                if (code == EN_CHANGE) {
                    bool dirtyNow = (SendMessageW(g_hEdit, EM_GETMODIFY, 0, 0) != 0);
                    if (dirtyNow != g_isDirty) {
                        g_isDirty = dirtyNow;
                        UpdateWindowTitle();
                    }
                    UpdateStatusBar();
                } else if (code == EN_ERRSPACE || code == EN_MAXTEXT) {
                    MessageBoxW(hwnd, L"Not enough memory to hold more text.",
                                APP_NAME, MB_OK | MB_ICONWARNING);
                }
                return 0;
            }

            switch (id) {
                case IDM_FILE_NEW:       DoNew(); break;
                case IDM_FILE_OPEN:      DoOpen(); break;
                case IDM_FILE_SAVE:      DoSave(); break;
                case IDM_FILE_SAVEAS:    DoSaveAs(); break;
                case IDM_FILE_EXIT:      SendMessageW(hwnd, WM_CLOSE, 0, 0); break;
                case IDM_EDIT_UNDO:      SendMessageW(g_hEdit, EM_UNDO, 0, 0); UpdateStatusBar(); break;
                case IDM_EDIT_CUT:       SendMessageW(g_hEdit, WM_CUT, 0, 0); UpdateStatusBar(); break;
                case IDM_EDIT_COPY:      SendMessageW(g_hEdit, WM_COPY, 0, 0); break;
                case IDM_EDIT_PASTE:     SendMessageW(g_hEdit, WM_PASTE, 0, 0); UpdateStatusBar(); break;
                case IDM_EDIT_DELETE:    SendMessageW(g_hEdit, WM_CLEAR, 0, 0); UpdateStatusBar(); break;
                case IDM_EDIT_SELECTALL: SendMessageW(g_hEdit, EM_SETSEL, 0, -1); UpdateStatusBar(); break;
                case IDM_EDIT_TIMEDATE:  DoInsertTimeDate(); break;
                case IDM_FORMAT_WORDWRAP: ToggleWordWrap(); break;
                case IDM_FORMAT_FONT:     DoSelectFont(); break;
                case IDM_VIEW_DARKMODE:   ToggleDarkMode(); break;
                case IDM_VIEW_ZOOMIN:     SetZoom(g_zoomPct + ZOOM_STEP); break;
                case IDM_VIEW_ZOOMOUT:    SetZoom(g_zoomPct - ZOOM_STEP); break;
                case IDM_VIEW_ZOOMRESET:  SetZoom(100); break;
                default: break;
            }
            return 0;
        }

        case WM_CLOSE:
            if (ConfirmSaveChanges()) DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (g_hFont)       { DeleteObject(g_hFont); g_hFont = NULL; }
            if (g_hUiFont)     { DeleteObject(g_hUiFont); g_hUiFont = NULL; }
            if (g_hUiBoldFont) { DeleteObject(g_hUiBoldFont); g_hUiBoldFont = NULL; }
            if (g_hEditBrush)  { DeleteObject(g_hEditBrush); g_hEditBrush = NULL; }
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static HACCEL BuildAccelerators(void) {
    ACCEL accels[] = {
        { FVIRTKEY | FCONTROL,          'N',           IDM_FILE_NEW       },
        { FVIRTKEY | FCONTROL,          'O',           IDM_FILE_OPEN      },
        { FVIRTKEY | FCONTROL,          'S',           IDM_FILE_SAVE      },
        { FVIRTKEY | FCONTROL | FSHIFT, 'S',           IDM_FILE_SAVEAS    },
        { FVIRTKEY | FCONTROL,          'D',           IDM_VIEW_DARKMODE  },
        { FVIRTKEY | FCONTROL,          'A',           IDM_EDIT_SELECTALL },
        { FVIRTKEY | FCONTROL,          'Z',           IDM_EDIT_UNDO      },
        { FVIRTKEY | FCONTROL,          'X',           IDM_EDIT_CUT       },
        { FVIRTKEY | FCONTROL,          'C',           IDM_EDIT_COPY      },
        { FVIRTKEY | FCONTROL,          'V',           IDM_EDIT_PASTE     },
        { FVIRTKEY,                     VK_F5,         IDM_EDIT_TIMEDATE  },
        { FVIRTKEY | FCONTROL,          VK_OEM_PLUS,   IDM_VIEW_ZOOMIN    },
        { FVIRTKEY | FCONTROL,          VK_ADD,        IDM_VIEW_ZOOMIN    },
        { FVIRTKEY | FCONTROL,          VK_OEM_MINUS,  IDM_VIEW_ZOOMOUT   },
        { FVIRTKEY | FCONTROL,          VK_SUBTRACT,   IDM_VIEW_ZOOMOUT   },
        { FVIRTKEY | FCONTROL,          '0',           IDM_VIEW_ZOOMRESET },
        { FVIRTKEY | FCONTROL,          VK_NUMPAD0,    IDM_VIEW_ZOOMRESET },
    };
    return CreateAcceleratorTableW(accels, (int)ARRAYSIZE(accels));
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    g_hInst = hInstance;

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = hInstance;
    wc.hIcon         = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APPICON),
                                         IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    wc.hIconSm       = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APPICON),
                                         IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                         GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszMenuName  = NULL; /* Modern glass pill toolbar replaces classic menu bar */
    wc.lpszClassName = WINDOW_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        MessageBoxW(NULL, L"Failed to register window class.", APP_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }

    UINT sysDpi = GetWindowDpiSafe(NULL);
    int winW = MulDiv(920, (int)sysDpi, 96);
    int winH = MulDiv(620, (int)sysDpi, 96);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - winW) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - winH) / 2;
    if (x < wa.left) x = wa.left;
    if (y < wa.top)  y = wa.top;

    HWND hwnd = CreateWindowExW(
        0, WINDOW_CLASS_NAME, L"Untitled - " APP_NAME,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, winW, winH,
        NULL, NULL, hInstance, NULL);
    if (!hwnd) {
        MessageBoxW(NULL, L"Failed to create main window.", APP_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }

    g_hAccel = BuildAccelerators();

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2 && argv[1][0] != L'\0') {
        LoadFileFromPath(argv[1]);
    }
    if (argv) LocalFree(argv);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!g_hAccel || !TranslateAcceleratorW(hwnd, g_hAccel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (g_hAccel) DestroyAcceleratorTable(g_hAccel);
    return (int)msg.wParam;
}
