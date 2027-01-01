#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QByteArray>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QSaveFile;

class DxvkManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString targetProtonDir READ targetProtonDir NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
    Q_PROPERTY(bool canManage READ canManage NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    explicit DxvkManager(QObject *parent = nullptr);
    ~DxvkManager() override;

    QString targetProtonDir() const { return m_runnerRoot; }
    QString status() const { return m_status; }
    bool busy() const { return m_busy; }
    bool installed() const { return m_installed; }
    bool canRestore() const { return m_canRestore; }
    bool canManage() const;
    int progress() const { return m_progress; }
    QString version() const;

    void setRunnerInUseCheck(std::function<bool(const QString &)> check);

    Q_INVOKABLE void inspectRunner(const QString &protonDir);
    Q_INVOKABLE void installAdreno6xx(const QString &protonDir);
    Q_INVOKABLE void restoreOriginal(const QString &protonDir);
    Q_INVOKABLE void cancelDownload();

signals:
    void changed();

private:
    struct PackageFile {
        QString relativePath;
        QByteArray contents;
    };

    QString resolveRunnerPath(const QString &path) const;
    bool validateRunner(QString *reason = nullptr) const;
    bool runnerInUse() const;
    QString stateDirectory() const;
    QString archivePath() const;
    QString manifestPath() const;
    void refreshState();
    void setStatus(const QString &message);
    void setBusy(bool busy);
    bool verifyArchive(const QString &path, QString *error = nullptr) const;
    bool readPackage(const QString &path, QList<PackageFile> *files,
                     QString *error = nullptr) const;
    bool installPackage(const QList<PackageFile> &files, QString *error = nullptr);
    bool restoreManifest(const QJsonObject &manifest, QString *error = nullptr);
    bool writeManifest(const QJsonObject &manifest, QString *error = nullptr) const;
    bool readManifest(QJsonObject *manifest, QString *error = nullptr) const;
    bool validateManifest(const QJsonObject &manifest, QString *error = nullptr) const;
    bool createOriginalBackups(const QList<PackageFile> &files, QJsonObject *manifest,
                               QString *error = nullptr);
    bool saveOriginalFile(const QString &source, const QString &backup,
                          QJsonObject *entry, QString *error = nullptr) const;
    bool restoreEntry(const QJsonObject &entry, QString *error = nullptr) const;
    bool ensureDestinationSafe(const QString &relativePath, QString *absolutePath,
                               QString *error = nullptr) const;
    bool applyPackageFile(const PackageFile &file, QString *error = nullptr) const;
    bool isInstalledManifestValid(const QJsonObject &manifest) const;
    bool processArchive(const QString &archivePath, const QStringList &arguments,
                        QByteArray *output, QString *error) const;
    void finishDownload();

    QNetworkAccessManager *m_network = nullptr;
    QNetworkReply *m_reply = nullptr;
    std::unique_ptr<QSaveFile> m_downloadFile;
    QString m_runnerRoot;
    QString m_status;
    QString m_archivePath;
    int m_progress = -1;
    bool m_busy = false;
    bool m_installed = false;
    bool m_canRestore = false;
    bool m_cancelRequested = false;
    bool m_downloadWriteFailed = false;
    bool m_rootValid = false;
    std::function<bool(const QString &)> m_runnerInUseCheck;
};
