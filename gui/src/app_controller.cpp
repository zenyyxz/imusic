#include "app_controller.hpp"

#include "audio_meta.hpp"
#include "device.hpp"
#include "music_sync.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QVariantMap>

namespace imusic_gui {

namespace {

std::string parent_remote_dir(const std::string& remote_path) {
    auto pos = remote_path.rfind('/');
    if (pos == std::string::npos || pos == 0) {
        return "/";
    }
    return remote_path.substr(0, pos);
}

std::unique_ptr<imusic::AfcSession> open_target_afc(const imusic::IosDevice& dev,
                                                    imusic::PushMode mode,
                                                    std::string& app_bundle_id,
                                                    std::string& err,
                                                    const std::function<void(const QString&)>& log_fn) {
    if (mode == imusic::PushMode::Itunes) {
        return dev.open_media_afc(err);
    }
    if (app_bundle_id.empty()) {
        app_bundle_id = imusic::auto_detect_music_app(dev, err);
        if (app_bundle_id.empty()) {
            return nullptr;
        }
        log_fn(QStringLiteral("Auto-detected app: ") + QString::fromStdString(app_bundle_id));
    }
    return dev.open_app_documents_afc(app_bundle_id, err);
}

} // namespace

AppController::AppController(QObject* parent) : QObject(parent) {
    appendLog(QStringLiteral("Embedded imusic_core library ready (USB/AFC + TagLib)."));
    refreshDevices();
}

AppController::~AppController() {
    cancel_requested_.store(true);
    joinWorker();
}

void AppController::joinWorker() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

void AppController::runWorker(std::function<void()> fn) {
    joinWorker();
    cancel_requested_.store(false);
    setBusy(true);
    worker_ = std::thread([this, task = std::move(fn)]() mutable {
        task();
        QMetaObject::invokeMethod(this, [this]() {
            setBusy(false);
            if (pending_apps_refresh_) {
                pending_apps_refresh_ = false;
                refreshApps();
            }
        }, Qt::QueuedConnection);
    });
}

void AppController::setSelectedUdid(const QString& udid) {
    if (selected_udid_ == udid) return;
    selected_udid_ = udid;
    emit selectedUdidChanged();
}

void AppController::setSelectedApp(const QString& app) {
    if (selected_app_ == app) return;
    selected_app_ = app;
    emit selectedAppChanged();
}

void AppController::setMode(const QString& m) {
    const QString next = (m == QStringLiteral("itunes")) ? QStringLiteral("itunes") : QStringLiteral("app");
    if (mode_ == next) return;
    mode_ = next;
    if (mode_ == QStringLiteral("itunes")) {
        remote_dest_ = QStringLiteral("/iTunes_Control/Music");
        browse_path_ = QStringLiteral("/iTunes_Control/Music");
    } else {
        remote_dest_ = QStringLiteral("/Documents/Music");
        browse_path_ = QStringLiteral("/Documents/Music");
    }
    emit optionsChanged();
    emit browsePathChanged();
}

void AppController::setRemoteDest(const QString& d) {
    if (remote_dest_ == d) return;
    remote_dest_ = d;
    emit optionsChanged();
}

void AppController::setOrganize(bool v) {
    if (organize_ == v) return;
    organize_ = v;
    emit optionsChanged();
}

void AppController::setRecursive(bool v) {
    if (recursive_ == v) return;
    recursive_ = v;
    emit optionsChanged();
}

void AppController::setOverwrite(bool v) {
    if (overwrite_ == v) return;
    overwrite_ = v;
    emit optionsChanged();
}

void AppController::setVerbose(bool v) {
    if (verbose_ == v) return;
    verbose_ = v;
    emit optionsChanged();
}

void AppController::setBrowsePath(const QString& path) {
    if (browse_path_ == path) return;
    browse_path_ = path;
    emit browsePathChanged();
}

void AppController::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

void AppController::setStatus(const QString& s) {
    if (status_text_ == s) return;
    status_text_ = s;
    emit statusChanged();
}

void AppController::appendLog(const QString& line) {
    if (!log_text_.isEmpty()) {
        log_text_ += '\n';
    }
    log_text_ += line;
    if (log_text_.size() > 120000) {
        log_text_ = log_text_.right(90000);
    }
    emit logChanged();
}

void AppController::setProgress(int current, int total, int item_pct, const QString& detail) {
    current_item_ = current;
    total_items_ = total;
    item_percent_ = item_pct;
    if (total > 0) {
        const double completed = static_cast<double>(qMax(0, current - 1)) + (static_cast<double>(item_pct) / 100.0);
        overall_percent_ = qBound(0, static_cast<int>((completed / static_cast<double>(total)) * 100.0), 100);
    } else {
        overall_percent_ = item_pct;
    }
    progress_detail_ = detail;
    emit progressChanged();
}

QString AppController::formatBytes(qint64 bytes) {
    return QString::fromStdString(imusic::format_bytes(static_cast<uint64_t>(qMax<qint64>(0, bytes))));
}

void AppController::recomputeTotalSize() {
    qint64 total = 0;
    for (const auto& item : queue_) {
        total += item.toMap().value(QStringLiteral("sizeBytes")).toLongLong();
    }
    total_size_text_ = formatBytes(total);
}

void AppController::refreshDevices() {
    if (busy_) return;
    setStatus(QStringLiteral("Scanning USB for iPhone…"));

    runWorker([this]() {
        std::string err;
        auto udids = imusic::list_connected_udids(err);

        QVariantList found;
        for (const auto& udid : udids) {
            std::string conn_err;
            auto dev = imusic::IosDevice::connect(udid, conn_err);
            QVariantMap entry;
            entry.insert(QStringLiteral("udid"), QString::fromStdString(udid));
            if (dev) {
                auto info = dev->query_info();
                QString label = QString::fromStdString(info.name.empty() ? udid : info.name);
                if (!info.ios_version.empty()) {
                    label += QStringLiteral("  •  iOS ") + QString::fromStdString(info.ios_version);
                }
                entry.insert(QStringLiteral("label"), label);
            } else {
                entry.insert(QStringLiteral("label"), QString::fromStdString(udid));
            }
            found.push_back(entry);
        }

        const QString qerr = QString::fromStdString(err);
        QMetaObject::invokeMethod(this, [this, found, qerr]() {
            devices_ = found;
            emit devicesChanged();
            if (!found.isEmpty()) {
                const auto first = found.first().toMap();
                setSelectedUdid(first.value(QStringLiteral("udid")).toString());
                setStatus(QStringLiteral("Connected to ") + first.value(QStringLiteral("label")).toString());
                if (apps_.isEmpty() && mode_ == QStringLiteral("app")) {
                    pending_apps_refresh_ = true;
                }
            } else {
                setSelectedUdid(QString());
                setStatus(qerr.isEmpty() ? QStringLiteral("No iPhone detected over USB") : qerr);
            }
        }, Qt::QueuedConnection);
    });
}

void AppController::refreshApps() {
    if (busy_) return;
    setStatus(QStringLiteral("Querying File-Sharing apps…"));
    const std::string udid = selected_udid_.trimmed().toStdString();

    runWorker([this, udid]() {
        std::string err;
        auto dev = imusic::IosDevice::connect(udid, err);
        if (!dev) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() {
                setStatus(qerr);
                appendLog(QStringLiteral("[ERR] ") + qerr);
            }, Qt::QueuedConnection);
            return;
        }

        auto list = dev->list_file_sharing_apps(err);
        const QString qerr = QString::fromStdString(err);
        QVariantList result;
        for (const auto& a : list) {
            QVariantMap m;
            m.insert(QStringLiteral("bundleId"), QString::fromStdString(a.bundle_id));
            m.insert(QStringLiteral("name"), QString::fromStdString(a.name));
            m.insert(QStringLiteral("version"), QString::fromStdString(a.version));
            m.insert(QStringLiteral("knownMusic"), a.known_music_player);
            QString display = (a.known_music_player ? QStringLiteral("★ ") : QStringLiteral("")) +
                              QString::fromStdString(a.name);
            if (!a.version.empty()) {
                display += QStringLiteral(" (") + QString::fromStdString(a.version) + ')';
            }
            m.insert(QStringLiteral("display"), display);
            result.push_back(m);
        }

        QMetaObject::invokeMethod(this, [this, result, qerr]() {
            apps_ = result;
            emit appsChanged();
            if (!qerr.isEmpty()) {
                setStatus(qerr);
                appendLog(QStringLiteral("[ERR] ") + qerr);
                return;
            }
            if (!result.isEmpty() && selected_app_.isEmpty()) {
                setSelectedApp(result.first().toMap().value(QStringLiteral("bundleId")).toString());
            }
            setStatus(result.isEmpty() ? QStringLiteral("No File-Sharing apps found") :
                      QStringLiteral("Found %1 File-Sharing app(s)").arg(result.size()));
        }, Qt::QueuedConnection);
    });
}

