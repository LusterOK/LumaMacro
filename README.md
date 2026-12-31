# Luma Macro

Lightweight Geometry Dash macro recorder/player for **GD 2.2081** and **Geode SDK 5.10.1**.

## Controls

| Key | Action |
| --- | --- |
| F10 | Open / close the ImGui control panel |
| F6 | Start recording from the beginning; press again to save to `last.luma` |
| F7 | Toggle persistent playback |
| F8 | Stop recording or disable playback |
| F9 | Reload `last.luma` |

All keybinds can be changed in Geode's mod settings.

## ImGui panel

The in-game panel provides recording, playback, stop, quick-slot, and named macro controls. The last saved `last.luma` is loaded automatically when the mod starts.

Playback follows GucciBot's persistent Play-mode principle: the mode remains enabled after the final event. It waits for the next attempt/reset, then replays the macro from frame zero. It stays armed until you turn it off with F7, F8 or the panel's Disable playback button.

Starting a recording or enabling playback resets the current attempt first, so recorded event frames and playback start from the beginning of the level.

## Separate macro files

Open the panel with F10. In **Saved Macros**, enter a name and choose **Save as new macro** to create an independent file. Select any entry in the list and press **Load selected** to use that macro. Existing names require overwrite confirmation. Use **Refresh list** after manually copying files into the folder.

Each macro is stored separately in:

```text
%LOCALAPPDATA%/GeometryDash/geode/mods/lusterok.lumamacro/macros/
```

For example:

```text
last.luma
practice.luma
wave.luma
ship.luma
```

F6/F8 and F9 continue to use the quick slot `last.luma`; named macros do not overwrite it unless you explicitly save them with the name `last`.

## Macro format

The `.luma` format is plain text:

```text
LUMA 1
TICKRATE 240
EVENTS 3
12 P1 DOWN 1
15 P1 UP 1
48 P1 DOWN 1
```

Event rows are `frame player action button`. Player is `P1` or `P2`; action is `DOWN` or `UP`.

## Build

GitHub Actions builds the Windows Geode package for GD 2.2081. Open **Actions → Build Luma Macro** and download the `LumaMacro-Windows` artifact after a successful run.

The workflow only runs for code, build configuration, mod metadata or workflow changes. README and documentation-only commits do not trigger a build.

Local build requires Geode SDK 5.10.1 and the Windows C++ toolchain:

```powershell
geode sdk install
geode sdk install-binaries
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --config RelWithDebInfo
```

## Status

Experimental prototype. The ImGui panel, named macro storage and persistent retry playback are implemented, but the mod still needs in-game testing for frame accuracy, dual mode, checkpoints and edge cases.
