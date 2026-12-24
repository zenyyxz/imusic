#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <libimobiledevice/afc.h>
#include <libimobiledevice/house_arrest.h>
#include <libimobiledevice/libimobiledevice.h>
#include <libimobiledevice/lockdown.h>

namespace imusic {

struct DeviceInfo {
    std::string udid;
    std::string name;
    std::string product_type;
    std::string ios_version;
};

struct AppInfo {
    std::string bundle_id;
    std::string name;
    std::string version;
    bool file_sharing_enabled = false;
    bool known_music_player = false;
};

struct RemoteFileInfo {
    std::string path;
    bool is_directory = false;
    uint64_t size = 0;
};

// Returns UDIDs of all USB-connected iOS devices.
std::vector<std::string> list_connected_udids(std::string& error_out);

// Checks if a bundle ID is a well-known local music player app for iOS.
bool is_known_music_app(const std::string& bundle_id);

// RAII wrapper for an AFC session (either root media AFC or house_arrest app Documents AFC).
class AfcSession {
public:
    AfcSession() = default;
    AfcSession(afc_client_t afc, house_arrest_client_t ha = nullptr);
    ~AfcSession();

    AfcSession(const AfcSession&) = delete;
    AfcSession& operator=(const AfcSession&) = delete;
    AfcSession(AfcSession&& other) noexcept;
    AfcSession& operator=(AfcSession&& other) noexcept;

    bool valid() const { return afc_ != nullptr; }

    bool get_file_info(const std::string& remote_path, RemoteFileInfo& out) const;
    bool exists(const std::string& remote_path) const;
    bool mkdir_p(const std::string& remote_dir, std::string& error_out) const;
    bool list_dir(const std::string& remote_dir, std::vector<std::string>& entries, std::string& error_out) const;
    bool remove_recursive(const std::string& remote_path, std::string& error_out) const;

    using ProgressFn = std::function<void(uint64_t sent, uint64_t total)>;
    bool upload_file(const std::filesystem::path& local_path,
                     const std::string& remote_path,
                     std::string& error_out,
                     const ProgressFn& progress = nullptr) const;

private:
    afc_client_t afc_ = nullptr;
    house_arrest_client_t ha_ = nullptr; // Must be freed AFTER afc_
};

// RAII wrapper around an iOS device connection.
class IosDevice {
public:
    ~IosDevice();

    IosDevice(const IosDevice&) = delete;
    IosDevice& operator=(const IosDevice&) = delete;
    IosDevice(IosDevice&& other) noexcept;
    IosDevice& operator=(IosDevice&& other) noexcept;

    // Connects to the specified UDID (or the first connected device if empty).
    static std::unique_ptr<IosDevice> connect(const std::string& udid, std::string& error_out);

    const std::string& udid() const { return udid_; }

    DeviceInfo query_info() const;
    std::vector<AppInfo> list_file_sharing_apps(std::string& error_out) const;

    // Opens the standard media AFC service (/iTunes_Control, /DCIM, etc.).
    std::unique_ptr<AfcSession> open_media_afc(std::string& error_out) const;

    // Opens an app's Documents/ folder via com.apple.mobile.house_arrest (VendDocuments).
    std::unique_ptr<AfcSession> open_app_documents_afc(const std::string& bundle_id, std::string& error_out) const;

    // Sends a Darwin notification via com.apple.mobile.notification_proxy.
    bool post_notification(const std::string& name, std::string& error_out) const;

private:
    IosDevice(idevice_t dev, std::string udid);

    idevice_t device_ = nullptr;
    std::string udid_;
};

} // namespace imusic
