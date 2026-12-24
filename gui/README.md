# Music Transfer GUI (Qt6 / QML — Apple HIG Theme)

A C++20 + Qt6 Quick (QML) desktop app styled after macOS / Apple Music that **embeds `imusic_core` directly as a static library** — no separate CLI binary needed at runtime.

## Build

You can build `gui/` standalone (it automatically builds `imusic_core` from the parent directory):

```bash
cd gui
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Run

```bash
./gui/build/imusic-gui
```

## Features
- **Embedded `imusic_core` library:** Calls `libimobiledevice`, `house_arrest`, `AFC`, and `TagLib` directly on a background thread with real byte-level progress and clean cancellation.
- **Apple HIG Dark Theme:** macOS-inspired dark vibrancy surfaces (`#1C1C1E` / `#252527` / `#2C2C2E`), Apple Music red-pink accent (`#FA243C`), hairline separators, segmented control, rounded inset cards, and bottom sync dock.
- **Drag-and-drop queue** for audio files and folders (`MP3`, `M4A`, `FLAC`, `WAV`, `AAC`, `OGG`, `OPUS`, `AIFF`).
- **On My iPhone browser** with double-click folder navigation and sheet-style delete confirmation.
