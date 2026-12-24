#pragma once

#include <atomic>
#include <thread>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

namespace imusic_gui {

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)

    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedUdid READ selectedUdid WRITE setSelectedUdid NOTIFY selectedUdidChanged)
    Q_PROPERTY(bool deviceConnected READ deviceConnected NOTIFY devicesChanged)

    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QString selectedApp READ selectedApp WRITE setSelectedApp NOTIFY selectedAppChanged)

    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY optionsChanged)
    Q_PROPERTY(QString remoteDest READ remoteDest WRITE setRemoteDest NOTIFY optionsChanged)
    Q_PROPERTY(bool organize READ organize WRITE setOrganize NOTIFY optionsChanged)
    Q_PROPERTY(bool recursive READ recursive WRITE setRecursive NOTIFY optionsChanged)
    Q_PROPERTY(bool overwrite READ overwrite WRITE setOverwrite NOTIFY optionsChanged)
    Q_PROPERTY(bool verbose READ verbose WRITE setVerbose NOTIFY optionsChanged)

    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY queueChanged)
    Q_PROPERTY(QString totalSizeText READ totalSizeText NOTIFY queueChanged)

    Q_PROPERTY(int currentItem READ currentItem NOTIFY progressChanged)
    Q_PROPERTY(int totalItems READ totalItems NOTIFY progressChanged)
    Q_PROPERTY(int itemPercent READ itemPercent NOTIFY progressChanged)
    Q_PROPERTY(int overallPercent READ overallPercent NOTIFY progressChanged)
    Q_PROPERTY(QString progressDetail READ progressDetail NOTIFY progressChanged)

    Q_PROPERTY(QString logText READ logText NOTIFY logChanged)

    Q_PROPERTY(QString browsePath READ browsePath WRITE setBrowsePath NOTIFY browsePathChanged)
    Q_PROPERTY(QVariantList remoteFiles READ remoteFiles NOTIFY remoteFilesChanged)

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    bool busy() const { return busy_; }
    QString statusText() const { return status_text_; }

    QVariantList devices() const { return devices_; }
    QString selectedUdid() const { return selected_udid_; }
    void setSelectedUdid(const QString& udid);
    bool deviceConnected() const { return !devices_.isEmpty(); }

    QVariantList apps() const { return apps_; }
    QString selectedApp() const { return selected_app_; }
    void setSelectedApp(const QString& app);

    QString mode() const { return mode_; }
    void setMode(const QString& m);
    QString remoteDest() const { return remote_dest_; }
    void setRemoteDest(const QString& d);
    bool organize() const { return organize_; }
    void setOrganize(bool v);
    bool recursive() const { return recursive_; }
    void setRecursive(bool v);
    bool overwrite() const { return overwrite_; }
    void setOverwrite(bool v);
    bool verbose() const { return verbose_; }
    void setVerbose(bool v);

    QVariantList queue() const { return queue_; }
    int queueCount() const { return static_cast<int>(queue_.size()); }
    QString totalSizeText() const { return total_size_text_; }

    int currentItem() const { return current_item_; }
    int totalItems() const { return total_items_; }
    int itemPercent() const { return item_percent_; }
    int overallPercent() const { return overall_percent_; }
    QString progressDetail() const { return progress_detail_; }

    QString logText() const { return log_text_; }

    QString browsePath() const { return browse_path_; }
    void setBrowsePath(const QString& path);
    QVariantList remoteFiles() const { return remote_files_; }

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void refreshApps();
    Q_INVOKABLE void addUrls(const QList<QUrl>& urls);
    Q_INVOKABLE void addPath(const QString& path);
    Q_INVOKABLE void removeQueueIndex(int index);
    Q_INVOKABLE void clearQueue();
    Q_INVOKABLE void startPush(bool dryRun);
    Q_INVOKABLE void cancelTask();
    Q_INVOKABLE void clearLog();
    Q_INVOKABLE void browseDir(const QString& path);
    Q_INVOKABLE void browseUp();
    Q_INVOKABLE void deleteRemote(const QString& name);

signals:
    void busyChanged();
    void statusChanged();
    void devicesChanged();
    void selectedUdidChanged();
    void appsChanged();
    void selectedAppChanged();
    void optionsChanged();
    void queueChanged();
    void progressChanged();
    void logChanged();
    void browsePathChanged();
    void remoteFilesChanged();

private:
    void runWorker(std::function<void()> fn);
    void joinWorker();

    void setBusy(bool b);
    void setStatus(const QString& s);
    void appendLog(const QString& line);
    void setProgress(int current, int total, int item_pct, const QString& detail);
    void recomputeTotalSize();
    static QString formatBytes(qint64 bytes);

    std::thread worker_;
    std::atomic<bool> cancel_requested_{false};

    bool busy_ = false;
    QString status_text_ = QStringLiteral("Ready");

    QVariantList devices_;
    QString selected_udid_;

    QVariantList apps_;
    QString selected_app_;

    QString mode_ = QStringLiteral("app");
    QString remote_dest_ = QStringLiteral("/Documents/Music");
    bool organize_ = true;
    bool recursive_ = true;
    bool overwrite_ = false;
    bool verbose_ = false;

    QVariantList queue_;
    QStringList queue_paths_;
    QString total_size_text_ = QStringLiteral("0 B");

    int current_item_ = 0;
    int total_items_ = 0;
    int item_percent_ = 0;
    int overall_percent_ = 0;
    QString progress_detail_;

    QString log_text_;

    QString browse_path_ = QStringLiteral("/Documents/Music");
    QVariantList remote_files_;
    bool pending_apps_refresh_ = false;
};

} // namespace imusic_gui
