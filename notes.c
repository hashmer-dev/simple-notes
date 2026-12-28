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
#include <shellapi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "resource.h"

#define APP_NAME            L"Simple Notes"
#define WINDOW_CLASS_NAME   L"SimpleNotesMainWindow"
#define MAX_FILE_BYTES      (64u * 1024u * 1024u) /* 64 MB safety cap */
#define EDIT_SUBCLASS_ID    1
#define ZOOM_MIN            25
#define ZOOM_MAX            500
#define ZOOM_STEP           10
#define DEFAULT_FONT_PT     11
#define DEFAULT_FONT_NAME   L"Segoe UI"

typedef enum {
    ENC_UTF8 = 0,
    ENC_UTF8_BOM,
    ENC_UTF16_LE,
    ENC_ANSI
} FileEncoding;

typedef UINT (WINAPI *GetDpiForWindowProc)(HWND);

/* Application state */
static HINSTANCE    g_hInst          = NULL;
static HWND         g_hMainWnd       = NULL;
static HWND         g_hEdit          = NULL;
static HWND         g_hStatus        = NULL;
static HFONT        g_hFont          = NULL;
static HFONT        g_hStatusFont    = NULL;
static HACCEL       g_hAccel         = NULL;

static WCHAR        g_filePath[MAX_PATH] = {0};
static bool         g_hasFile        = false;
static bool         g_isDirty        = false;
static bool         g_wordWrap       = true;
static bool         g_showStatusBar  = true;
static FileEncoding g_encoding       = ENC_UTF8;

static LOGFONTW     g_baseLogFont    = {0};
static int          g_baseFontPt     = DEFAULT_FONT_PT;
static int          g_zoomPct        = 100;
static UINT         g_dpi            = 96;

/* Status bar caching to avoid redundant redraws */
static WCHAR        g_lastPart0[64]  = {0};
static WCHAR        g_lastPart1[64]  = {0};
static WCHAR        g_lastPart2[32]  = {0};
static WCHAR        g_lastPart3[32]  = {0};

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
               g_isDirty ? L"*" : L"", name, APP_NAME);
    title[ARRAYSIZE(title) - 1] = L'\0';
    SetWindowTextW(g_hMainWnd, title);
}

static void SetStatusTextIfChanged(int part, const WCHAR *text, WCHAR *cache, size_t cacheLen) {
    if (!g_hStatus) return;
    if (wcscmp(cache, text) != 0) {
        wcsncpy(cache, text, cacheLen - 1);
        cache[cacheLen - 1] = L'\0';
        SendMessageW(g_hStatus, SB_SETTEXTW, (WPARAM)part, (LPARAM)text);
    }
}

static void UpdateStatusBar(void) {
    if (!g_hStatus || !g_hEdit || !g_showStatusBar) return;

    DWORD selStart = 0, selEnd = 0;
    SendMessageW(g_hEdit, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);

    LRESULT lineIdx = SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)selEnd, 0);
    LRESULT lineStart = SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)lineIdx, 0);
    long long lineNum = (long long)lineIdx + 1;
    long long colNum = (lineStart >= 0) ? ((long long)selEnd - (long long)lineStart + 1) : 1;
    if (colNum < 1) colNum = 1;

    int charLen = GetWindowTextLengthW(g_hEdit);

    WCHAR p0[64], p1[64], p2[32], p3[32];
    _snwprintf(p0, ARRAYSIZE(p0), L"  Ln %lld, Col %lld", lineNum, colNum);
    p0[ARRAYSIZE(p0) - 1] = L'\0';

    if (charLen == 1) {
        _snwprintf(p1, ARRAYSIZE(p1), L"  1 char");
    } else {
        _snwprintf(p1, ARRAYSIZE(p1), L"  %d chars", charLen);
    }
    p1[ARRAYSIZE(p1) - 1] = L'\0';

    _snwprintf(p2, ARRAYSIZE(p2), L"  %d%%", g_zoomPct);
    p2[ARRAYSIZE(p2) - 1] = L'\0';

    _snwprintf(p3, ARRAYSIZE(p3), L"  %ls", EncodingLabel(g_encoding));
    p3[ARRAYSIZE(p3) - 1] = L'\0';

    SetStatusTextIfChanged(0, p0, g_lastPart0, ARRAYSIZE(g_lastPart0));
    SetStatusTextIfChanged(1, p1, g_lastPart1, ARRAYSIZE(g_lastPart1));
    SetStatusTextIfChanged(2, p2, g_lastPart2, ARRAYSIZE(g_lastPart2));
    SetStatusTextIfChanged(3, p3, g_lastPart3, ARRAYSIZE(g_lastPart3));
}

