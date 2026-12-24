#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace imusic {

struct AudioTrack {
    std::filesystem::path local_path;
    uint64_t file_size = 0;

    std::string title;
    std::string artist;
    std::string album;
    std::string genre;
    uint32_t track_number = 0;
    uint32_t year = 0;
    uint32_t duration_seconds = 0;
    uint32_t bitrate_kbps = 0;

    bool has_tags = false;
};

// Returns true if the path has a supported audio extension.
bool is_audio_file(const std::filesystem::path& path);

// Reads metadata from an audio file using TagLib. Falls back gracefully to filename.
AudioTrack read_audio_metadata(const std::filesystem::path& path);

// Collects supported audio files from a list of files/directories.
std::vector<AudioTrack> collect_audio_tracks(
    const std::vector<std::filesystem::path>& inputs,
    bool recursive,
    std::vector<std::string>& warnings);

// Replaces characters that are unsafe on iOS/POSIX/FAT filesystems.
std::string sanitize_filename(const std::string& name);

// Builds a clean relative path: "Artist/Album/01 - Title.ext"
std::string format_organized_path(const AudioTrack& track);

// Human-readable byte size (e.g. "4.2 MiB").
std::string format_bytes(uint64_t bytes);

} // namespace imusic
