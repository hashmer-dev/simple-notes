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
#include <richedit.h>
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

/* Custom .hashmer binary file header:
 * 8-byte magic "HASHMER\x01" + uint32_t version (1) + uint32_t payloadLen + RTF bytes */
#define HASHMER_MAGIC       "HASHMER\x01"
#define HASHMER_MAGIC_LEN   8
#define HASHMER_VERSION     1u

/* Command IDs for new features */
#define IDM_FORMAT_BOLD     3010
#define IDM_FORMAT_ITALIC   3011
#define IDM_VIEW_DARKMODE   3007
#define IDM_FONT_BASE       5000
#define IDM_FONT_CUSTOM     5999

/* DWM & Windows 10/11 Undocumented Accent definitions */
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
#ifndef DWMSBT_TRANSIENTWINDOW
#define DWMSBT_TRANSIENTWINDOW 3
#endif

typedef enum {
    ENC_HASHMER = 0,
    ENC_UTF8,
    ENC_UTF8_BOM,
    ENC_UTF16_LE,
    ENC_ANSI
} FileEncoding;

typedef UINT    (WINAPI *GetDpiForWindowProc)(HWND);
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

/* 30 curated fonts available on Windows */
static const WCHAR *g_fontList[] = {
    L"Segoe UI",
    L"Calibri",
    L"Arial",
    L"Georgia",
    L"Verdana",
    L"Tahoma",
    L"Trebuchet MS",
    L"Times New Roman",
    L"Cambria",
    L"Consolas",
    L"Cascadia Code",
    L"Courier New",
    L"Lucida Console",
    L"Lucida Sans Unicode",
    L"Palatino Linotype",
    L"Garamond",
    L"Book Antiqua",
    L"Century Gothic",
    L"Candara",
    L"Corbel",
    L"Constantia",
    L"Franklin Gothic Medium",
    L"Impact",
    L"Comic Sans MS",
    L"Bahnschrift",
    L"Sitka Text",
    L"Ebrima",
    L"Nirmala UI",
    L"Malgun Gothic",
    L"Microsoft YaHei"
};
#define NUM_FONTS ((int)(sizeof(g_fontList) / sizeof(g_fontList[0])))

typedef struct {
    int         id;
    const WCHAR *label;
    int         widthDp;
    RECT        rc;
    bool        isToggle;
} PillButton;

static PillButton g_pills[] = {
    { IDM_FILE_NEW,        L"New",     50, {0}, false },
    { IDM_FILE_OPEN,       L"Open",    54, {0}, false },
    { IDM_FILE_SAVE,       L"Save",    52, {0}, false },
    { IDM_FORMAT_BOLD,     L"B",       32, {0}, true  },
    { IDM_FORMAT_ITALIC,   L"I",       32, {0}, true  },
    { IDM_FORMAT_WORDWRAP, L"Wrap",    52, {0}, true  },
    { IDM_FORMAT_FONT,     L"Font ▾",  68, {0}, false },
    { IDM_VIEW_DARKMODE,   L"Theme",   56, {0}, true  },
    { IDM_VIEW_ZOOMOUT,    L"-",       30, {0}, false },
    { IDM_VIEW_ZOOMRESET,  L"100%",    50, {0}, false },
    { IDM_VIEW_ZOOMIN,     L"+",       30, {0}, false },
};
#define NUM_PILLS ((int)(sizeof(g_pills) / sizeof(g_pills[0])))

/* Application state */
static HINSTANCE    g_hInst          = NULL;
static HMODULE      g_hRichEditMod   = NULL;
static const WCHAR *g_richClass      = L"EDIT";
static HWND         g_hMainWnd       = NULL;
static HWND         g_hEdit          = NULL;
static HFONT        g_hUiFont        = NULL;
static HFONT        g_hUiBoldFont    = NULL;
static HFONT        g_hUiItalicFont  = NULL;
static HACCEL       g_hAccel         = NULL;

static WCHAR        g_filePath[MAX_PATH] = {0};
static bool         g_hasFile        = false;
static bool         g_isDirty        = false;
static bool         g_wordWrap       = true;
static bool         g_showStatusBar  = true;
static bool         g_darkMode       = false; /* Default: Sky Blue & Cream Pale White */
static FileEncoding g_encoding       = ENC_HASHMER;