void AppController::addUrls(const QList<QUrl>& urls) {
    for (const auto& url : urls) {
        if (url.isLocalFile()) {
            addPath(url.toLocalFile());
        } else {
            addPath(url.toString());
        }
    }
}

void AppController::addPath(const QString& raw_path) {
    QFileInfo info(raw_path.trimmed());
    if (!info.exists()) return;
    const QString canon = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath();
    if (queue_paths_.contains(canon)) return;

    const bool is_dir = info.isDir();
    const qint64 bytes = is_dir ? 0 : info.size();

    QVariantMap row;
    row.insert(QStringLiteral("name"), info.fileName().isEmpty() ? canon : info.fileName());
    row.insert(QStringLiteral("path"), canon);
    row.insert(QStringLiteral("isDir"), is_dir);
    row.insert(QStringLiteral("sizeBytes"), bytes);
    row.insert(QStringLiteral("sizeText"), is_dir ? QStringLiteral("Folder") : formatBytes(bytes));

    queue_paths_.push_back(canon);
    queue_.push_back(row);
    recomputeTotalSize();
    emit queueChanged();
}

void AppController::removeQueueIndex(int index) {
    if (index < 0 || index >= queue_.size()) return;
    queue_.removeAt(index);
    queue_paths_.removeAt(index);
    recomputeTotalSize();
    emit queueChanged();
}