static void UpdateStatusBarParts(int clientWidth) {
    if (!g_hStatus) return;
    int encW  = ScaleDpi(96);
    int zoomW = ScaleDpi(64);
    int cntW  = ScaleDpi(108);
    int parts[4];
    parts[0] = clientWidth - (cntW + zoomW + encW);
    if (parts[0] < ScaleDpi(120)) parts[0] = ScaleDpi(120);
    parts[1] = clientWidth - (zoomW + encW);
    parts[2] = clientWidth - encW;
    parts[3] = -1;
    SendMessageW(g_hStatus, SB_SETPARTS, 4, (LPARAM)parts);
}

static void LayoutChildren(int clientWidth, int clientHeight) {
    int statusHeight = 0;
    if (g_hStatus) {
        if (g_showStatusBar) {
            ShowWindow(g_hStatus, SW_SHOW);
            SendMessageW(g_hStatus, WM_SIZE, 0, 0);
            UpdateStatusBarParts(clientWidth);
            RECT rcStatus;
            GetWindowRect(g_hStatus, &rcStatus);
            statusHeight = rcStatus.bottom - rcStatus.top;
        } else {
            ShowWindow(g_hStatus, SW_HIDE);
        }
    }
    if (g_hEdit) {
        int editH = clientHeight - statusHeight;
        if (editH < 0) editH = 0;
        MoveWindow(g_hEdit, 0, 0, clientWidth, editH, TRUE);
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
        if (g_hEdit) {
            SendMessageW(g_hEdit, WM_SETFONT, (WPARAM)newFont, TRUE);
        }
        if (g_hFont) DeleteObject(g_hFont);
        g_hFont = newFont;
    }

    LOGFONTW slf;
    ZeroMemory(&slf, sizeof(slf));
    slf.lfHeight = -MulDiv(9, (int)g_dpi, 72);
    slf.lfWeight = FW_NORMAL;
    slf.lfCharSet = DEFAULT_CHARSET;
    slf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(slf.lfFaceName, L"Segoe UI", LF_FACESIZE - 1);
    HFONT newStatusFont = CreateFontIndirectW(&slf);
    if (newStatusFont) {
        if (g_hStatus) {
            SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)newStatusFont, TRUE);
        }
        if (g_hStatusFont) DeleteObject(g_hStatusFont);
        g_hStatusFont = newStatusFont;
    }
}

static void ApplyEditMargins(void) {
    if (!g_hEdit) return;
    int m = ScaleDpi(10);
    SendMessageW(g_hEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(m, m));
}

static void SetZoom(int newZoom) {
    if (newZoom < ZOOM_MIN) newZoom = ZOOM_MIN;
    if (newZoom > ZOOM_MAX) newZoom = ZOOM_MAX;
    if (newZoom == g_zoomPct) return;
    g_zoomPct = newZoom;
    RebuildFonts();
    UpdateStatusBar();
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
    if (g_hFont) {
        SendMessageW(g_hEdit, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    }
    ApplyEditMargins();
    SetWindowSubclass(g_hEdit, EditSubclassProc, EDIT_SUBCLASS_ID, 0);
    return true;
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

        HMENU hMenu = GetMenu(g_hMainWnd);
        if (hMenu) {
            CheckMenuItem(hMenu, IDM_FORMAT_WORDWRAP,
                          MF_BYCOMMAND | (g_wordWrap ? MF_CHECKED : MF_UNCHECKED));
        }
        UpdateStatusBar();
    } else {
        /* Revert flag on unexpected failure */
        g_wordWrap = !g_wordWrap;
        g_hEdit = hOld;
    }

    free(text);
}