static WCHAR        g_currentFont[LF_FACESIZE] = DEFAULT_FONT_NAME;
static int          g_baseFontPt     = DEFAULT_FONT_PT;
static int          g_zoomPct        = 100;
static UINT         g_dpi            = 96;
static bool         g_selBold        = false;
static bool         g_selItalic      = false;

static int          g_hoverPill      = -1;
static int          g_pressPill      = -1;
static bool         g_trackingMouse  = false;

static RECT         g_rcCard         = {0};
static RECT         g_rcStatus       = {0};
static WCHAR        g_statusPos[64]  = L"Ln 1, Col 1";
static WCHAR        g_statusCnt[64]  = L"0 words  ·  0 chars";
static WCHAR        g_statusZoom[32] = L"100%";
static WCHAR        g_statusEnc[48]  = L"HASHMER";

/* Sky Blue & Cream Pale White Palette (Light default) + Dark Glass option */
static COLORREF BgOuterColor(void)      { return g_darkMode ? RGB(15, 22, 36)    : RGB(214, 234, 248); }
static COLORREF CardBgColor(void)       { return g_darkMode ? RGB(24, 34, 52)    : RGB(255, 253, 246); }
static COLORREF CardBorderColor(void)   { return g_darkMode ? RGB(68, 92, 128)   : RGB(165, 206, 236); }
static COLORREF TextColor(void)         { return g_darkMode ? RGB(236, 242, 252) : RGB(28, 42, 58);    }
static COLORREF MutedTextColor(void)    { return g_darkMode ? RGB(152, 174, 206) : RGB(70, 102, 134);  }
static COLORREF PillBgColor(void)       { return g_darkMode ? RGB(34, 48, 72)    : RGB(248, 251, 255); }
static COLORREF PillHoverColor(void)    { return g_darkMode ? RGB(52, 74, 110)   : RGB(202, 230, 250); }
static COLORREF PillPressColor(void)    { return g_darkMode ? RGB(40, 60, 92)    : RGB(178, 216, 244); }
static COLORREF PillBorderColor(void)   { return g_darkMode ? RGB(74, 100, 140)  : RGB(170, 208, 236); }
static COLORREF AccentColor(void)       { return g_darkMode ? RGB(78, 152, 255)  : RGB(56, 152, 224);  }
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

            DWORD backdrop = DWMSBT_TRANSIENTWINDOW;
            pSetAttr(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
        }
        if (pExtend) {
            MARGINS m = { 1, 1, 1, 1 };
            pExtend(hwnd, &m);
        }
        FreeLibrary(hDwm);
    }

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
            accent.GradientColor = g_darkMode ? 0xD024160F : 0xD0F8EAD6; /* AABBGGRR */
            WINDOWCOMPOSITIONATTRIBDATA data = { 19, &accent, sizeof(accent) };
            pSetWca(hwnd, &data);
        }
    }
}

static bool HasExtension(const WCHAR *path, const WCHAR *ext) {
    size_t plen = wcslen(path);
    size_t elen = wcslen(ext);
    if (plen < elen) return false;
    return _wcsicmp(path + plen - elen, ext) == 0;
}

