# DJ Voice

Always-on sample capture for streamers and DJs. The app keeps a rolling buffer
of whatever plays on your output device; one hotkey later, the last few seconds
are a saved clip you can trim, organise and fire from the soundboard.

This repository contains the stage-1 MVP from `DJ_Voice_MANUAL.md`, built with
C++20 and Qt 6.

## What works

- **Rolling capture** of the system output (WASAPI loopback on Windows) into a
  thread-safe ring buffer, 3–60 s, default 5 s.
- **Window capture**: pick a window in Capture and the app records only that
  application's audio (WASAPI process loopback, Windows 10 2004 or newer),
  leaving music, notifications and other apps out of the buffer.
- **One-key save** (`Ctrl+Shift+F10` by default): the newest N seconds are
  copied and written on a worker thread, so capture never stalls.
- **Library** of every saved clip: SQLite metadata, search, sort, rename,
  favourite, delete, WAV import.
- **Editor**: waveform with drag selection, trim, normalise, 500 ms fades,
  play the unsaved edit, save a copy.
- **Soundboard**: 9 pads with global hotkeys (F1–F9 by default), overlapping
  playback, per-pad sample and key configuration.
- **Settings** page: storage folders, soundboard volume, backend and hotkey
  status, interface language.
- **Russian and English UI**, switched live in Settings and remembered in
  `QSettings`.
- **App icon**: a minimal soundwave mark, used by the window and (through
  `res/djvoice.rc`) by Windows Explorer, the taskbar and Alt+Tab.

## Build

Requirements: CMake 3.21+, a C++20 compiler, Qt 6.5+ with the Core, Gui,
Widgets, Sql, Multimedia and Test modules.

Windows (MSVC, from a Developer Prompt):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Linux (for development and CI):

```bash
sudo apt-get install qt6-base-dev qt6-multimedia-dev libqt6sql6-sqlite cmake ninja-build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Run and test

```bash
./build/djvoice
QT_QPA_PLATFORM=offscreen ./build/tests/tst_core   # or: ctest --test-dir build
```

On platforms without WASAPI the capture backend is a deterministic 440 Hz tone
generator, shown in the UI as "Development tone". Everything else — buffering,
saving, library, editor, soundboard — behaves exactly as on Windows, which is
what the local tests use. The Windows binary itself is built and tested by
`.github/workflows/build-windows.yml` on every push to `main`.

Only one backend is wired per platform: `ToneCaptureSource.cpp` defines the
factory functions behind `#ifndef _WIN32`, because two definitions of the same
symbols let the linker pick the tone generator for the Windows build.

## Where data lives

- Samples: `<AppData>/DJVoice/DJ Voice/samples`
- Library database: `<AppData>/DJVoice/DJ Voice/library.sqlite`
- Settings: platform `QSettings` storage under the same organisation name
- UI language: `ui/language` in `QSettings` (`ru` by default, `en` optional)

Buffered audio stays in memory and is never written until you save a clip.

## Layout

```
src/core/        audio types, ring buffer, WAV I/O, naming, offline edits
src/capture/     CaptureSource interface, WASAPI loopback + process loopback,
                 dev tone source
src/i18n/        English→Russian interface dictionary and language switch
src/library/     SQLite database and SampleLibrary service
src/soundboard/  overlapping playback and global hotkeys
src/app/         AppController: capture, export, settings, wiring
src/ui/          dark Qt Widgets UI (dashboard, capture, library, editor,
                 soundboard, settings) plus the widget-tree translator
res/             application icon (SVG, PNG, ICO) and the Windows resource script
tests/           Qt Test suite for the core, WAV, library and capture piping
```

## Known limits

- Process (window) capture needs Windows 10 2004 or newer; older systems fall
  back to whole-output loopback with an error message.
- Windows-only code (WASAPI, process loopback, the Win32 hotkey thread) is
  compiled and tested on the Windows runner in CI, not in the Linux workspace.
- The editor is deliberately simple: no zoom, scrub or undo history beyond
  "Revert" reloading the file.
- Effect rack, virtual microphone routing and disc cache are stage 2 of the
  manual and are not implemented.