void AppController::clearQueue() {
    if (queue_.isEmpty()) return;
    queue_.clear();
    queue_paths_.clear();
    recomputeTotalSize();
    emit queueChanged();
}

void AppController::startPush(bool dryRun) {
    if (busy_ || queue_paths_.isEmpty()) return;

    std::vector<std::filesystem::path> inputs;
    inputs.reserve(static_cast<size_t>(queue_paths_.size()));
    for (const auto& p : queue_paths_) {
        inputs.emplace_back(p.toStdString());
    }

    imusic::PushOptions opts;
    opts.mode = (mode_ == QStringLiteral("itunes")) ? imusic::PushMode::Itunes : imusic::PushMode::AppShare;
    opts.udid = selected_udid_.trimmed().toStdString();
    opts.app_bundle_id = selected_app_.trimmed().toStdString();
    opts.remote_dest = remote_dest_.trimmed().toStdString();
    opts.organize = organize_;
    opts.recursive = recursive_;
    opts.overwrite = overwrite_;
    opts.verbose = verbose_;
    opts.dry_run = dryRun;

    setProgress(0, 0, 0, dryRun ? QStringLiteral("Scanning metadata…") : QStringLiteral("Preparing transfer…"));
    setStatus(dryRun ? QStringLiteral("Preparing preview…") : QStringLiteral("Pushing music to iPhone…"));
    appendLog(dryRun ? QStringLiteral("\n— Dry-Run Preview —") : QStringLiteral("\n— Starting Transfer —"));

    runWorker([this, inputs, opts, dryRun]() {
        auto log = [this](const QString& line) {
            QMetaObject::invokeMethod(this, [this, line]() { appendLog(line); }, Qt::QueuedConnection);
        };
        auto status = [this](const QString& s) {
            QMetaObject::invokeMethod(this, [this, s]() { setStatus(s); }, Qt::QueuedConnection);
        };
        auto prog = [this](int cur, int tot, int pct, const QString& detail) {
            QMetaObject::invokeMethod(this, [this, cur, tot, pct, detail]() {
                setProgress(cur, tot, pct, detail);
            }, Qt::QueuedConnection);
        };

        std::vector<std::string> warnings;
        auto tracks = imusic::collect_audio_tracks(inputs, opts.recursive, warnings);
        for (const auto& w : warnings) {
            log(QStringLiteral("[WARN] ") + QString::fromStdString(w));
        }

        if (tracks.empty()) {
            log(QStringLiteral("No supported audio files found."));
            status(QStringLiteral("No supported audio files found"));
            prog(0, 0, 0, QStringLiteral("No supported audio files found"));
            return;
        }

        uint64_t total_bytes = 0;
        for (const auto& t : tracks) {
            total_bytes += t.file_size;
        }

        auto plan = imusic::build_push_plan(tracks, opts);
        log(QStringLiteral("Found %1 audio file(s) (%2).")
                .arg(tracks.size())
                .arg(QString::fromStdString(imusic::format_bytes(total_bytes))));

        if (opts.mode == imusic::PushMode::Itunes) {
            log(QStringLiteral("Note: iTunes Folder mode writes raw files to /iTunes_Control/Music/Fxx/. Apple Music won't auto-index on iOS 5+."));
        }

        if (dryRun) {
            for (const auto& item : plan) {
                if (cancel_requested_.load()) break;
                log(QStringLiteral("  %1 → %2 (%3)")
                        .arg(QString::fromStdString(item.track.local_path.filename().string()))
                        .arg(QString::fromStdString(item.remote_path))
                        .arg(QString::fromStdString(imusic::format_bytes(item.track.file_size))));
                if (opts.verbose) {
                    log(QStringLiteral("      %1 — %2 | %3")
                            .arg(QString::fromStdString(item.track.artist))
                            .arg(QString::fromStdString(item.track.album))
                            .arg(QString::fromStdString(item.track.title)));
                }
            }
            prog(0, static_cast<int>(plan.size()), 0, QStringLiteral("Preview ready (%1 tracks)").arg(plan.size()));
            status(QStringLiteral("Dry-run preview ready"));
            return;
        }

        std::string err;
        auto dev = imusic::IosDevice::connect(opts.udid, err);
        if (!dev) {
            const QString qerr = QString::fromStdString(err);
            log(QStringLiteral("[ERR] ") + qerr);
            status(qerr);
            prog(0, 0, 0, qerr);
            return;
        }

        std::string app_id = opts.app_bundle_id;
        auto afc = open_target_afc(*dev, opts.mode, app_id, err, log);
        if (!afc) {
            const QString qerr = QString::fromStdString(err);
            log(QStringLiteral("[ERR] ") + qerr);
            status(qerr);
            prog(0, 0, 0, qerr);
            return;
        }

        if (opts.mode == imusic::PushMode::Itunes) {
            std::string np_err;
            dev->post_notification("com.apple.itunes-client.syncWillStart", np_err);
        }

        const int total = static_cast<int>(plan.size());
        int uploaded = 0;
        int skipped = 0;
        int failed = 0;
        uint64_t bytes_uploaded = 0;

        for (int i = 0; i < total; ++i) {
            if (cancel_requested_.load()) {
                log(QStringLiteral("Transfer cancelled by user."));
                break;
            }

            const auto& item = plan[static_cast<size_t>(i)];
            const QString fname = QString::fromStdString(item.track.local_path.filename().string());
            const QString rpath = QString::fromStdString(item.remote_path);

            if (!opts.overwrite) {
                imusic::RemoteFileInfo existing;
                if (afc->get_file_info(item.remote_path, existing) && !existing.is_directory &&
                    existing.size == item.track.file_size) {
                    log(QStringLiteral("[%1/%2] SKIP  %3").arg(i + 1).arg(total).arg(rpath));
                    prog(i + 1, total, 100, QStringLiteral("Skipped: ") + fname);
                    ++skipped;
                    continue;
                }
            }

            std::string op_err;
            if (!afc->mkdir_p(parent_remote_dir(item.remote_path), op_err)) {
                log(QStringLiteral("[%1/%2] FAIL  %3 — %4").arg(i + 1).arg(total).arg(rpath).arg(QString::fromStdString(op_err)));
                ++failed;
                continue;
            }

            log(QStringLiteral("[%1/%2] PUSH  %3 → %4").arg(i + 1).arg(total).arg(fname).arg(rpath));
            prog(i + 1, total, 0, fname);

            int last_pct = -1;
            bool ok = afc->upload_file(item.track.local_path, item.remote_path, op_err,
                                       [&](uint64_t sent, uint64_t total_sz) {
                                           if (total_sz == 0) return;
                                           const int pct = static_cast<int>((static_cast<double>(sent) / static_cast<double>(total_sz)) * 100.0);
                                           if (pct != last_pct && (pct - last_pct >= 2 || pct == 100)) {
                                               last_pct = pct;
                                               prog(i + 1, total, pct, fname + QStringLiteral(" (") +
                                                    QString::fromStdString(imusic::format_bytes(sent)) + QStringLiteral("/") +
                                                    QString::fromStdString(imusic::format_bytes(total_sz)) + ')');
                                           }
                                       });

            if (!ok) {
                log(QStringLiteral("    [ERR] ") + QString::fromStdString(op_err));
                ++failed;
                continue;
            }

            ++uploaded;
            bytes_uploaded += item.track.file_size;
        }

        if (opts.mode == imusic::PushMode::Itunes) {
            std::string np_err;
            dev->post_notification("com.apple.itunes-client.syncDidFinish", np_err);
        }

        const QString summary = QStringLiteral("Done: %1 uploaded (%2), %3 skipped, %4 failed.")
                                    .arg(uploaded)
                                    .arg(QString::fromStdString(imusic::format_bytes(bytes_uploaded)))
                                    .arg(skipped)
                                    .arg(failed);
        log(summary);
        status(cancel_requested_.load() ? QStringLiteral("Transfer cancelled") :
               (failed == 0 ? QStringLiteral("Transfer complete") : QStringLiteral("Finished with errors")));
        prog(total, total, failed == 0 && !cancel_requested_.load() ? 100 : item_percent_, summary);
    });
}