static const WCHAR *EncodingLabel(FileEncoding enc) {
    switch (enc) {
        case ENC_HASHMER:  return L".hashmer";
        case ENC_UTF8:     return L"UTF-8";
        case ENC_UTF8_BOM: return L"UTF-8 BOM";
        case ENC_UTF16_LE: return L"UTF-16 LE";
        case ENC_ANSI:     return L"ANSI";
        default:           return L".hashmer";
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
    const WCHAR *name = g_hasFile ? GetFileNamePart(g_filePath) : L"Untitled.hashmer";
    _snwprintf(title, ARRAYSIZE(title), L"%ls%ls - %ls",
               g_isDirty ? L"● " : L"", name, APP_NAME);
    title[ARRAYSIZE(title) - 1] = L'\0';
    SetWindowTextW(g_hMainWnd, title);
}

static void UpdateFormatStateFromSelection(void) {
    if (!g_hEdit) return;
    CHARFORMAT2W cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.cbSize = sizeof(cf);
    SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    bool b = (cf.dwEffects & CFE_BOLD) != 0;
    bool it = (cf.dwEffects & CFE_ITALIC) != 0;
    if (b != g_selBold || it != g_selItalic) {
        g_selBold = b;
        g_selItalic = it;
        if (g_hMainWnd) InvalidateRect(g_hMainWnd, NULL, FALSE);
    }
}

static void ApplyEditorThemeAndDefaultFont(void) {
    if (!g_hEdit) return;
    SendMessageW(g_hEdit, EM_SETBKGNDCOLOR, 0, (LPARAM)CardBgColor());

    CHARFORMAT2W cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
    cf.yHeight = MulDiv(g_baseFontPt, g_zoomPct, 100) * 20; /* twips */
    if (cf.yHeight < 80) cf.yHeight = 80;
    cf.crTextColor = TextColor();
    cf.dwEffects = 0;
    wcsncpy(cf.szFaceName, g_currentFont, LF_FACESIZE - 1);
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
}

static void ApplyFontToSelectionOrAll(const WCHAR *fontName) {
    wcsncpy(g_currentFont, fontName, LF_FACESIZE - 1);
    g_currentFont[LF_FACESIZE - 1] = L'\0';
    if (!g_hEdit) return;

    CHARRANGE cr;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);

    CHARFORMAT2W cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE;
    cf.yHeight = MulDiv(g_baseFontPt, g_zoomPct, 100) * 20;
    wcsncpy(cf.szFaceName, g_currentFont, LF_FACESIZE - 1);

    if (cr.cpMin == cr.cpMax) {
        SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
        SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    } else {
        SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    }
    SendMessageW(g_hEdit, EM_SETMODIFY, TRUE, 0);
    g_isDirty = true;
    UpdateWindowTitle();
}

static void ToggleCharEffect(DWORD mask, DWORD effect) {
    if (!g_hEdit) return;
    CHARFORMAT2W cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.cbSize = sizeof(cf);
    SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    bool isOn = (cf.dwEffects & effect) != 0;
    cf.dwMask = mask;
    cf.dwEffects = isOn ? 0 : effect;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    UpdateFormatStateFromSelection();
    SendMessageW(g_hEdit, EM_SETMODIFY, TRUE, 0);
    g_isDirty = true;
    UpdateWindowTitle();
    InvalidateRect(g_hMainWnd, NULL, FALSE);
}