static void ToggleStatusBar(void) {
    g_showStatusBar = !g_showStatusBar;
    HMENU hMenu = GetMenu(g_hMainWnd);
    if (hMenu) {
        CheckMenuItem(hMenu, IDM_VIEW_STATUSBAR,
                      MF_BYCOMMAND | (g_showStatusBar ? MF_CHECKED : MF_UNCHECKED));
    }
    RECT rc;
    GetClientRect(g_hMainWnd, &rc);
    LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
    if (g_showStatusBar) {
        UpdateStatusBar();
    }
}

/* Normalize CR/LF/CRLF -> CRLF so Win32 EDIT control displays lines accurately. */
static WCHAR *NormalizeToCRLF(const WCHAR *src, size_t srcLen) {
    /* First pass: exact output length */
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

/* Replace embedded NULs with spaces so EDIT doesn't truncate silently. */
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
            MessageBoxW(g_hMainWnd, L"Out of memory while decoding file.", APP_NAME, MB_OK | MB_ICONERROR);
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
            /* Fall back to system ANSI code page */
            cp = CP_ACP;
            flags = 0;
            enc = ENC_ANSI;
            needed = MultiByteToWideChar(cp, flags, (const char *)payload, (int)payloadLen, NULL, 0);
        } else if (needed == 0) {
            /* UTF-8 BOM but invalid byte sequence: decode permissively */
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
            MessageBoxW(g_hMainWnd, L"Out of memory while decoding file.", APP_NAME, MB_OK | MB_ICONERROR);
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

    if (!normalized) {
        MessageBoxW(g_hMainWnd, L"Out of memory while loading text.", APP_NAME, MB_OK | MB_ICONERROR);
        return false;
    }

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
    if (!text) {
        MessageBoxW(g_hMainWnd, L"Out of memory while saving file.", APP_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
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
    if (g_hasFile) {
        wcsncpy(path, g_filePath, MAX_PATH - 1);
    } else {
        wcscpy(path, L"note.txt");
    }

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

/* Returns true if it is safe to proceed (user saved or discarded changes). */
static bool ConfirmSaveChanges(void) {
    if (!g_isDirty) return true;

    WCHAR msg[MAX_PATH + 80];
    const WCHAR *name = g_hasFile ? GetFileNamePart(g_filePath) : L"Untitled";
    _snwprintf(msg, ARRAYSIZE(msg), L"Do you want to save changes to %ls?", name);
    msg[ARRAYSIZE(msg) - 1] = L'\0';

    int choice = MessageBoxW(g_hMainWnd, msg, APP_NAME,
                             MB_YESNOCANCEL | MB_ICONQUESTION);
    if (choice == IDYES) {
        return DoSave();
    }
    if (choice == IDNO) {
        return true;
    }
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

static void UpdateEditMenuState(HMENU hMenu) {
    if (!g_hEdit) return;
    BOOL canUndo = (BOOL)SendMessageW(g_hEdit, EM_CANUNDO, 0, 0);
    DWORD start = 0, end = 0;
    SendMessageW(g_hEdit, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);
    BOOL hasSel = (end > start);
    BOOL canPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) ||
                    IsClipboardFormatAvailable(CF_TEXT);

    EnableMenuItem(hMenu, IDM_EDIT_UNDO,   MF_BYCOMMAND | (canUndo  ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_CUT,    MF_BYCOMMAND | (hasSel   ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_COPY,   MF_BYCOMMAND | (hasSel   ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_DELETE, MF_BYCOMMAND | (hasSel   ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_PASTE,  MF_BYCOMMAND | (canPaste ? MF_ENABLED : MF_GRAYED));
}

static void ShowAboutDialog(void) {
    MessageBoxW(
        g_hMainWnd,
        L"Simple Notes v1.0\n\n"
        L"A fast, lightweight, zero-dependency notepad for Windows.\n"
        L"Supports UTF-8, UTF-16 LE, ANSI, Word Wrap, Zoom, and Drag & Drop.",
        L"About Simple Notes",
        MB_OK | MB_ICONINFORMATION);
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

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hMainWnd = hwnd;
            g_dpi = GetWindowDpiSafe(hwnd);
            InitDefaultFont();
            RebuildFonts();

            if (!CreateEditControl(hwnd, L"")) {
                return -1;
            }

            g_hStatus = CreateWindowExW(
                0, STATUSCLASSNAMEW, NULL,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                0, 0, 0, 0,
                hwnd, (HMENU)(INT_PTR)IDC_STATUSBAR, g_hInst, NULL);
            if (g_hStatus && g_hStatusFont) {
                SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)g_hStatusFont, TRUE);
            }

            DragAcceptFiles(hwnd, TRUE);

            RECT rc;
            GetClientRect(hwnd, &rc);
            LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
            UpdateWindowTitle();
            UpdateStatusBar();
            SetFocus(g_hEdit);
            return 0;
        }

        case WM_SETFOCUS:
            if (g_hEdit) SetFocus(g_hEdit);
            return 0;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                LayoutChildren(LOWORD(lParam), HIWORD(lParam));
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
            ApplyEditMargins();
            RECT rc;
            GetClientRect(hwnd, &rc);
            LayoutChildren(rc.right - rc.left, rc.bottom - rc.top);
            UpdateStatusBar();
            return 0;
        }

        case WM_INITMENUPOPUP:
            UpdateEditMenuState((HMENU)wParam);
            return 0;

        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wParam;
            WCHAR droppedPath[MAX_PATH] = {0};
            if (DragQueryFileW(hDrop, 0, droppedPath, MAX_PATH) > 0) {
                DWORD attrs = GetFileAttributesW(droppedPath);
                if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                    if (ConfirmSaveChanges()) {
                        LoadFileFromPath(droppedPath);
                    }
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

                case IDM_EDIT_UNDO:
                    SendMessageW(g_hEdit, EM_UNDO, 0, 0);
                    UpdateStatusBar();
                    break;
                case IDM_EDIT_CUT:
                    SendMessageW(g_hEdit, WM_CUT, 0, 0);
                    UpdateStatusBar();
                    break;
                case IDM_EDIT_COPY:
                    SendMessageW(g_hEdit, WM_COPY, 0, 0);
                    break;
                case IDM_EDIT_PASTE:
                    SendMessageW(g_hEdit, WM_PASTE, 0, 0);
                    UpdateStatusBar();
                    break;
                case IDM_EDIT_DELETE:
                    SendMessageW(g_hEdit, WM_CLEAR, 0, 0);
                    UpdateStatusBar();
                    break;
                case IDM_EDIT_SELECTALL:
                    SendMessageW(g_hEdit, EM_SETSEL, 0, -1);
                    UpdateStatusBar();
                    break;
                case IDM_EDIT_TIMEDATE:
                    DoInsertTimeDate();
                    break;

                case IDM_FORMAT_WORDWRAP: ToggleWordWrap(); break;
                case IDM_FORMAT_FONT:     DoSelectFont(); break;
                case IDM_VIEW_ZOOMIN:     SetZoom(g_zoomPct + ZOOM_STEP); break;
                case IDM_VIEW_ZOOMOUT:    SetZoom(g_zoomPct - ZOOM_STEP); break;
                case IDM_VIEW_ZOOMRESET:  SetZoom(100); break;
                case IDM_VIEW_STATUSBAR:  ToggleStatusBar(); break;

                case IDM_HELP_ABOUT:      ShowAboutDialog(); break;
                default: break;
            }
            return 0;
        }

        case WM_CLOSE:
            if (ConfirmSaveChanges()) {
                DestroyWindow(hwnd);
            }
            return 0;

        case WM_DESTROY:
            if (g_hFont)       { DeleteObject(g_hFont); g_hFont = NULL; }
            if (g_hStatusFont) { DeleteObject(g_hStatusFont); g_hStatusFont = NULL; }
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

    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_BAR_CLASSES;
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
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszMenuName  = MAKEINTRESOURCEW(IDM_MAINMENU);
    wc.lpszClassName = WINDOW_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        MessageBoxW(NULL, L"Failed to register window class.", APP_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }

    /* Scale initial window size using system DPI and center on screen work area */
    UINT sysDpi = GetWindowDpiSafe(NULL);
    int winW = MulDiv(860, (int)sysDpi, 96);
    int winH = MulDiv(580, (int)sysDpi, 96);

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

    /* Open file passed via command line (e.g. "SimpleNotes.exe mynote.txt") */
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
