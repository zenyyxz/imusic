# imusic

A fast C++20 CLI tool for pushing local music files (`.mp3`, `.m4a`, `.flac`, `.wav`, `.aac`, `.ogg`, `.opus`, etc.) from Linux to an iPhone over USB — no Windows or iTunes required.

## How it works on modern iOS

Apple's built-in **Music** app on iOS 5+ no longer discovers MP3 files dropped directly into `/iTunes_Control/Music/Fxx/` over USB; it requires Apple's proprietary AirTrafficHost / `MediaLibrary.sqlitedb` sync protocol.

`imusic` supports two modes:

1. **`--mode app` (default, recommended):** Uses `libimobiledevice`'s `house_arrest` (`VendDocuments`) + `AFC` services to push your music directly into any local music player app with USB File Sharing enabled (auto-detecting VLC, foobar2000, Flacbox, Evermusic, Doppi, etc., or any app via `--app <bundle-id>`). Works reliably on all modern iOS versions.
2. **`--mode itunes`:** Uses standard media `AFC` to push files directly into `/iTunes_Control/Music/F00..F49/<4CHAR>.ext` and sends `syncWillStart`/`syncDidFinish` notifications.

## Dependencies

- C++20 compiler (`g++` or `clang++`)
- `cmake` (>= 3.16), `pkg-config`
- `libimobiledevice-1.0`
- `libplist-2.0`
- `taglib`
- `usbmuxd` (running on Linux when connecting an iPhone over USB)

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Optional install:
```bash
sudo cmake --install build
```

## Usage

```bash
# 1. Plug in your iPhone, unlock it, and tap "Trust"
./build/imusic devices

# 2. Check which File-Sharing apps are installed on your iPhone
./build/imusic apps

# 3. Preview a push without touching the iPhone
./build/imusic push ~/Music/MyAlbum --organize --dry-run -v

# 4. Push music to your auto-detected player app (e.g. VLC / foobar2000)
./build/imusic push ~/Music/MyAlbum --organize

# 5. Or specify an app and destination folder explicitly
./build/imusic push ~/Music/song.mp3 --app org.videolan.vlc-ios --dest /Documents/Music

# 6. List or remove files on the iPhone
./build/imusic ls --dest /Documents/Music
./build/imusic rm /Documents/Music/song.mp3

# 7. Raw iTunes_Control/Music folder push (see caveat above)
./build/imusic push ~/Music/song.mp3 --mode itunes
```

## License

MIT