static int CountWords(const WCHAR *text, int len) {
    int words = 0;
    bool inWord = false;
    for (int i = 0; i < len; i++) {
        WCHAR c = text[i];
        bool isWs = (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n');
        if (!isWs && !inWord) { words++; inWord = true; }
        else if (isWs) inWord = false;
    }
    return words;
}

static void UpdateStatusBar(void) {
    if (!g_hEdit) return;

    CHARRANGE cr = {0, 0};
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);

    LRESULT lineIdx = SendMessageW(g_hEdit, EM_EXLINEFROMCHAR, 0, (LPARAM)cr.cpMax);
    LRESULT lineStart = SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)lineIdx, 0);
    long long lineNum = (long long)lineIdx + 1;
    long long colNum = (lineStart >= 0) ? ((long long)cr.cpMax - (long long)lineStart + 1) : 1;
    if (colNum < 1) colNum = 1;

    GETTEXTLENGTHEX gtl = { GTL_NUMCHARS | GTL_PRECISE, 1200 };
    int charLen = (int)SendMessageW(g_hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    int words = 0;
    if (charLen > 0 && charLen < 2000000) {
        WCHAR *tmp = (WCHAR *)malloc(((size_t)charLen + 1) * sizeof(WCHAR));
        if (tmp) {
            GETTEXTEX gt = { ((DWORD)charLen + 1) * sizeof(WCHAR), GT_DEFAULT, 1200, NULL, NULL };
            SendMessageW(g_hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)tmp);
            words = CountWords(tmp, (int)wcslen(tmp));
            free(tmp);
        }
    }

    _snwprintf(g_statusPos, ARRAYSIZE(g_statusPos), L"Ln %lld, Col %lld", lineNum, colNum);
    g_statusPos[ARRAYSIZE(g_statusPos) - 1] = L'\0';

    _snwprintf(g_statusCnt, ARRAYSIZE(g_statusCnt), L"%d %ls  ·  %d %ls  ·  %ls",
               words, (words == 1 ? L"word" : L"words"),
               charLen, (charLen == 1 ? L"char" : L"chars"),
               g_currentFont);
    g_statusCnt[ARRAYSIZE(g_statusCnt) - 1] = L'\0';

    _snwprintf(g_statusZoom, ARRAYSIZE(g_statusZoom), L"%d%%", g_zoomPct);
    g_statusZoom[ARRAYSIZE(g_statusZoom) - 1] = L'\0';

    _snwprintf(g_statusEnc, ARRAYSIZE(g_statusEnc), L"%ls", EncodingLabel(g_encoding));
    g_statusEnc[ARRAYSIZE(g_statusEnc) - 1] = L'\0';

    UpdateFormatStateFromSelection();
    if (g_hMainWnd && g_showStatusBar) {
        InvalidateRect(g_hMainWnd, &g_rcStatus, FALSE);
    }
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
        if (i == 7) {
            int rightW = 0;
            for (int j = 7; j < NUM_PILLS; j++) {
                rightW += ScaleDpi(g_pills[j].widthDp) + (j > 7 ? gap : 0);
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

static void RebuildUiFonts(void) {
    LOGFONTW uf;
    ZeroMemory(&uf, sizeof(uf));
    uf.lfHeight = -MulDiv(9, (int)g_dpi, 72);
    uf.lfWeight = FW_NORMAL;
    uf.lfCharSet = DEFAULT_CHARSET;
    uf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(uf.lfFaceName, L"Segoe UI", LF_FACESIZE - 1);

    HFONT f1 = CreateFontIndirectW(&uf);
    if (f1) { if (g_hUiFont) DeleteObject(g_hUiFont); g_hUiFont = f1; }

    uf.lfWeight = FW_BOLD;
    HFONT f2 = CreateFontIndirectW(&uf);
    if (f2) { if (g_hUiBoldFont) DeleteObject(g_hUiBoldFont); g_hUiBoldFont = f2; }

    uf.lfWeight = FW_NORMAL;
    uf.lfItalic = TRUE;
    HFONT f3 = CreateFontIndirectW(&uf);
    if (f3) { if (g_hUiItalicFont) DeleteObject(g_hUiItalicFont); g_hUiItalicFont = f3; }
}

static void SetZoom(int newZoom) {
    if (newZoom < ZOOM_MIN) newZoom = ZOOM_MIN;
    if (newZoom > ZOOM_MAX) newZoom = ZOOM_MAX;
    if (newZoom == g_zoomPct) return;
    g_zoomPct = newZoom;
    if (g_hEdit) {
        SendMessageW(g_hEdit, EM_SETZOOM, (WPARAM)g_zoomPct, 100);
    }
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

    HBRUSH bgBr = CreateSolidBrush(BgOuterColor());
    FillRect(mem, &rc, bgBr);
    DeleteObject(bgBr);

    /* Subtle sky-blue top accent bar */
    HBRUSH accentLine = CreateSolidBrush(AccentColor());
    RECT topLine = { 0, 0, w, ScaleDpi(3) };
    FillRect(mem, &topLine, accentLine);
    DeleteObject(accentLine);

    SetBkMode(mem, TRANSPARENT);
    int pillRad = ScaleDpi(12);
    for (int i = 0; i < NUM_PILLS; i++) {
        const PillButton *p = &g_pills[i];
        bool isActive = (p->id == IDM_FORMAT_WORDWRAP && g_wordWrap) ||
                        (p->id == IDM_FORMAT_BOLD && g_selBold) ||
                        (p->id == IDM_FORMAT_ITALIC && g_selItalic) ||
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
        else if (p->id == IDM_VIEW_DARKMODE) label = g_darkMode ? L"Dark" : L"Sky";

        HFONT f = g_hUiFont;
        if (p->id == IDM_FORMAT_BOLD || isActive) f = g_hUiBoldFont;
        else if (p->id == IDM_FORMAT_ITALIC) f = g_hUiItalicFont;

        HGDIOBJ oldFont = SelectObject(mem, f);
        SetTextColor(mem, txtCol);
        RECT tr = p->rc;
        DrawTextW(mem, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, oldFont);
    }

    int cardRad = ScaleDpi(16);
    DrawRoundedRect(mem, &g_rcCard, cardRad, CardBgColor(), CardBorderColor());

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

/* RichEdit stream callbacks */
typedef struct {
    unsigned char *buf;
    size_t         len;
    size_t         cap;
} MemBuf;

static DWORD CALLBACK StreamOutCallback(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG *pcb) {
    MemBuf *mb = (MemBuf *)dwCookie;
    if (!mb || cb <= 0) { *pcb = 0; return 0; }
    size_t needed = mb->len + (size_t)cb;
    if (needed > mb->cap) {
        size_t newCap = mb->cap ? mb->cap * 2 : 4096;
        while (newCap < needed) newCap *= 2;
        unsigned char *nb = (unsigned char *)realloc(mb->buf, newCap);
        if (!nb) return 1;
        mb->buf = nb;
        mb->cap = newCap;
    }
    memcpy(mb->buf + mb->len, pbBuff, (size_t)cb);
    mb->len += (size_t)cb;
    *pcb = cb;
    return 0;
}

typedef struct {
    const unsigned char *buf;
    size_t               len;
    size_t               pos;
} ReadBuf;

static DWORD CALLBACK StreamInCallback(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG *pcb) {
    ReadBuf *rb = (ReadBuf *)dwCookie;
    if (!rb || rb->pos >= rb->len || cb <= 0) { *pcb = 0; return 0; }
    size_t avail = rb->len - rb->pos;
    size_t take = ((size_t)cb < avail) ? (size_t)cb : avail;
    memcpy(pbBuff, rb->buf + rb->pos, take);
    rb->pos += take;
    *pcb = (LONG)take;
    return 0;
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

static bool CreateEditControl(HWND hParent) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL | ES_WANTRETURN;
    if (!g_wordWrap) {
        style |= WS_HSCROLL | ES_AUTOHSCROLL;
    }

    HWND hNew = CreateWindowExW(
        0, g_richClass, L"",
        style, 0, 0, 100, 100,
        hParent, (HMENU)(INT_PTR)IDC_EDIT, g_hInst, NULL);
    if (!hNew) return false;

    g_hEdit = hNew;
    SendMessageW(g_hEdit, EM_EXLIMITTEXT, 0, 0x7FFFFFFF);
    SendMessageW(g_hEdit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
    ApplyEditorThemeAndDefaultFont();
    SetWindowSubclass(g_hEdit, EditSubclassProc, EDIT_SUBCLASS_ID, 0);
    return true;
}

static void ToggleDarkMode(void) {
    g_darkMode = !g_darkMode;
    ApplyGlassBackdrop(g_hMainWnd);
    ApplyEditorThemeAndDefaultFont();
    InvalidateRect(g_hMainWnd, NULL, TRUE);
}

static void ToggleWordWrap(void) {
    if (!g_hEdit) return;
    /* Toggle RichEdit word wrap cleanly without losing formatting */
    g_wordWrap = !g_wordWrap;
    SendMessageW(g_hEdit, EM_SETTARGETDEVICE, 0, g_wordWrap ? 0 : 1);
    InvalidateRect(g_hMainWnd, NULL, FALSE);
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

static bool LoadFileFromPath(const WCHAR *path) {
    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        ShowLastErrorBox(g_hMainWnd, L"Could not open file.", GetLastError());
        return false;
    }

    LARGE_INTEGER liSize;
    if (!GetFileSizeEx(hFile, &liSize) || liSize.QuadPart < 0 || (uint64_t)liSize.QuadPart > MAX_FILE_BYTES) {
        CloseHandle(hFile);
        MessageBoxW(g_hMainWnd, L"File is too large or unreadable (limit 64 MB).", APP_NAME, MB_OK | MB_ICONWARNING);
        return false;
    }

    size_t fileSize = (size_t)liSize.QuadPart;
    unsigned char *raw = (unsigned char *)malloc(fileSize + 2);
    if (!raw) { CloseHandle(hFile); return false; }

    size_t totalRead = 0;
    while (totalRead < fileSize) {
        DWORD chunk = (DWORD)((fileSize - totalRead) > (1u << 24) ? (1u << 24) : (fileSize - totalRead));
        DWORD readBytes = 0;
        if (!ReadFile(hFile, raw + totalRead, chunk, &readBytes, NULL) || readBytes == 0) break;
        totalRead += readBytes;
    }
    CloseHandle(hFile);
    raw[totalRead] = 0;
    raw[totalRead + 1] = 0;

    if (HasExtension(path, L".hashmer")) {
        if (totalRead < HASHMER_MAGIC_LEN + 8 || memcmp(raw, HASHMER_MAGIC, HASHMER_MAGIC_LEN) != 0) {
            free(raw);
            MessageBoxW(g_hMainWnd,
                        L"This file is not a valid Simple Notes (.hashmer) note.",
                        APP_NAME, MB_OK | MB_ICONWARNING);
            return false;
        }
        uint32_t ver = 0, payloadLen = 0;
        memcpy(&ver, raw + HASHMER_MAGIC_LEN, 4);
        memcpy(&payloadLen, raw + HASHMER_MAGIC_LEN + 4, 4);
        if (ver != HASHMER_VERSION || HASHMER_MAGIC_LEN + 8 + payloadLen > totalRead) {
            free(raw);
            MessageBoxW(g_hMainWnd,
                        L"This .hashmer file is corrupted or from an unsupported version.",
                        APP_NAME, MB_OK | MB_ICONERROR);
            return false;
        }
        ReadBuf rb = { raw + HASHMER_MAGIC_LEN + 8, payloadLen, 0 };
        EDITSTREAM es = { (DWORD_PTR)&rb, 0, StreamInCallback };
        SendMessageW(g_hEdit, EM_STREAMIN, SF_RTF, (LPARAM)&es);
        g_encoding = ENC_HASHMER;
    } else {
        FileEncoding enc = ENC_UTF8;
        const unsigned char *payload = raw;
        size_t payloadLen = totalRead;
        WCHAR *wide = NULL;

        if (totalRead >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) {
            enc = ENC_UTF8_BOM; payload = raw + 3; payloadLen = totalRead - 3;
        } else if (totalRead >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
            enc = ENC_UTF16_LE; payload = raw + 2; payloadLen = (totalRead - 2) & ~(size_t)1;
        }

        if (enc == ENC_UTF16_LE) {
            size_t wl = payloadLen / 2;
            wide = (WCHAR *)malloc((wl + 1) * sizeof(WCHAR));
            if (wide) {
                if (payloadLen > 0) memcpy(wide, payload, payloadLen);
                wide[wl] = L'\0';
            }
        } else {
            UINT cp = CP_UTF8;
            int needed = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, (const char *)payload, (int)payloadLen, NULL, 0);
            if (needed == 0 && enc == ENC_UTF8) {
                cp = CP_ACP; enc = ENC_ANSI;
                needed = MultiByteToWideChar(cp, 0, (const char *)payload, (int)payloadLen, NULL, 0);
            }
            if (needed > 0) {
                wide = (WCHAR *)malloc(((size_t)needed + 1) * sizeof(WCHAR));
                if (wide) {
                    MultiByteToWideChar(cp, 0, (const char *)payload, (int)payloadLen, wide, needed);
                    wide[needed] = L'\0';
                }
            }
        }
        if (wide) {
            SetWindowTextW(g_hEdit, wide);
            free(wide);
        } else {
            SetWindowTextW(g_hEdit, L"");
        }
        ApplyEditorThemeAndDefaultFont();
        g_encoding = enc;
    }

    free(raw);
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    CHARRANGE cr0 = {0, 0};
    SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr0);

    wcsncpy(g_filePath, path, MAX_PATH - 1);
    g_filePath[MAX_PATH - 1] = L'\0';
    g_hasFile = true;
    g_isDirty = false;
    UpdateWindowTitle();
    UpdateStatusBar();
    return true;
}

static bool SaveFileToPath(const WCHAR *path) {
    HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        ShowLastErrorBox(g_hMainWnd, L"Could not save file.", GetLastError());
        return false;
    }

    bool ok = true;
    if (HasExtension(path, L".hashmer")) {
        MemBuf mb = { NULL, 0, 0 };
        EDITSTREAM es = { (DWORD_PTR)&mb, 0, StreamOutCallback };
        SendMessageW(g_hEdit, EM_STREAMOUT, SF_RTF, (LPARAM)&es);

        uint32_t ver = HASHMER_VERSION;
        uint32_t plen = (uint32_t)mb.len;
        ok = WriteAllBytes(hFile, (const unsigned char *)HASHMER_MAGIC, HASHMER_MAGIC_LEN) &&
             WriteAllBytes(hFile, (const unsigned char *)&ver, 4) &&
             WriteAllBytes(hFile, (const unsigned char *)&plen, 4) &&
             (mb.len == 0 || WriteAllBytes(hFile, mb.buf, mb.len));
        free(mb.buf);
        g_encoding = ENC_HASHMER;
    } else {
        GETTEXTLENGTHEX gtl = { GTL_NUMCHARS | GTL_USECRLF, 1200 };
        int textLen = (int)SendMessageW(g_hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
        WCHAR *text = (WCHAR *)malloc(((size_t)textLen + 1) * sizeof(WCHAR));
        if (text) {
            GETTEXTEX gt = { ((DWORD)textLen + 1) * sizeof(WCHAR), GT_USECRLF, 1200, NULL, NULL };
            SendMessageW(g_hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)text);
            int actual = (int)wcslen(text);
            if (actual > 0) {
                int outBytes = WideCharToMultiByte(CP_UTF8, 0, text, actual, NULL, 0, NULL, NULL);
                if (outBytes > 0) {
                    unsigned char *buf = (unsigned char *)malloc((size_t)outBytes);
                    if (buf) {
                        WideCharToMultiByte(CP_UTF8, 0, text, actual, (char *)buf, outBytes, NULL, NULL);
                        ok = WriteAllBytes(hFile, buf, (size_t)outBytes);
                        free(buf);
                    }
                }
            }
            free(text);
        }
        g_encoding = ENC_UTF8;
    }

    CloseHandle(hFile);
    if (!ok) {
        MessageBoxW(g_hMainWnd, L"Could not write file.", APP_NAME, MB_OK | MB_ICONERROR);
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
    else wcscpy(path, L"note.hashmer");

    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_hMainWnd;
    ofn.lpstrFilter = L"Hashmer Notes (*.hashmer)\0*.hashmer\0Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"hashmer";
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
    const WCHAR *name = g_hasFile ? GetFileNamePart(g_filePath) : L"Untitled.hashmer";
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
    ApplyEditorThemeAndDefaultFont();
    SendMessageW(g_hEdit, EM_SETMODIFY, FALSE, 0);
    SendMessageW(g_hEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    g_filePath[0] = L'\0';
    g_hasFile = false;
    g_isDirty = false;
    g_encoding = ENC_HASHMER;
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
    ofn.lpstrFilter = L"Hashmer Notes (*.hashmer)\0*.hashmer\0Text Documents (*.txt;*.md;*.log)\0*.txt;*.md;*.log\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return;
    LoadFileFromPath(path);
}

static void DoShowFontMenu(HWND hwnd, int pillIdx) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    for (int i = 0; i < NUM_FONTS; i++) {
        UINT flags = MF_STRING;
        if (_wcsicmp(g_currentFont, g_fontList[i]) == 0) flags |= MF_CHECKED;
        AppendMenuW(hMenu, flags, (UINT_PTR)(IDM_FONT_BASE + i), g_fontList[i]);
    }
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_FONT_CUSTOM, L"More Fonts...");

    POINT pt = { g_pills[pillIdx].rc.left, g_pills[pillIdx].rc.bottom + ScaleDpi(4) };
    ClientToScreen(hwnd, &pt);
    TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(hMenu);
}

static void DoSelectCustomFont(void) {
    CHOOSEFONTW cf;
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight = -MulDiv(g_baseFontPt, (int)g_dpi, 72);
    lf.lfWeight = g_selBold ? FW_BOLD : FW_NORMAL;
    lf.lfItalic = g_selItalic ? TRUE : FALSE;
    wcsncpy(lf.lfFaceName, g_currentFont, LF_FACESIZE - 1);

    ZeroMemory(&cf, sizeof(cf));
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner   = g_hMainWnd;
    cf.lpLogFont   = &lf;
    cf.Flags       = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT;

    if (ChooseFontW(&cf)) {
        if (cf.iPointSize > 0) {
            g_baseFontPt = cf.iPointSize / 10;
            if (g_baseFontPt < 6) g_baseFontPt = 6;
        }
        ApplyFontToSelectionOrAll(lf.lfFaceName);
        UpdateStatusBar();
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
            RebuildUiFonts();
            ApplyGlassBackdrop(hwnd);

            if (!CreateEditControl(hwnd)) return -1;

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
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintGlassUI(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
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
                    if (g_pills[pressed].id == IDM_FORMAT_FONT) {
                        DoShowFontMenu(hwnd, pressed);
                    } else {
                        SendMessageW(hwnd, WM_COMMAND, (WPARAM)g_pills[pressed].id, 0);
                    }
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
            RebuildUiFonts();
            RECT rc;
            GetClientRect(hwnd, &rc);
            LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
            InvalidateRect(hwnd, NULL, FALSE);
            UpdateStatusBar();
            return 0;
        }

        case WM_NOTIFY: {
            NMHDR *hdr = (NMHDR *)lParam;
            if (hdr && hdr->idFrom == IDC_EDIT && hdr->code == EN_SELCHANGE) {
                UpdateStatusBar();
            }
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
                }
                return 0;
            }

            if (id >= IDM_FONT_BASE && id < IDM_FONT_BASE + NUM_FONTS) {
                ApplyFontToSelectionOrAll(g_fontList[id - IDM_FONT_BASE]);
                UpdateStatusBar();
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
                case IDM_FORMAT_BOLD:    ToggleCharEffect(CFM_BOLD, CFE_BOLD); break;
                case IDM_FORMAT_ITALIC:  ToggleCharEffect(CFM_ITALIC, CFE_ITALIC); break;
                case IDM_FORMAT_WORDWRAP: ToggleWordWrap(); break;
                case IDM_FORMAT_FONT:    DoShowFontMenu(hwnd, 6); break;
                case IDM_FONT_CUSTOM:    DoSelectCustomFont(); break;
                case IDM_VIEW_DARKMODE:  ToggleDarkMode(); break;
                case IDM_VIEW_ZOOMIN:    SetZoom(g_zoomPct + ZOOM_STEP); break;
                case IDM_VIEW_ZOOMOUT:   SetZoom(g_zoomPct - ZOOM_STEP); break;
                case IDM_VIEW_ZOOMRESET: SetZoom(100); break;
                default: break;
            }
            return 0;
        }

        case WM_CLOSE:
            if (ConfirmSaveChanges()) DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (g_hUiFont)       { DeleteObject(g_hUiFont); g_hUiFont = NULL; }
            if (g_hUiBoldFont)   { DeleteObject(g_hUiBoldFont); g_hUiBoldFont = NULL; }
            if (g_hUiItalicFont) { DeleteObject(g_hUiItalicFont); g_hUiItalicFont = NULL; }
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
        { FVIRTKEY | FCONTROL,          'B',           IDM_FORMAT_BOLD    },
        { FVIRTKEY | FCONTROL,          'I',           IDM_FORMAT_ITALIC  },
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

    /* Load RichEdit (supports per-selection Bold, Italic, Fonts & RTF for .hashmer) */
    g_hRichEditMod = LoadLibraryW(L"Msftedit.dll");
    if (g_hRichEditMod) {
        g_richClass = MSFTEDIT_CLASS;
    } else {
        g_hRichEditMod = LoadLibraryW(L"Riched20.dll");
        if (g_hRichEditMod) g_richClass = RICHEDIT_CLASSW;
    }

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
    wc.lpszMenuName  = NULL;
    wc.lpszClassName = WINDOW_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        MessageBoxW(NULL, L"Failed to register window class.", APP_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }

    UINT sysDpi = GetWindowDpiSafe(NULL);
    int winW = MulDiv(960, (int)sysDpi, 96);
    int winH = MulDiv(640, (int)sysDpi, 96);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - winW) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - winH) / 2;
    if (x < wa.left) x = wa.left;
    if (y < wa.top)  y = wa.top;

    HWND hwnd = CreateWindowExW(
        0, WINDOW_CLASS_NAME, L"Untitled.hashmer - " APP_NAME,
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
    if (g_hRichEditMod) FreeLibrary(g_hRichEditMod);
    return (int)msg.wParam;
}
