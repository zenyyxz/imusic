#include "audio_meta.hpp"
#include "device.hpp"
#include "music_sync.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

void print_usage() {
    std::cout <<
        "imusic — Push local music from Linux to an iPhone over USB (C++20)\n"
        "\n"
        "USAGE:\n"
        "  imusic devices                               List connected iOS devices\n"
        "  imusic apps [--udid <id>]                    List File-Sharing apps on the iPhone\n"
        "  imusic push <file-or-dir>... [options]       Push audio files to the iPhone\n"
        "  imusic ls [options]                          List files on the iPhone\n"
        "  imusic rm <remote-path> [options]            Delete a file or directory on the iPhone\n"
        "  imusic help                                  Show this help message\n"
        "\n"
        "PUSH OPTIONS:\n"
        "  --mode <app|itunes>    Transfer backend (default: app)\n"
        "                           app    : Push via house_arrest into a File-Sharing music app's\n"
        "                                    Documents folder (works on all modern iOS versions).\n"
        "                           itunes : Push raw files into /iTunes_Control/Music/F00..F49/.\n"
        "                                    (Note: modern iOS Apple Music does not auto-index raw\n"
        "                                    files without AirTrafficHost/MediaLibrary.sqlitedb sync.)\n"
        "  --app <bundle-id>      Target app bundle ID (auto-detects VLC/foobar2000/etc. if omitted)\n"
        "  --dest <remote-dir>    Destination directory (default: /Documents/Music for app mode)\n"
        "  --organize             Organize as Artist/Album/01 - Title.ext using audio tags\n"
        "  --flat                 Keep files directly in destination folder (default)\n"
        "  --no-recursive         Do not recurse into subdirectories\n"
        "  --overwrite            Re-upload even if a file with the same size already exists\n"
        "  --dry-run              Preview files and destination paths without uploading\n"
        "  --udid <id>            Target a specific device UDID\n"
        "  -v, --verbose          Show extra metadata details\n"
        "\n"
        "EXAMPLES:\n"
        "  imusic devices\n"
        "  imusic apps\n"
        "  imusic push ~/Music/song.mp3 --dry-run\n"
        "  imusic push ~/Music/Album --organize\n"
        "  imusic push ~/Music/ --app org.videolan.vlc-ios --dest /Documents/Music\n"
        "  imusic push ~/Music/song.mp3 --mode itunes\n"
        "  imusic ls --dest /Documents/Music\n"
        "  imusic rm /Documents/Music/song.mp3\n";
}

bool parse_mode(const std::string& val, imusic::PushMode& out) {
    if (val == "app" || val == "app-share" || val == "docs") {
        out = imusic::PushMode::AppShare;
        return true;
    }
    if (val == "itunes" || val == "music") {
        out = imusic::PushMode::Itunes;
        return true;
    }
    return false;
}

std::string require_arg_value(int& i, int argc, char* argv[], const std::string& flag) {
    if (i + 1 >= argc) {
        std::cerr << "Error: Missing value for " << flag << "\n";
        std::exit(2);
    }
    return argv[++i];
}

int cmd_devices() {
    std::string err;
    auto udids = imusic::list_connected_udids(err);
    if (!err.empty()) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    if (udids.empty()) {
        std::cout << "No iOS devices connected over USB.\n";
        std::cout << "Make sure your iPhone is plugged in, unlocked, and 'usbmuxd' is running.\n";
        return 0;
    }

    for (const auto& udid : udids) {
        std::string conn_err;
        auto dev = imusic::IosDevice::connect(udid, conn_err);
        if (!dev) {
            std::cout << udid << "  (unable to connect: " << conn_err << ")\n";
            continue;
        }
        auto info = dev->query_info();
        std::cout << udid;
        if (!info.name.empty()) {
            std::cout << "  " << info.name;
        }
        if (!info.product_type.empty()) {
            std::cout << "  [" << info.product_type << "]";
        }
        if (!info.ios_version.empty()) {
            std::cout << "  iOS " << info.ios_version;
        }
        std::cout << "\n";
    }
    return 0;
}

int cmd_apps(int argc, char* argv[]) {
    std::string udid;
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--udid") {
            udid = require_arg_value(i, argc, argv, arg);
        } else {
            std::cerr << "Error: Unknown option for 'apps': " << arg << "\n";
            return 2;
        }
    }

    std::string err;
    auto dev = imusic::IosDevice::connect(udid, err);
    if (!dev) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    auto apps = dev->list_file_sharing_apps(err);
    if (!err.empty()) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    if (apps.empty()) {
        std::cout << "No apps with USB File Sharing enabled were found on this iPhone.\n";
        std::cout << "Install a local player like VLC or foobar2000 from the App Store.\n";
        return 0;
    }

    std::cout << "Apps with USB File Sharing enabled (* = known music player):\n\n";
    for (const auto& app : apps) {
        std::cout << (app.known_music_player ? " * " : "   ")
                  << std::left << std::setw(28) << app.bundle_id
                  << "  " << app.name;
        if (!app.version.empty()) {
            std::cout << " (" << app.version << ")";
        }
        std::cout << "\n";
    }
    return 0;
}