void AppController::cancelTask() {
    if (!busy_) return;
    cancel_requested_.store(true);
    setStatus(QStringLiteral("Cancelling…"));
}

void AppController::clearLog() {
    log_text_.clear();
    emit logChanged();
}

void AppController::browseDir(const QString& path) {
    if (busy_) return;
    QString target = path.trimmed();
    if (target.isEmpty()) target = QStringLiteral("/");
    if (!target.startsWith('/')) target.prepend('/');
    setBrowsePath(target);
    setStatus(QStringLiteral("Loading ") + browse_path_ + QStringLiteral("…"));

    const imusic::PushMode m = (mode_ == QStringLiteral("itunes")) ? imusic::PushMode::Itunes : imusic::PushMode::AppShare;
    const std::string udid = selected_udid_.trimmed().toStdString();
    const std::string app_id_in = selected_app_.trimmed().toStdString();
    const std::string dir = browse_path_.toStdString();

    runWorker([this, m, udid, app_id_in, dir]() {
        auto log = [this](const QString& line) {
            QMetaObject::invokeMethod(this, [this, line]() { appendLog(line); }, Qt::QueuedConnection);
        };

        std::string err;
        auto dev = imusic::IosDevice::connect(udid, err);
        if (!dev) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() {
                remote_files_.clear();
                emit remoteFilesChanged();
                setStatus(qerr);
            }, Qt::QueuedConnection);
            return;
        }

        std::string app_id = app_id_in;
        auto afc = open_target_afc(*dev, m, app_id, err, log);
        if (!afc) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() {
                remote_files_.clear();
                emit remoteFilesChanged();
                setStatus(qerr);
            }, Qt::QueuedConnection);
            return;
        }

        std::vector<std::string> entries;
        if (!afc->list_dir(dir, entries, err)) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() {
                remote_files_.clear();
                emit remoteFilesChanged();
                setStatus(qerr);
            }, Qt::QueuedConnection);
            return;
        }

        QVariantList list;
        for (const auto& name : entries) {
            const std::string full = (dir == "/" ? "/" : dir + "/") + name;
            imusic::RemoteFileInfo info;
            QVariantMap row;
            row.insert(QStringLiteral("name"), QString::fromStdString(name));
            if (afc->get_file_info(full, info)) {
                row.insert(QStringLiteral("isDir"), info.is_directory);
                row.insert(QStringLiteral("sizeText"), info.is_directory ? QStringLiteral("Folder") :
                           QString::fromStdString(imusic::format_bytes(info.size)));
            } else {
                row.insert(QStringLiteral("isDir"), false);
                row.insert(QStringLiteral("sizeText"), QString());
            }
            list.push_back(row);
        }

        QMetaObject::invokeMethod(this, [this, list, dir]() {
            remote_files_ = list;
            emit remoteFilesChanged();
            setStatus(QStringLiteral("%1 item(s) in %2").arg(list.size()).arg(QString::fromStdString(dir)));
        }, Qt::QueuedConnection);
    });
}

