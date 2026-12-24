#pragma once

#include "audio_meta.hpp"
#include "device.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace imusic {

enum class PushMode {
    AppShare, // house_arrest VendDocuments into a File-Sharing app (recommended, works on all iOS versions)
    Itunes    // Direct AFC push into /iTunes_Control/Music/F00..F49/<4CHAR>.ext
};

struct PushOptions {
    PushMode mode = PushMode::AppShare;
    std::string udid;
    std::string app_bundle_id;
    std::string remote_dest = "/Documents/Music";
    bool organize = false;
    bool recursive = true;
    bool dry_run = false;
    bool overwrite = false;
    bool verbose = false;
};

struct PushPlanItem {
    AudioTrack track;
    std::string remote_path;
};

struct PushSummary {
    size_t total = 0;
    size_t uploaded = 0;
    size_t skipped = 0;
    size_t failed = 0;
    uint64_t bytes_uploaded = 0;
};

// Computes source -> remote path mapping without touching the device.
std::vector<PushPlanItem> build_push_plan(const std::vector<AudioTrack>& tracks,
                                          const PushOptions& options);

// Picks the best File-Sharing music player app on the connected device.
std::string auto_detect_music_app(const IosDevice& device, std::string& error_out);

// Executes a push plan against an open AFC session.
PushSummary execute_push_plan(const AfcSession& afc,
                              const std::vector<PushPlanItem>& plan,
                              const PushOptions& options);

} // namespace imusic
