#include "music_sync.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <unordered_set>

namespace imusic {

namespace {

std::string normalize_remote_dir(std::string dir, PushMode mode) {
    if (dir.empty()) {
        return (mode == PushMode::Itunes) ? "/iTunes_Control/Music" : "/Documents/Music";
    }
    if (dir.front() != '/') {
        dir = "/" + dir;
    }
    while (dir.size() > 1 && dir.back() == '/') {
        dir.pop_back();
    }
    return dir;
}

std::string parent_dir(const std::string& remote_path) {
    auto pos = remote_path.rfind('/');
    if (pos == std::string::npos || pos == 0) {
        return "/";
    }
    return remote_path.substr(0, pos);
}

std::string generate_itunes_code(std::mt19937& rng, std::unordered_set<std::string>& used) {
    static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    std::uniform_int_distribution<size_t> dist(0, 25);

    std::string code(4, 'A');
    for (int attempt = 0; attempt < 10000; ++attempt) {
        for (int i = 0; i < 4; ++i) {
            code[i] = kAlphabet[dist(rng)];
        }
        if (used.insert(code).second) {
            return code;
        }
    }
    return code;
}

void print_progress_bar(uint64_t sent, uint64_t total) {
    if (total == 0) return;
    double ratio = std::clamp(static_cast<double>(sent) / static_cast<double>(total), 0.0, 1.0);
    constexpr int kWidth = 24;
    int filled = static_cast<int>(ratio * kWidth);

    std::cout << "\r    [";
    for (int i = 0; i < kWidth; ++i) {
        std::cout << (i < filled ? '#' : '-');
    }
    std::cout << "] " << std::setw(3) << static_cast<int>(ratio * 100.0) << "% ("
              << format_bytes(sent) << "/" << format_bytes(total) << ")" << std::flush;
}

} // namespace

std::vector<PushPlanItem> build_push_plan(const std::vector<AudioTrack>& tracks,
                                          const PushOptions& options) {
    std::vector<PushPlanItem> plan;
    plan.reserve(tracks.size());

    const std::string base = normalize_remote_dir(options.remote_dest, options.mode);

    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> folder_dist(0, 49);
    std::unordered_set<std::string> used_codes;

    for (const auto& track : tracks) {
        PushPlanItem item;
        item.track = track;

        if (options.mode == PushMode::Itunes) {
            std::ostringstream oss;
            oss << "/iTunes_Control/Music/F" << std::setw(2) << std::setfill('0') << folder_dist(rng)
                << "/" << generate_itunes_code(rng, used_codes) << track.local_path.extension().string();
            item.remote_path = oss.str();
        } else {
            std::string rel;
            if (options.organize) {
                rel = format_organized_path(track);
            } else {
                rel = sanitize_filename(track.local_path.stem().string()) +
                      track.local_path.extension().string();
            }
            item.remote_path = (base == "/" ? "/" : base + "/") + rel;
        }

        plan.push_back(std::move(item));
    }

    return plan;
}

std::string auto_detect_music_app(const IosDevice& device, std::string& error_out) {
    auto apps = device.list_file_sharing_apps(error_out);
    if (!error_out.empty()) {
        return {};
    }

    for (const auto& app : apps) {
        if (app.known_music_player) {
            return app.bundle_id;
        }
    }

    error_out = "No known local music player app with File Sharing was found on your iPhone.\n"
                "Install a free player like VLC (org.videolan.vlc-ios) or foobar2000 (com.foobar2000.mobile),\n"
                "or pass --app <bundle-id> explicitly (run `imusic apps` to see all supported apps).";
    return {};
}

PushSummary execute_push_plan(const AfcSession& afc,
                              const std::vector<PushPlanItem>& plan,
                              const PushOptions& options) {
    PushSummary summary;
    summary.total = plan.size();

    for (size_t i = 0; i < plan.size(); ++i) {
        const auto& item = plan[i];
        const std::string label = "[" + std::to_string(i + 1) + "/" + std::to_string(plan.size()) + "] ";

        if (!options.overwrite) {
            RemoteFileInfo existing;
            if (afc.get_file_info(item.remote_path, existing) && !existing.is_directory &&
                existing.size == item.track.file_size) {
                std::cout << label << "SKIP  " << item.remote_path
                          << " (" << format_bytes(item.track.file_size) << ", already exists)\n";
                ++summary.skipped;
                continue;
            }
        }

        std::string err;
        const std::string dir = parent_dir(item.remote_path);
        if (!afc.mkdir_p(dir, err)) {
            std::cerr << label << "FAIL  " << item.remote_path << " — " << err << "\n";
            ++summary.failed;
            continue;
        }

        std::cout << label << "PUSH  " << item.track.local_path.filename().string()
                  << " -> " << item.remote_path << "\n";

        bool ok = afc.upload_file(item.track.local_path, item.remote_path, err,
                                  [](uint64_t sent, uint64_t total) {
                                      print_progress_bar(sent, total);
                                  });
        std::cout << "\n";

        if (!ok) {
            std::cerr << "    ERROR: " << err << "\n";
            ++summary.failed;
            continue;
        }

        ++summary.uploaded;
        summary.bytes_uploaded += item.track.file_size;
    }

    return summary;
}

} // namespace imusic
