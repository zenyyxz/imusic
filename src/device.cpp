#include "device.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <unordered_set>

#include <libimobiledevice/installation_proxy.h>
#include <libimobiledevice/notification_proxy.h>
#include <plist/plist.h>

namespace imusic {

namespace {

std::string plist_get_string(plist_t dict, const char* key) {
    if (!dict || plist_get_node_type(dict) != PLIST_DICT) {
        return {};
    }
    plist_t node = plist_dict_get_item(dict, key);
    if (!node || plist_get_node_type(node) != PLIST_STRING) {
        return {};
    }
    char* val = nullptr;
    plist_get_string_val(node, &val);
    std::string result = val ? val : "";
    std::free(val);
    return result;
}

bool plist_get_bool(plist_t dict, const char* key) {
    if (!dict || plist_get_node_type(dict) != PLIST_DICT) {
        return false;
    }
    plist_t node = plist_dict_get_item(dict, key);
    if (!node || plist_get_node_type(node) != PLIST_BOOLEAN) {
        return false;
    }
    uint8_t val = 0;
    plist_get_bool_val(node, &val);
    return val != 0;
}

std::string afc_error_to_string(afc_error_t err) {
    switch (err) {
        case AFC_E_SUCCESS: return "Success";
        case AFC_E_OP_HEADER_INVALID: return "Invalid AFC header";
        case AFC_E_NO_RESOURCES: return "No resources";
        case AFC_E_READ_ERROR: return "Read error";
        case AFC_E_WRITE_ERROR: return "Write error";
        case AFC_E_UNKNOWN_PACKET_TYPE: return "Unknown packet type";
        case AFC_E_INVALID_ARG: return "Invalid argument";
        case AFC_E_OBJECT_NOT_FOUND: return "Object not found";
        case AFC_E_OBJECT_IS_DIR: return "Object is a directory";
        case AFC_E_PERM_DENIED: return "Permission denied";
        case AFC_E_SERVICE_NOT_CONNECTED: return "AFC service not connected";
        case AFC_E_OP_TIMEOUT: return "Operation timed out";
        case AFC_E_TOO_MUCH_DATA: return "Too much data";
        case AFC_E_END_OF_DATA: return "End of data";
        case AFC_E_OP_NOT_SUPPORTED: return "Operation not supported";
        case AFC_E_OBJECT_EXISTS: return "Object already exists";
        case AFC_E_OBJECT_BUSY: return "Object busy";
        case AFC_E_NO_SPACE_LEFT: return "No space left on device";
        case AFC_E_OP_WOULD_BLOCK: return "Operation would block";
        case AFC_E_IO_ERROR: return "I/O error";
        case AFC_E_OP_INTERRUPTED: return "Operation interrupted";
        case AFC_E_OP_IN_PROGRESS: return "Operation in progress";
        case AFC_E_INTERNAL_ERROR: return "Internal AFC error";
        case AFC_E_MUX_ERROR: return "USB mux error";
        case AFC_E_NO_MEM: return "Out of memory";
        case AFC_E_NOT_ENOUGH_DATA: return "Not enough data";
        case AFC_E_DIR_NOT_EMPTY: return "Directory not empty";
        default: return "AFC error " + std::to_string(static_cast<int>(err));
    }
}

std::string lockdown_error_to_string(lockdownd_error_t err) {
    switch (err) {
        case LOCKDOWN_E_SUCCESS: return "Success";
        case LOCKDOWN_E_PAIRING_DIALOG_RESPONSE_PENDING:
            return "Pairing dialog pending on iPhone — unlock your iPhone and tap 'Trust'";
        case LOCKDOWN_E_USER_DENIED_PAIRING:
            return "User denied pairing on iPhone";
        case LOCKDOWN_E_PASSWORD_PROTECTED:
            return "iPhone is passcode-locked — unlock it and try again";
        case LOCKDOWN_E_INVALID_HOST_ID:
            return "Invalid pairing record — try running: idevicepair pair";
        default:
            return "lockdownd error " + std::to_string(static_cast<int>(err));
    }
}

std::string join_remote(const std::string& base, const std::string& name) {
    if (base.empty() || base == "/") {
        return "/" + name;
    }
    if (base.back() == '/') {
        return base + name;
    }
    return base + "/" + name;
}

} // namespace

std::vector<std::string> list_connected_udids(std::string& error_out) {
    std::vector<std::string> result;
    char** devices = nullptr;
    int count = 0;

    idevice_error_t err = idevice_get_device_list(&devices, &count);
    if (err != IDEVICE_E_SUCCESS) {
        if (err == IDEVICE_E_NO_DEVICE) {
            return result;
        }
        error_out = "Unable to communicate with usbmuxd (is the usbmuxd service running? iPhone plugged in & unlocked?)";
        return result;
    }

    for (int i = 0; i < count; ++i) {
        if (devices[i]) {
            result.emplace_back(devices[i]);
        }
    }
    idevice_device_list_free(devices);
    return result;
}

bool is_known_music_app(const std::string& bundle_id) {
    static const std::unordered_set<std::string> known = {
        "org.videolan.vlc-ios",
        "com.foobar2000.mobile",
        "com.everappz.flacbox",
        "com.everappz.evermusic",
        "com.everappz.evermusicpro",
        "co.doppi.Doppi",
        "com.readdle.ReaddleDocsIPad",
        "com.readdle.ReaddleDocs",
        "com.amc.vox",
        "com.coppertino.Vox",
        "com.n7mobile.nplayer",
        "com.newin.nplayer.free",
        "com.newin.nplayer.std",
        "com.newin.nplayer.pro",
        "com.firecore.infuse",
        "com.onkyo.hfplayer",
        "jp.co.onkyo.hfplayer",
        "com.musicplayer.offline"
    };
    return known.count(bundle_id) > 0;
}

// --- AfcSession ---

AfcSession::AfcSession(afc_client_t afc, house_arrest_client_t ha)
    : afc_(afc), ha_(ha) {}

AfcSession::~AfcSession() {
    if (afc_) {
        afc_client_free(afc_);
        afc_ = nullptr;
    }
    if (ha_) {
        house_arrest_client_free(ha_);
        ha_ = nullptr;
    }
}

AfcSession::AfcSession(AfcSession&& other) noexcept
    : afc_(other.afc_), ha_(other.ha_) {
    other.afc_ = nullptr;
    other.ha_ = nullptr;
}

AfcSession& AfcSession::operator=(AfcSession&& other) noexcept {
    if (this != &other) {
        if (afc_) afc_client_free(afc_);
        if (ha_) house_arrest_client_free(ha_);
        afc_ = other.afc_;
        ha_ = other.ha_;
        other.afc_ = nullptr;
        other.ha_ = nullptr;
    }
    return *this;
}

bool AfcSession::get_file_info(const std::string& remote_path, RemoteFileInfo& out) const {
    if (!afc_) return false;
    char** info = nullptr;
    if (afc_get_file_info(afc_, remote_path.c_str(), &info) != AFC_E_SUCCESS || !info) {
        return false;
    }
    out = RemoteFileInfo{};
    out.path = remote_path;
    for (size_t i = 0; info[i] && info[i + 1]; i += 2) {
        if (std::strcmp(info[i], "st_size") == 0) {
            out.size = std::strtoull(info[i + 1], nullptr, 10);
        } else if (std::strcmp(info[i], "st_ifmt") == 0) {
            out.is_directory = (std::strcmp(info[i + 1], "S_IFDIR") == 0);
        }
    }
    afc_dictionary_free(info);
    return true;
}

bool AfcSession::exists(const std::string& remote_path) const {
    RemoteFileInfo info;
    return get_file_info(remote_path, info);
}

bool AfcSession::mkdir_p(const std::string& remote_dir, std::string& error_out) const {
    if (!afc_) {
        error_out = "AFC session is not open";
        return false;
    }
    if (remote_dir.empty() || remote_dir == "/") {
        return true;
    }

    std::string current;
    size_t pos = 0;
    while (pos < remote_dir.size()) {
        size_t slash = remote_dir.find('/', pos);
        std::string part = (slash == std::string::npos)
                               ? remote_dir.substr(pos)
                               : remote_dir.substr(pos, slash - pos);
        if (!part.empty()) {
            current += "/" + part;
            RemoteFileInfo info;
            if (get_file_info(current, info)) {
                if (!info.is_directory) {
                    error_out = "Remote path exists and is not a directory: " + current;
                    return false;
                }
            } else {
                afc_error_t err = afc_make_directory(afc_, current.c_str());
                if (err != AFC_E_SUCCESS && err != AFC_E_OBJECT_EXISTS) {
                    error_out = "Failed to create directory '" + current + "': " + afc_error_to_string(err);
                    return false;
                }
            }
        }
        if (slash == std::string::npos) break;
        pos = slash + 1;
    }
    return true;
}

bool AfcSession::list_dir(const std::string& remote_dir,
                          std::vector<std::string>& entries,
                          std::string& error_out) const {
    if (!afc_) {
        error_out = "AFC session is not open";
        return false;
    }
    char** list = nullptr;
    afc_error_t err = afc_read_directory(afc_, remote_dir.c_str(), &list);
    if (err != AFC_E_SUCCESS) {
        error_out = "Failed to list '" + remote_dir + "': " + afc_error_to_string(err);
        return false;
    }
    entries.clear();
    if (list) {
        for (size_t i = 0; list[i]; ++i) {
            std::string name(list[i]);
            if (name != "." && name != "..") {
                entries.push_back(std::move(name));
            }
        }
        afc_dictionary_free(list);
    }
    std::sort(entries.begin(), entries.end());
    return true;
}

bool AfcSession::remove_recursive(const std::string& remote_path, std::string& error_out) const {
    if (!afc_) {
        error_out = "AFC session is not open";
        return false;
    }
    RemoteFileInfo info;
    if (!get_file_info(remote_path, info)) {
        error_out = "Remote path not found: " + remote_path;
        return false;
    }
    if (!info.is_directory) {
        afc_error_t err = afc_remove_path(afc_, remote_path.c_str());
        if (err != AFC_E_SUCCESS) {
            error_out = "Failed to remove '" + remote_path + "': " + afc_error_to_string(err);
            return false;
        }
        return true;
    }
    afc_error_t err = afc_remove_path_and_contents(afc_, remote_path.c_str());
    if (err != AFC_E_SUCCESS) {
        // Fallback manual recursion for older devices/services
        std::vector<std::string> entries;
        std::string list_err;
        if (!list_dir(remote_path, entries, list_err)) {
            error_out = list_err;
            return false;
        }
        for (const auto& name : entries) {
            if (!remove_recursive(join_remote(remote_path, name), error_out)) {
                return false;
            }
        }
        err = afc_remove_path(afc_, remote_path.c_str());
        if (err != AFC_E_SUCCESS) {
            error_out = "Failed to remove directory '" + remote_path + "': " + afc_error_to_string(err);
            return false;
        }
    }
    return true;
}

bool AfcSession::upload_file(const std::filesystem::path& local_path,
                             const std::string& remote_path,
                             std::string& error_out,
                             const ProgressFn& progress) const {
    if (!afc_) {
        error_out = "AFC session is not open";
        return false;
    }

    std::ifstream in(local_path, std::ios::binary | std::ios::ate);
    if (!in) {
        error_out = "Cannot open local file: " + local_path.string();
        return false;
    }
    const auto end_pos = in.tellg();
    const uint64_t total_size = end_pos > 0 ? static_cast<uint64_t>(end_pos) : 0;
    in.seekg(0, std::ios::beg);

    uint64_t handle = 0;
    afc_error_t err = afc_file_open(afc_, remote_path.c_str(), AFC_FOPEN_WRONLY, &handle);
    if (err != AFC_E_SUCCESS) {
        error_out = "Cannot open remote file '" + remote_path + "': " + afc_error_to_string(err);
        return false;
    }

    constexpr size_t kChunkSize = 256 * 1024;
    std::array<char, kChunkSize> buffer{};
    uint64_t sent = 0;

    while (in) {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = in.gcount();
        if (got <= 0) break;

        uint32_t offset = 0;
        while (offset < static_cast<uint32_t>(got)) {
            uint32_t written = 0;
            err = afc_file_write(afc_, handle, buffer.data() + offset,
                                 static_cast<uint32_t>(got) - offset, &written);
            if (err != AFC_E_SUCCESS || written == 0) {
                afc_file_close(afc_, handle);
                error_out = "Write failed for '" + remote_path + "': " + afc_error_to_string(err);
                return false;
            }
            offset += written;
            sent += written;
        }
        if (progress) {
            progress(sent, total_size);
        }
    }

    afc_file_close(afc_, handle);
    if (progress) {
        progress(sent, total_size);
    }
    return true;
}

// --- IosDevice ---

IosDevice::IosDevice(idevice_t dev, std::string udid)
    : device_(dev), udid_(std::move(udid)) {}

IosDevice::~IosDevice() {
    if (device_) {
        idevice_free(device_);
        device_ = nullptr;
    }
}

IosDevice::IosDevice(IosDevice&& other) noexcept
    : device_(other.device_), udid_(std::move(other.udid_)) {
    other.device_ = nullptr;
}

IosDevice& IosDevice::operator=(IosDevice&& other) noexcept {
    if (this != &other) {
        if (device_) idevice_free(device_);
        device_ = other.device_;
        udid_ = std::move(other.udid_);
        other.device_ = nullptr;
    }
    return *this;
}

std::unique_ptr<IosDevice> IosDevice::connect(const std::string& udid, std::string& error_out) {
    std::string target_udid = udid;
    if (target_udid.empty()) {
        std::string list_err;
        auto udids = list_connected_udids(list_err);
        if (!list_err.empty()) {
            error_out = list_err;
            return nullptr;
        }
        if (udids.empty()) {
            error_out = "No iPhone detected over USB. Plug in your iPhone, unlock it, and tap 'Trust'.";
            return nullptr;
        }
        target_udid = udids.front();
    }

    idevice_t dev = nullptr;
    if (idevice_new(&dev, target_udid.c_str()) != IDEVICE_E_SUCCESS || !dev) {
        error_out = "Failed to open device " + target_udid;
        return nullptr;
    }

    return std::unique_ptr<IosDevice>(new IosDevice(dev, std::move(target_udid)));
}

DeviceInfo IosDevice::query_info() const {
    DeviceInfo info;
    info.udid = udid_;

    lockdownd_client_t lockdown = nullptr;
    if (lockdownd_client_new_with_handshake(device_, &lockdown, "imusic") != LOCKDOWN_E_SUCCESS || !lockdown) {
        return info;
    }

    auto read_key = [&](const char* key) -> std::string {
        plist_t node = nullptr;
        if (lockdownd_get_value(lockdown, nullptr, key, &node) != LOCKDOWN_E_SUCCESS || !node) {
            return {};
        }
        std::string out;
        if (plist_get_node_type(node) == PLIST_STRING) {
            char* val = nullptr;
            plist_get_string_val(node, &val);
            if (val) {
                out = val;
                std::free(val);
            }
        }
        plist_free(node);
        return out;
    };

    info.name = read_key("DeviceName");
    info.product_type = read_key("ProductType");
    info.ios_version = read_key("ProductVersion");

    lockdownd_client_free(lockdown);
    return info;
}

std::vector<AppInfo> IosDevice::list_file_sharing_apps(std::string& error_out) const {
    std::vector<AppInfo> apps;

    instproxy_client_t instproxy = nullptr;
    instproxy_error_t err = instproxy_client_start_service(device_, &instproxy, "imusic");
    if (err != INSTPROXY_E_SUCCESS || !instproxy) {
        error_out = "Failed to start installation_proxy service (is the iPhone unlocked and trusted?)";
        return apps;
    }

    plist_t opts = instproxy_client_options_new();
    instproxy_client_options_add(opts, "ApplicationType", "User", nullptr);

    plist_t result = nullptr;
    err = instproxy_browse(instproxy, opts, &result);
    instproxy_client_options_free(opts);
    instproxy_client_free(instproxy);

    if (err != INSTPROXY_E_SUCCESS || !result || plist_get_node_type(result) != PLIST_ARRAY) {
        if (result) plist_free(result);
        error_out = "Failed to query installed apps from iPhone";
        return apps;
    }

    const uint32_t count = plist_array_get_size(result);
    for (uint32_t i = 0; i < count; ++i) {
        plist_t app = plist_array_get_item(result, i);
        if (!app || plist_get_node_type(app) != PLIST_DICT) continue;

        bool sharing = plist_get_bool(app, "UIFileSharingEnabled");
        if (!sharing) continue;

        AppInfo info;
        info.bundle_id = plist_get_string(app, "CFBundleIdentifier");
        info.name = plist_get_string(app, "CFBundleDisplayName");
        if (info.name.empty()) {
            info.name = plist_get_string(app, "CFBundleName");
        }
        info.version = plist_get_string(app, "CFBundleShortVersionString");
        info.file_sharing_enabled = true;
        info.known_music_player = is_known_music_app(info.bundle_id);
        apps.push_back(std::move(info));
    }

    plist_free(result);

    std::sort(apps.begin(), apps.end(), [](const AppInfo& a, const AppInfo& b) {
        if (a.known_music_player != b.known_music_player) {
            return a.known_music_player > b.known_music_player;
        }
        return a.name < b.name;
    });

    return apps;
}

std::unique_ptr<AfcSession> IosDevice::open_media_afc(std::string& error_out) const {
    afc_client_t afc = nullptr;
    afc_error_t err = afc_client_start_service(device_, &afc, "imusic");
    if (err != AFC_E_SUCCESS || !afc) {
        lockdownd_client_t lockdown = nullptr;
        lockdownd_error_t ld_err = lockdownd_client_new_with_handshake(device_, &lockdown, "imusic");
        if (lockdown) lockdownd_client_free(lockdown);
        if (ld_err != LOCKDOWN_E_SUCCESS) {
            error_out = lockdown_error_to_string(ld_err);
        } else {
            error_out = "Failed to start AFC service: " + afc_error_to_string(err);
        }
        return nullptr;
    }
    return std::make_unique<AfcSession>(afc, nullptr);
}

std::unique_ptr<AfcSession> IosDevice::open_app_documents_afc(const std::string& bundle_id,
                                                              std::string& error_out) const {
    house_arrest_client_t ha = nullptr;
    house_arrest_error_t ha_err = house_arrest_client_start_service(device_, &ha, "imusic");
    if (ha_err != HOUSE_ARREST_E_SUCCESS || !ha) {
        lockdownd_client_t lockdown = nullptr;
        lockdownd_error_t ld_err = lockdownd_client_new_with_handshake(device_, &lockdown, "imusic");
        if (lockdown) lockdownd_client_free(lockdown);
        if (ld_err != LOCKDOWN_E_SUCCESS) {
            error_out = lockdown_error_to_string(ld_err);
        } else {
            error_out = "Failed to start house_arrest service (err " + std::to_string(static_cast<int>(ha_err)) + ")";
        }
        return nullptr;
    }

    ha_err = house_arrest_send_command(ha, "VendDocuments", bundle_id.c_str());
    if (ha_err != HOUSE_ARREST_E_SUCCESS) {
        house_arrest_client_free(ha);
        error_out = "Failed to send VendDocuments command for '" + bundle_id + "'";
        return nullptr;
    }

    plist_t dict = nullptr;
    ha_err = house_arrest_get_result(ha, &dict);
    if (ha_err != HOUSE_ARREST_E_SUCCESS || !dict) {
        if (dict) plist_free(dict);
        house_arrest_client_free(ha);
        error_out = "Failed to get house_arrest response for '" + bundle_id + "'";
        return nullptr;
    }

    std::string err_str = plist_get_string(dict, "Error");
    plist_free(dict);
    if (!err_str.empty()) {
        house_arrest_client_free(ha);
        if (err_str == "ApplicationLookupFailed") {
            error_out = "App '" + bundle_id + "' is not installed on this iPhone";
        } else if (err_str == "InstallationLookupFailed") {
            error_out = "Could not find app '" + bundle_id + "'";
        } else {
            error_out = "house_arrest error for '" + bundle_id + "': " + err_str +
                        " (make sure the app supports USB/iTunes File Sharing)";
        }
        return nullptr;
    }

    afc_client_t afc = nullptr;
    afc_error_t afc_err = afc_client_new_from_house_arrest_client(ha, &afc);
    if (afc_err != AFC_E_SUCCESS || !afc) {
        house_arrest_client_free(ha);
        error_out = "Failed to open AFC session for '" + bundle_id + "': " + afc_error_to_string(afc_err);
        return nullptr;
    }

    return std::make_unique<AfcSession>(afc, ha);
}

bool IosDevice::post_notification(const std::string& name, std::string& error_out) const {
    np_client_t np = nullptr;
    if (np_client_start_service(device_, &np, "imusic") != NP_E_SUCCESS || !np) {
        error_out = "Failed to start notification_proxy service";
        return false;
    }
    np_error_t err = np_post_notification(np, name.c_str());
    np_client_free(np);
    if (err != NP_E_SUCCESS) {
        error_out = "Failed to post notification '" + name + "'";
        return false;
    }
    return true;
}

} // namespace imusic
