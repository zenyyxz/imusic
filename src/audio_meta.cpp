#include "audio_meta.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <unordered_set>

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>

namespace imusic {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

const std::unordered_set<std::string>& supported_extensions() {
    static const std::unordered_set<std::string> exts = {
        ".mp3", ".m4a", ".aac", ".flac", ".wav",
        ".aif", ".aiff", ".alac", ".ogg", ".opus",
        ".wma", ".m4b", ".m4p", ".caf"
    };
    return exts;
}

} // namespace

bool is_audio_file(const std::filesystem::path& path) {
    if (!path.has_extension()) {
        return false;
    }
    std::string ext = to_lower(path.extension().string());
    return supported_extensions().count(ext) > 0;
}

AudioTrack read_audio_metadata(const std::filesystem::path& path) {
    AudioTrack track;
    track.local_path = path;

    std::error_code ec;
    if (std::filesystem::exists(path, ec) && std::filesystem::is_regular_file(path, ec)) {
        track.file_size = std::filesystem::file_size(path, ec);
    }

    // Default title is the file stem.
    track.title = path.stem().string();
    track.artist = "Unknown Artist";
    track.album = "Unknown Album";

    TagLib::FileRef file_ref(path.c_str());
    if (!file_ref.isNull()) {
        if (auto* tag = file_ref.tag()) {
            std::string t = trim(tag->title().to8Bit(true));
            std::string ar = trim(tag->artist().to8Bit(true));
            std::string al = trim(tag->album().to8Bit(true));
            std::string g = trim(tag->genre().to8Bit(true));

            if (!t.empty()) {
                track.title = t;
                track.has_tags = true;
            }
            if (!ar.empty()) {
                track.artist = ar;
                track.has_tags = true;
            }
            if (!al.empty()) {
                track.album = al;
                track.has_tags = true;
            }
            if (!g.empty()) {
                track.genre = g;
            }
            track.track_number = tag->track();
            track.year = tag->year();
        }
        if (auto* props = file_ref.audioProperties()) {
            track.duration_seconds = static_cast<uint32_t>(props->lengthInSeconds());
            track.bitrate_kbps = static_cast<uint32_t>(props->bitrate());
        }
    }

    return track;
}

std::vector<AudioTrack> collect_audio_tracks(
    const std::vector<std::filesystem::path>& inputs,
    bool recursive,
    std::vector<std::string>& warnings) {

    std::vector<AudioTrack> tracks;
    std::unordered_set<std::string> seen_paths;

    auto add_file = [&](const std::filesystem::path& p) {
        std::error_code ec;
        auto canon = std::filesystem::weakly_canonical(p, ec);
        std::string key = ec ? p.string() : canon.string();
        if (!seen_paths.insert(key).second) {
            return;
        }
        if (is_audio_file(p)) {
            tracks.push_back(read_audio_metadata(p));
        }
    };

    for (const auto& input : inputs) {
        std::error_code ec;
        if (!std::filesystem::exists(input, ec)) {
            warnings.push_back("Path does not exist: " + input.string());
            continue;
        }
        if (std::filesystem::is_regular_file(input, ec)) {
            if (!is_audio_file(input)) {
                warnings.push_back("Skipping unsupported file: " + input.string());
            } else {
                add_file(input);
            }
        } else if (std::filesystem::is_directory(input, ec)) {
            if (recursive) {
                for (const auto& entry : std::filesystem::recursive_directory_iterator(
                         input, std::filesystem::directory_options::skip_permission_denied, ec)) {
                    if (entry.is_regular_file(ec)) {
                        add_file(entry.path());
                    }
                }
            } else {
                for (const auto& entry : std::filesystem::directory_iterator(
                         input, std::filesystem::directory_options::skip_permission_denied, ec)) {
                    if (entry.is_regular_file(ec)) {
                        add_file(entry.path());
                    }
                }
            }
        } else {
            warnings.push_back("Skipping non-regular path: " + input.string());
        }
    }

    std::sort(tracks.begin(), tracks.end(), [](const AudioTrack& a, const AudioTrack& b) {
        return a.local_path.string() < b.local_path.string();
    });

    return tracks;
}

std::string sanitize_filename(const std::string& name) {
    std::string out;
    out.reserve(name.size());

    for (char c : name) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            out.push_back('_');
        } else {
            out.push_back(c);
        }
    }

    out = trim(out);
    // Avoid trailing dots or spaces
    while (!out.empty() && (out.back() == '.' || out.back() == ' ')) {
        out.pop_back();
    }
    if (out.empty()) {
        return "Untitled";
    }
    return out;
}

std::string format_organized_path(const AudioTrack& track) {
    std::string artist = sanitize_filename(track.artist.empty() ? "Unknown Artist" : track.artist);
    std::string album = sanitize_filename(track.album.empty() ? "Unknown Album" : track.album);
    std::string title = sanitize_filename(track.title.empty() ? track.local_path.stem().string() : track.title);
    std::string ext = track.local_path.extension().string();

    std::ostringstream filename;
    if (track.track_number > 0) {
        filename << std::setw(2) << std::setfill('0') << track.track_number << " - ";
    }
    filename << title << ext;

    return artist + "/" + album + "/" + filename.str();
}

std::string format_bytes(uint64_t bytes) {
    static const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    size_t unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    std::ostringstream oss;
    if (unit == 0) {
        oss << bytes << " B";
    } else {
        oss << std::fixed << std::setprecision(1) << value << " " << units[unit];
    }
    return oss.str();
}

} // namespace imusic