std::unique_ptr<imusic::AfcSession> open_target_afc(const imusic::IosDevice& dev,
                                                    imusic::PushMode mode,
                                                    std::string& app_bundle_id,
                                                    std::string& err) {
    if (mode == imusic::PushMode::Itunes) {
        return dev.open_media_afc(err);
    }
    if (app_bundle_id.empty()) {
        app_bundle_id = imusic::auto_detect_music_app(dev, err);
        if (app_bundle_id.empty()) {
            return nullptr;
        }
        std::cout << "Auto-detected music app: " << app_bundle_id << "\n";
    }
    return dev.open_app_documents_afc(app_bundle_id, err);
}

int cmd_push(int argc, char* argv[]) {
    imusic::PushOptions opts;
    std::vector<std::filesystem::path> inputs;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode") {
            std::string val = require_arg_value(i, argc, argv, arg);
            if (!parse_mode(val, opts.mode)) {
                std::cerr << "Error: Invalid --mode '" << val << "' (expected 'app' or 'itunes')\n";
                return 2;
            }
        } else if (arg == "--app") {
            opts.app_bundle_id = require_arg_value(i, argc, argv, arg);
        } else if (arg == "--dest") {
            opts.remote_dest = require_arg_value(i, argc, argv, arg);
        } else if (arg == "--udid") {
            opts.udid = require_arg_value(i, argc, argv, arg);
        } else if (arg == "--organize") {
            opts.organize = true;
        } else if (arg == "--flat") {
            opts.organize = false;
        } else if (arg == "--no-recursive") {
            opts.recursive = false;
        } else if (arg == "--recursive" || arg == "-r") {
            opts.recursive = true;
        } else if (arg == "--overwrite") {
            opts.overwrite = true;
        } else if (arg == "--dry-run") {
            opts.dry_run = true;
        } else if (arg == "--verbose" || arg == "-v") {
            opts.verbose = true;
        } else if (arg.rfind("--", 0) == 0) {
            std::cerr << "Error: Unknown option: " << arg << "\n";
            return 2;
        } else {
            inputs.emplace_back(arg);
        }
    }

    if (inputs.empty()) {
        std::cerr << "Error: Specify at least one audio file or directory to push.\n";
        return 2;
    }

    std::vector<std::string> warnings;
    auto tracks = imusic::collect_audio_tracks(inputs, opts.recursive, warnings);
    for (const auto& w : warnings) {
        std::cerr << "Warning: " << w << "\n";
    }

    if (tracks.empty()) {
        std::cerr << "No supported audio files found.\n";
        return 1;
    }

    uint64_t total_bytes = 0;
    for (const auto& t : tracks) {
        total_bytes += t.file_size;
    }

    auto plan = imusic::build_push_plan(tracks, opts);

    std::cout << "Found " << tracks.size() << " audio file(s) ("
              << imusic::format_bytes(total_bytes) << ").\n";

    if (opts.mode == imusic::PushMode::Itunes) {
        std::cout << "Note: --mode itunes writes raw files to /iTunes_Control/Music/Fxx/.\n"
                     "      On iOS 5+, Apple's built-in Music app does not auto-index raw files\n"
                     "      without syncing MediaLibrary.sqlitedb via Apple's AirTrafficHost protocol.\n"
                     "      For reliable local playback on modern iOS, use default --mode app.\n";
    }

    if (opts.dry_run) {
        std::cout << "\n[DRY RUN] Planned transfers:\n";
        for (const auto& item : plan) {
            std::cout << "  " << item.track.local_path.string()
                      << " -> " << item.remote_path
                      << " (" << imusic::format_bytes(item.track.file_size) << ")\n";
            if (opts.verbose) {
                std::cout << "      Title: " << item.track.title
                          << " | Artist: " << item.track.artist
                          << " | Album: " << item.track.album;
                if (item.track.duration_seconds > 0) {
                    std::cout << " | " << (item.track.duration_seconds / 60) << ":"
                              << std::setw(2) << std::setfill('0')
                              << (item.track.duration_seconds % 60) << std::setfill(' ');
                }
                std::cout << "\n";
            }
        }
        return 0;
    }

    std::string err;
    auto dev = imusic::IosDevice::connect(opts.udid, err);
    if (!dev) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    auto afc = open_target_afc(*dev, opts.mode, opts.app_bundle_id, err);
    if (!afc) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    if (opts.mode == imusic::PushMode::Itunes) {
        std::string np_err;
        dev->post_notification("com.apple.itunes-client.syncWillStart", np_err);
    }

    auto summary = imusic::execute_push_plan(*afc, plan, opts);

    if (opts.mode == imusic::PushMode::Itunes) {
        std::string np_err;
        dev->post_notification("com.apple.itunes-client.syncDidFinish", np_err);
    }

    std::cout << "\nDone: " << summary.uploaded << " uploaded ("
              << imusic::format_bytes(summary.bytes_uploaded) << "), "
              << summary.skipped << " skipped, "
              << summary.failed << " failed.\n";

    return summary.failed == 0 ? 0 : 1;
}