void AppController::browseUp() {
    if (browse_path_.isEmpty() || browse_path_ == QStringLiteral("/")) return;
    QString p = browse_path_;
    if (p.endsWith('/') && p.size() > 1) p.chop(1);
    const int slash = p.lastIndexOf('/');
    browseDir(slash <= 0 ? QStringLiteral("/") : p.left(slash));
}

void AppController::deleteRemote(const QString& name) {
    if (busy_ || name.trimmed().isEmpty()) return;
    QString full = browse_path_;
    if (!full.endsWith('/')) full += '/';
    full += name.trimmed();

    const imusic::PushMode m = (mode_ == QStringLiteral("itunes")) ? imusic::PushMode::Itunes : imusic::PushMode::AppShare;
    const std::string udid = selected_udid_.trimmed().toStdString();
    const std::string app_id_in = selected_app_.trimmed().toStdString();
    const std::string full_str = full.toStdString();
    const QString cur_dir = browse_path_;

    setStatus(QStringLiteral("Deleting ") + full + QStringLiteral("…"));
    runWorker([this, m, udid, app_id_in, full_str, cur_dir]() {
        auto log = [this](const QString& line) {
            QMetaObject::invokeMethod(this, [this, line]() { appendLog(line); }, Qt::QueuedConnection);
        };

        std::string err;
        auto dev = imusic::IosDevice::connect(udid, err);
        if (!dev) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() { setStatus(qerr); }, Qt::QueuedConnection);
            return;
        }

        std::string app_id = app_id_in;
        auto afc = open_target_afc(*dev, m, app_id, err, log);
        if (!afc) {
            const QString qerr = QString::fromStdString(err);
            QMetaObject::invokeMethod(this, [this, qerr]() { setStatus(qerr); }, Qt::QueuedConnection);
            return;
        }

        if (!afc->remove_recursive(full_str, err)) {
            const QString qerr = QString::fromStdString(err);
            log(QStringLiteral("[ERR] ") + qerr);
            QMetaObject::invokeMethod(this, [this, qerr]() { setStatus(qerr); }, Qt::QueuedConnection);
            return;
        }

        log(QStringLiteral("Removed: ") + QString::fromStdString(full_str));
        QMetaObject::invokeMethod(this, [this, cur_dir]() {
            setStatus(QStringLiteral("Deleted item"));
            // Refresh listing right after worker exits
            QMetaObject::invokeMethod(this, [this, cur_dir]() {
                if (!busy_) browseDir(cur_dir);
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    });
}

} // namespace imusic_gui
