# Simple Notes

A fast, lightweight, zero-dependency notepad app for Windows (x86-64).

## Features

- **File:** New (`Ctrl+N`), Open (`Ctrl+O`), Save (`Ctrl+S`), Save As (`Ctrl+Shift+S`), Exit (`Alt+F4`), with unsaved-changes prompts (`*` in title bar)
- **Edit:** Undo (`Ctrl+Z`), Cut (`Ctrl+X`), Copy (`Ctrl+C`), Paste (`Ctrl+V`), Delete (`Del`), Select All (`Ctrl+A`), insert Time/Date (`F5`)
- **Format & View:** Toggle Word Wrap (on by default), Font picker (`Segoe UI` 11pt default), Zoom In/Out/Reset (`Ctrl++`, `Ctrl+-`, `Ctrl+0`, or `Ctrl + Mouse Wheel`), toggleable Status Bar (line/column, character count, zoom %, encoding)
- **Encodings:** UTF-8 (with/without BOM), UTF-16 LE, and ANSI fallback, with CRLF normalization on load
- **Integration:** Drag-and-drop or command-line file opening (`SimpleNotes.exe note.txt`), Per-Monitor V2 DPI awareness, embedded multi-resolution icon (16px–256px)
- **Portable:** Single ~42 KB executable using only built-in Windows system DLLs (`COMCTL32`, `comdlg32`, `GDI32`, `KERNEL32`, `msvcrt`, `SHELL32`, `USER32`)

## Download / Usage

Download `SimpleNotes.exe` and double-click to run on 64-bit Windows 10/11 (no installer required).

> Because the executable is unsigned, Windows SmartScreen may show an unrecognized app warning on first launch. Click **More info** → **Run anyway** if you trust the file.

## Build from Source

Cross-compile on Linux using MinGW-w64:

```bash
python3 make_icon.py
x86_64-w64-mingw32-windres resource.rc -O coff -o resource.o
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -municode -mwindows \
  notes.c resource.o -o SimpleNotes.exe \
  -lcomctl32 -lcomdlg32 -lshell32 -lgdi32 -luser32 -lkernel32 -static-libgcc -s
```