int cmd_ls(int argc, char* argv[]) {
    imusic::PushMode mode = imusic::PushMode::AppShare;
    std::string udid;
    std::string app_bundle_id;
    std::string remote_dir;
    bool dest_set = false;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode") {
            std::string val = require_arg_value(i, argc, argv, arg);
            if (!parse_mode(val, mode)) {
                std::cerr << "Error: Invalid --mode '" << val << "'\n";
                return 2;
            }
        } else if (arg == "--app") {
            app_bundle_id = require_arg_value(i, argc, argv, arg);
        } else if (arg == "--dest") {
            remote_dir = require_arg_value(i, argc, argv, arg);
            dest_set = true;
        } else if (arg == "--udid") {
            udid = require_arg_value(i, argc, argv, arg);
        } else {
            std::cerr << "Error: Unknown option for 'ls': " << arg << "\n";
            return 2;
        }
    }

    if (!dest_set) {
        remote_dir = (mode == imusic::PushMode::Itunes) ? "/iTunes_Control/Music" : "/Documents";
    }

    std::string err;
    auto dev = imusic::IosDevice::connect(udid, err);
    if (!dev) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    auto afc = open_target_afc(*dev, mode, app_bundle_id, err);
    if (!afc) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    std::vector<std::string> entries;
    if (!afc->list_dir(remote_dir, entries, err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    if (entries.empty()) {
        std::cout << "(empty)\n";
        return 0;
    }

    for (const auto& name : entries) {
        std::string full = (remote_dir == "/" ? "/" : remote_dir + "/") + name;
        imusic::RemoteFileInfo info;
        if (afc->get_file_info(full, info)) {
            if (info.is_directory) {
                std::cout << "  [DIR]       " << name << "/\n";
            } else {
                std::cout << "  " << std::right << std::setw(10) << imusic::format_bytes(info.size)
                          << "  " << name << "\n";
            }
        } else {
            std::cout << "              " << name << "\n";
        }
    }
    return 0;
}

int cmd_rm(int argc, char* argv[]) {
    imusic::PushMode mode = imusic::PushMode::AppShare;
    std::string udid;
    std::string app_bundle_id;
    std::string remote_path;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode") {
            std::string val = require_arg_value(i, argc, argv, arg);
            if (!parse_mode(val, mode)) {
                std::cerr << "Error: Invalid --mode '" << val << "'\n";
                return 2;
            }
        } else if (arg == "--app") {
            app_bundle_id = require_arg_value(i, argc, argv, arg);
        } else if (arg == "--udid") {
            udid = require_arg_value(i, argc, argv, arg);
        } else if (arg.rfind("--", 0) == 0) {
            std::cerr << "Error: Unknown option for 'rm': " << arg << "\n";
            return 2;
        } else if (remote_path.empty()) {
            remote_path = arg;
        } else {
            std::cerr << "Error: Unexpected argument: " << arg << "\n";
            return 2;
        }
    }

    if (remote_path.empty()) {
        std::cerr << "Error: Specify the remote path to delete.\n";
        return 2;
    }

    std::string err;
    auto dev = imusic::IosDevice::connect(udid, err);
    if (!dev) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    auto afc = open_target_afc(*dev, mode, app_bundle_id, err);
    if (!afc) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    if (!afc->remove_recursive(remote_path, err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    std::cout << "Removed: " << remote_path << "\n";
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 0;
    }

    std::string cmd = argv[1];
    if (cmd == "help" || cmd == "--help" || cmd == "-h") {
        print_usage();
        return 0;
    }
    if (cmd == "devices") {
        return cmd_devices();
    }
    if (cmd == "apps") {
        return cmd_apps(argc, argv);
    }
    if (cmd == "push") {
        return cmd_push(argc, argv);
    }
    if (cmd == "ls") {
        return cmd_ls(argc, argv);
    }
    if (cmd == "rm") {
        return cmd_rm(argc, argv);
    }

    std::cerr << "Error: Unknown command '" << cmd << "'. Run `imusic help` for usage.\n";
    return 2;
}
