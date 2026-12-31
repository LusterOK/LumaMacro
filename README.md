# Luma Macro

Lightweight Geometry Dash macro recorder/player for **GD 2.2081** and **Geode SDK 5.10.1**. Created for joke, vibecoded with ChatGPT.

## Current prototype

- Frame-synchronised input playback via `GJBaseGameLayer::processCommands`.
- Captures button down/up events via `GJBaseGameLayer::handleButton`.
- P1/P2 event field.
- Own plain-text `.luma` format.
- Hotkeys configurable in Geode settings.

## Hotkeys

| Key | Action |
| --- | --- |
| F6 | Start recording; press again to save |
| F7 | Play the currently loaded macro |
| F8 | Stop |
| F9 | Reload `last.luma` |

Macros are stored at the mod save directory under `macros/last.luma`.

## Build

The GitHub Actions workflow builds the Windows Geode package for GD 2.2081. Open **Actions → Build Luma Macro** and download the `LumaMacro-Windows` artifact after a successful run.

Local build requires Geode SDK 5.10.1 and the Windows C++ toolchain:

```powershell
geode sdk install
geode sdk install-binaries
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --config RelWithDebInfo
```

## Format example

```text
LUMA 1
TICKRATE 240
EVENTS 3
12 P1 DOWN 1
15 P1 UP 1
48 P1 DOWN 1
```

Event rows are `frame player action button`. Player is `P1` or `P2`; action is `DOWN` or `UP`.

## Status

Early prototype. Treat builds as experimental until tested in Geometry Dash 2.2081. Full practice-mode/dual-mode correctness and checkpoint handling are not yet implemented.
