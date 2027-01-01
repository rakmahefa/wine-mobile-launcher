#include "dxvkmanager.h"

#include "dxvkpackage.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSaveFile>
#include <QStringList>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>

#include <unistd.h>

namespace {
QString appDataRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString sha256File(const QString &path, QString *error = nullptr)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Impossible de lire %1 : %2").arg(path, file.errorString());
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        if (chunk.isEmpty() && file.error() != QFileDevice::NoError) {
            if (error)
                *error = QStringLiteral("Erreur pendant le calcul SHA-256 de %1.").arg(path);
            return {};
        }
        hash.addData(chunk);
    }
    return QString::fromLatin1(hash.result().toHex());
}

bool writeJsonFile(const QString &path, const QJsonObject &object, QString *error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Impossible d'écrire %1 : %2").arg(path, file.errorString());
        return false;
    }
    const QByteArray bytes = QJsonDocument(object).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error)
            *error = QStringLiteral("Écriture atomique impossible pour %1 : %2")
                         .arg(path, file.errorString());
        return false;
    }
    return true;
}

bool readLinkBytes(const QString &path, QByteArray *target)
{
    const QByteArray nativePath = QFile::encodeName(path);
    QByteArray buffer(4096, '\0');
    const ssize_t size = ::readlink(nativePath.constData(), buffer.data(),
                                    static_cast<size_t>(buffer.size()));
    if (size < 0 || size >= buffer.size())
        return false;
    buffer.truncate(static_cast<qsizetype>(size));
    *target = buffer;
    return true;
}

bool writeRegularFile(const QString &path, const QByteArray &contents,
                      QFileDevice::Permissions permissions, QString *error)
{
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Impossible de préparer %1 : %2").arg(path, file.errorString());
        return false;
    }
    if (file.write(contents) != contents.size()) {
        if (error)
            *error = QStringLiteral("Écriture incomplète de %1 : %2").arg(path, file.errorString());
        file.cancelWriting();
        return false;
    }
    file.setPermissions(permissions);
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Remplacement atomique impossible pour %1 : %2")
                         .arg(path, file.errorString());
        return false;
    }
    return true;
}

} // namespace

DxvkManager::DxvkManager(QObject *parent)
    : QObject(parent),
      m_network(new QNetworkAccessManager(this))
{
    m_status = QStringLiteral("Sélectionne un dossier GE-Proton aarch64.");
}

DxvkManager::~DxvkManager()
{
    if (m_reply)
        m_reply->abort();
    if (m_downloadFile)
        m_downloadFile->cancelWriting();
}

QString DxvkManager::version() const
{
    return QString::fromLatin1(DxvkPackage::Version);
}

void DxvkManager::setRunnerInUseCheck(std::function<bool(const QString &)> check)
{
    m_runnerInUseCheck = std::move(check);
}

QString DxvkManager::resolveRunnerPath(const QString &path) const
{
    QString expanded = path.trimmed();
    if (expanded == QLatin1String("~"))
        expanded = QDir::homePath();
    else if (expanded.startsWith(QStringLiteral("~/")))
        expanded = QDir::homePath() + expanded.mid(1);
    if (expanded.isEmpty())
        return {};
    const QFileInfo info(expanded);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

bool DxvkManager::validateRunner(QString *reason) const
{
    const QString arch = QSysInfo::currentCpuArchitecture();
    if (arch != QLatin1String("arm64") && arch != QLatin1String("aarch64")) {
        if (reason)
            *reason = QStringLiteral("Ce paquet est réservé aux hôtes ARM64.");
        return false;
    }
    if (qEnvironmentVariable("PROTON_USE_ARM64", QStringLiteral("1")) == QLatin1String("0")) {
        if (reason)
            *reason = QStringLiteral("PROTON_USE_ARM64=0 est actif : le runner n'utilise pas son moteur ARM64.");
        return false;
    }
    if (m_runnerRoot.isEmpty() || !QFileInfo(m_runnerRoot + QStringLiteral("/proton")).isFile()) {
        if (reason)
            *reason = QStringLiteral("Le dossier choisi ne contient pas le script « proton ».");
        return false;
    }

    const QString root = QFileInfo(m_runnerRoot).canonicalFilePath();
    const QString dxvkDir = m_runnerRoot
                            + QStringLiteral("/files/lib/wine/dxvk/aarch64-windows");
    const QFileInfo dxvkInfo(dxvkDir);
    if (root.isEmpty() || !dxvkInfo.isDir()) {
        if (reason)
            *reason = QStringLiteral("Ce GE-Proton ne contient pas files/lib/wine/dxvk/aarch64-windows.");
        return false;
    }
    const QString canonicalDxvkDir = dxvkInfo.canonicalFilePath();
    if (canonicalDxvkDir != root
        && !canonicalDxvkDir.startsWith(root + QLatin1Char('/'))) {
        if (reason)
            *reason = QStringLiteral("Le dossier DXVK sort de la racine du runner (lien symbolique externe).");
        return false;
    }
    if (!QStandardPaths::findExecutable(QStringLiteral("tar")).size()
        || !QStandardPaths::findExecutable(QStringLiteral("zstd")).size()) {
        if (reason)
            *reason = QStringLiteral("Les commandes « tar » et « zstd » sont nécessaires pour lire le paquet DXVK.");
        return false;
    }
    return true;
}

bool DxvkManager::runnerInUse() const
{
    if (m_runnerRoot.isEmpty())
        return false;
    if (m_runnerInUseCheck && m_runnerInUseCheck(m_runnerRoot))
        return true;

    // Also protect runners launched outside this application. Proton may exec
    // its Wine binary, so inspect both cmdline and /proc/<pid>/exe.
    const QByteArray needle = QFile::encodeName(m_runnerRoot);
    const QDir procDir(QStringLiteral("/proc"));
    const QStringList entries = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool numeric = false;
        const qint64 pid = entry.toLongLong(&numeric);
        if (!numeric || pid <= 1 || pid == static_cast<qint64>(getpid()))
            continue;
        QFile cmdline(QStringLiteral("/proc/") + entry + QStringLiteral("/cmdline"));
        if (cmdline.open(QIODevice::ReadOnly)) {
            const QByteArray args = cmdline.read(64 * 1024);
            if (args.contains(needle))
                return true;
        }
        const QString executable =
            QFileInfo(QStringLiteral("/proc/") + entry + QStringLiteral("/exe")).symLinkTarget();
        if (executable.startsWith(m_runnerRoot + QLatin1Char('/')))
            return true;
    }
    return false;
}

bool DxvkManager::canManage() const
{
    return !m_busy && m_rootValid && !runnerInUse();
}

QString DxvkManager::stateDirectory() const
{
    if (m_runnerRoot.isEmpty())
        return {};
    const QByteArray key = QCryptographicHash::hash(
        m_runnerRoot.toUtf8(), QCryptographicHash::Sha256).toHex();
    return appDataRoot() + QStringLiteral("/dxvk/") + QString::fromLatin1(key);
}

QString DxvkManager::archivePath() const
{
    return appDataRoot() + QStringLiteral("/dxvk-downloads/")
           + QString::fromLatin1(DxvkPackage::FileName);
}

QString DxvkManager::manifestPath() const
{
    return stateDirectory() + QStringLiteral("/state.json");
}

void DxvkManager::setStatus(const QString &message)
{
    if (m_status == message)
        return;
    m_status = message;
    Q_EMIT changed();
}

void DxvkManager::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    Q_EMIT changed();
}

void DxvkManager::inspectRunner(const QString &protonDir)
{
    if (m_busy) {
        setStatus(QStringLiteral("Une opération DXVK est déjà en cours."));
        return;
    }

    m_runnerRoot = resolveRunnerPath(protonDir);
    m_rootValid = validateRunner();
    m_installed = false;
    m_canRestore = false;
    m_progress = -1;

    if (!m_rootValid) {
        QString reason;
        validateRunner(&reason);
        setStatus(reason.isEmpty() ? QStringLiteral("Runner GE-Proton ARM64 non valide.") : reason);
        Q_EMIT changed();
        return;
    }

    refreshState();
    if (runnerInUse())
        setStatus(m_status + QStringLiteral(" Ferme d'abord les jeux utilisant ce runner."));
    Q_EMIT changed();
}

void DxvkManager::refreshState()
{
    m_installed = false;
    m_canRestore = false;
    QFileInfo manifestInfo(manifestPath());
    if (!manifestInfo.exists()) {
        m_status = QStringLiteral("DXVK d'origine : aucune modification gérée par Wine Mobile Launcher.");
        return;
    }

    QJsonObject manifest;
    QString error;
    if (!readManifest(&manifest, &error)) {
        m_status = QStringLiteral("Sauvegarde DXVK illisible : ") + error;
        return;
    }

    m_canRestore = true;
    m_installed = isInstalledManifestValid(manifest);
    if (m_installed) {
        m_status = QStringLiteral("DXVK A6xx ARM64X %1 installé.").arg(version());
    } else {
        m_status = QStringLiteral("Remplacement DXVK incomplet ou modifié. Restaure les DLL d'origine avant toute nouvelle installation.");
    }
}

bool DxvkManager::verifyArchive(const QString &path, QString *error) const
{
    const QFileInfo info(path);
    if (!info.isFile() || info.size() != DxvkPackage::FileSize) {
        if (error)
            *error = QStringLiteral("Taille du paquet DXVK incorrecte.");
        return false;
    }
    const QString digest = sha256File(path, error);
    if (digest.isEmpty())
        return false;
    if (digest.compare(QString::fromLatin1(DxvkPackage::Sha256), Qt::CaseInsensitive) != 0) {
        if (error)
            *error = QStringLiteral("SHA-256 du paquet DXVK incorrect : téléchargement rejeté.");
        return false;
    }
    return true;
}

bool DxvkManager::processArchive(const QString &archivePath,
                                 const QStringList &arguments,
                                 QByteArray *output, QString *error) const
{
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (tar.isEmpty()) {
        if (error)
            *error = QStringLiteral("Commande « tar » introuvable.");
        return false;
    }
    QProcess process;
    process.setProgram(tar);
    process.setArguments(QStringList{QStringLiteral("--zstd")} + arguments);
    process.start();
    if (!process.waitForStarted(5000)) {
        if (error)
            *error = QStringLiteral("Impossible de démarrer tar : ") + process.errorString();
        return false;
    }
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error)
            *error = QStringLiteral("Lecture du paquet DXVK trop longue (tar --zstd).");
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) {
            const QString details = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
            *error = QStringLiteral("Impossible de lire le paquet DXVK")
                     + (details.isEmpty() ? QStringLiteral(".") : QStringLiteral(" : ") + details);
        }
        return false;
    }
    if (output)
        *output = process.readAllStandardOutput();
    return true;
}

bool DxvkManager::readPackage(const QString &path, QList<PackageFile> *files,
                              QString *error) const
{
    QByteArray listing;
    if (!processArchive(path, {QStringLiteral("-tf"), path}, &listing, error))
        return false;

    QHash<QString, QString> archiveEntries;
    QString profileEntry;
    const QList<QByteArray> lines = listing.split('\n');
    for (const QByteArray &line : lines) {
        const QString raw = QString::fromUtf8(line).trimmed();
        if (raw.isEmpty())
            continue;
        if (raw.startsWith(QLatin1Char('/'))) {
            if (error)
                *error = QStringLiteral("Le paquet DXVK contient un chemin absolu.");
            return false;
        }
        const QString normalized = DxvkPackage::normalizeArchivePath(raw);
        if (normalized.isEmpty()) {
            if (raw.contains(QStringLiteral(".."))) {
                if (error)
                    *error = QStringLiteral("Le paquet DXVK contient un chemin non sûr.");
                return false;
            }
            continue;
        }
        if (normalized == QLatin1String("profile.json")) {
            if (!profileEntry.isEmpty()) {
                if (error)
                    *error = QStringLiteral("Le paquet DXVK contient plusieurs profile.json.");
                return false;
            }
            profileEntry = raw;
            continue;
        }
        if (!DxvkPackage::isManagedDllPath(normalized))
            continue;
        if (archiveEntries.contains(normalized)) {
            if (error)
                *error = QStringLiteral("Entrée DXVK dupliquée : ") + normalized;
            return false;
        }
        archiveEntries.insert(normalized, raw);
    }

    if (profileEntry.isEmpty()) {
        if (error)
            *error = QStringLiteral("Paquet DXVK invalide : profile.json absent.");
        return false;
    }
    QByteArray profileBytes;
    if (!processArchive(path, {QStringLiteral("-xOf"), path, profileEntry},
                        &profileBytes, error))
        return false;
    QJsonParseError parseError;
    const QJsonDocument profile = QJsonDocument::fromJson(profileBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !profile.isObject()
        || profile.object().value(QLatin1String("type")).toString() != QLatin1String("DXVK-Linux")) {
        if (error)
            *error = QStringLiteral("Le paquet téléchargé n'est pas un composant DXVK Linux.");
        return false;
    }

    QList<PackageFile> extracted;
    for (const QString &arch : {QStringLiteral("aarch64-windows"),
                                QStringLiteral("i386-windows")}) {
        QStringList missingDlls;
        bool hasD3d11 = false;
        bool hasDxgi = false;
        for (const QString &dll : DxvkPackage::dllNames()) {
            const QString relative = QStringLiteral("files/lib/wine/dxvk/")
                                     + arch + QLatin1Char('/') + dll;
            const auto found = archiveEntries.constFind(relative);
            if (found == archiveEntries.cend()) {
                missingDlls.append(dll);
                continue;
            }

            QByteArray contents;
            if (!processArchive(path, {QStringLiteral("-xOf"), path, found.value()},
                                &contents, error))
                return false;
            const bool valid = arch == QLatin1String("aarch64-windows")
                                   ? DxvkPackage::isArm64EcPe(contents)
                                   : DxvkPackage::isI386Pe(contents);
            if (!valid) {
                if (error)
                    *error = QStringLiteral("Architecture PE inattendue dans le paquet : ") + relative;
                return false;
            }
            extracted.append({relative, contents});
            hasD3d11 |= dll == QLatin1String("d3d11.dll");
            hasDxgi |= dll == QLatin1String("dxgi.dll");
        }
        if (!missingDlls.isEmpty() || !hasD3d11 || !hasDxgi) {
            if (error) {
                *error = QStringLiteral("Le paquet DXVK est incomplet pour %1. DLL manquantes : %2")
                             .arg(arch, missingDlls.isEmpty()
                                           ? QStringLiteral("d3d11.dll ou dxgi.dll")
                                           : missingDlls.join(QStringLiteral(", ")));
            }
            return false;
        }
    }

    if (extracted.isEmpty()) {
        if (error)
            *error = QStringLiteral("Aucune DLL DXVK utilisable dans le paquet.");
        return false;
    }
    *files = extracted;
    return true;
}

bool DxvkManager::ensureDestinationSafe(const QString &relativePath,
                                       QString *absolutePath, QString *error) const
{
    if (!DxvkPackage::isManagedDllPath(relativePath)) {
        if (error)
            *error = QStringLiteral("Chemin DXVK refusé : ") + relativePath;
        return false;
    }
    const QString absolute = QDir(m_runnerRoot).filePath(relativePath);
    const QFileInfo destination(absolute);
    const QString parent = destination.absolutePath();
    const QString canonicalParent = QFileInfo(parent).canonicalFilePath();
    if (canonicalParent.isEmpty()
        || (canonicalParent != m_runnerRoot
            && !canonicalParent.startsWith(m_runnerRoot + QLatin1Char('/')))) {
        if (error)
            *error = QStringLiteral("Le dossier de destination DXVK n'est pas dans le runner : ") + relativePath;
        return false;
    }
    if ((destination.exists() && !destination.isFile() && !destination.isSymLink())
        || (destination.isSymLink() && destination.exists() && !destination.isFile())) {
        if (error)
            *error = QStringLiteral("La destination DXVK n'est pas un fichier régulier : ") + relativePath;
        return false;
    }
    *absolutePath = absolute;
    return true;
}

bool DxvkManager::saveOriginalFile(const QString &source, const QString &backup,
                                   QJsonObject *entry, QString *error) const
{
    const QFileInfo info(source);
    const bool symlink = info.isSymLink();
    const bool exists = info.exists() || symlink;
    entry->insert(QStringLiteral("existed"), exists);
    entry->insert(QStringLiteral("permissions"), static_cast<int>(info.permissions()));
    if (!exists)
        return true;

    if (symlink) {
        QByteArray target;
        if (!readLinkBytes(source, &target)) {
            if (error)
                *error = QStringLiteral("Impossible de sauvegarder le lien symbolique ") + source;
            return false;
        }
        entry->insert(QStringLiteral("symlink"), true);
        entry->insert(QStringLiteral("linkTarget"), QString::fromLatin1(target.toBase64()));
        return true;
    }

    if (!info.isFile()) {
        if (error)
            *error = QStringLiteral("La DLL d'origine n'est pas un fichier régulier : ") + source;
        return false;
    }
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Impossible de lire la DLL d'origine %1 : %2")
                         .arg(source, input.errorString());
        return false;
    }
    QSaveFile output(backup);
    output.setDirectWriteFallback(false);
    if (!output.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Impossible de sauvegarder %1 : %2")
                         .arg(source, output.errorString());
        return false;
    }
    while (!input.atEnd()) {
        const QByteArray chunk = input.read(1024 * 1024);
        if (chunk.isEmpty() && input.error() != QFileDevice::NoError) {
            if (error)
                *error = QStringLiteral("Lecture incomplète de la DLL d'origine : ") + source;
            output.cancelWriting();
            return false;
        }
        if (output.write(chunk) != chunk.size()) {
            if (error)
                *error = QStringLiteral("Sauvegarde incomplète de %1 : %2")
                             .arg(source, output.errorString());
            output.cancelWriting();
            return false;
        }
    }
    if (!output.commit()) {
        if (error)
            *error = QStringLiteral("Impossible de valider la sauvegarde de %1 : %2")
                         .arg(source, output.errorString());
        return false;
    }
    entry->insert(QStringLiteral("backup"), QFileInfo(backup).fileName());
    entry->insert(QStringLiteral("backupSha256"), sha256File(backup));
    return true;
}

bool DxvkManager::createOriginalBackups(const QList<PackageFile> &files,
                                        QJsonObject *manifest, QString *error)
{
    const QString directory = stateDirectory();
    const QFileInfo stateInfo(directory);
    if (stateInfo.exists()) {
        const QStringList contents = QDir(directory).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
        if (!contents.isEmpty()) {
            if (error)
                *error = QStringLiteral("Un dossier de sauvegarde DXVK sans manifeste existe déjà : ") + directory;
            return false;
        }
    }
    const QString backupDir = directory + QStringLiteral("/backups");
    if (!QDir().mkpath(backupDir)) {
        if (error)
            *error = QStringLiteral("Impossible de créer le dossier de sauvegarde DXVK.");
        return false;
    }

    QJsonArray entries;
    for (qsizetype i = 0; i < files.size(); ++i) {
        const PackageFile &file = files.at(i);
        QString destination;
        if (!ensureDestinationSafe(file.relativePath, &destination, error))
            return false;
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), file.relativePath);
        const QString backup = backupDir + QStringLiteral("/%1.bin").arg(i, 3, 10, QLatin1Char('0'));
        if (!saveOriginalFile(destination, backup, &entry, error))
            return false;
        entries.append(entry);
    }

    *manifest = QJsonObject{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("runnerRoot"), m_runnerRoot},
        {QStringLiteral("component"), QStringLiteral("DXVK")},
        {QStringLiteral("packageVersion"), QString::fromLatin1(DxvkPackage::Version)},
        {QStringLiteral("state"), QStringLiteral("installing")},
        {QStringLiteral("files"), entries}
    };
    return writeManifest(*manifest, error);
}

bool DxvkManager::writeManifest(const QJsonObject &manifest, QString *error) const
{
    return writeJsonFile(manifestPath(), manifest, error);
}

bool DxvkManager::readManifest(QJsonObject *manifest, QString *error) const
{
    QFile file(manifestPath());
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Manifeste absent ou illisible : ") + file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = QStringLiteral("Le manifeste JSON est corrompu.");
        return false;
    }
    *manifest = document.object();
    return validateManifest(*manifest, error);
}

bool DxvkManager::validateManifest(const QJsonObject &manifest, QString *error) const
{
    if (manifest.value(QLatin1String("schema")).toInt() != 1
        || manifest.value(QLatin1String("runnerRoot")).toString() != m_runnerRoot
        || manifest.value(QLatin1String("component")).toString() != QLatin1String("DXVK")) {
        if (error)
            *error = QStringLiteral("Le manifeste ne correspond pas à ce runner.");
        return false;
    }
    const QJsonArray entries = manifest.value(QLatin1String("files")).toArray();
    if (entries.isEmpty()) {
        if (error)
            *error = QStringLiteral("Le manifeste ne contient aucune DLL sauvegardée.");
        return false;
    }
    QSet<QString> seen;
    const QString backupDir = QFileInfo(stateDirectory() + QStringLiteral("/backups")).canonicalFilePath();
    for (const QJsonValue &value : entries) {
        const QJsonObject entry = value.toObject();
        const QString path = entry.value(QLatin1String("path")).toString();
        if (!DxvkPackage::isManagedDllPath(path) || seen.contains(path)) {
            if (error)
                *error = QStringLiteral("Entrée de sauvegarde DXVK invalide : ") + path;
            return false;
        }
        seen.insert(path);
        if (!entry.value(QLatin1String("existed")).toBool())
            continue;
        if (entry.value(QLatin1String("symlink")).toBool()) {
            if (QByteArray::fromBase64(entry.value(QLatin1String("linkTarget")).toString().toLatin1()).isEmpty()) {
                if (error)
                    *error = QStringLiteral("Cible de lien symbolique manquante pour ") + path;
                return false;
            }
            continue;
        }
        const QString backupName = entry.value(QLatin1String("backup")).toString();
        if (backupName.isEmpty() || backupName.contains(QLatin1Char('/'))
            || backupName == QLatin1String(".") || backupName == QLatin1String("..")) {
            if (error)
                *error = QStringLiteral("Nom de sauvegarde invalide pour ") + path;
            return false;
        }
        const QString backup = stateDirectory() + QStringLiteral("/backups/") + backupName;
        const QFileInfo backupInfo(backup);
        const QString canonicalBackup = backupInfo.canonicalFilePath();
        if (!backupInfo.isFile() || canonicalBackup.isEmpty()
            || (canonicalBackup != backupDir
                && !canonicalBackup.startsWith(backupDir + QLatin1Char('/')))) {
            if (error)
                *error = QStringLiteral("Sauvegarde originale absente pour ") + path;
            return false;
        }
        const QString digest = sha256File(backup);
        if (digest.isEmpty()
            || digest.compare(entry.value(QLatin1String("backupSha256")).toString(),
                              Qt::CaseInsensitive) != 0) {
            if (error)
                *error = QStringLiteral("Sauvegarde originale altérée pour ") + path;
            return false;
        }
    }
    return true;
}

bool DxvkManager::isInstalledManifestValid(const QJsonObject &manifest) const
{
    if (manifest.value(QLatin1String("state")).toString() != QLatin1String("installed"))
        return false;
    const QJsonObject expected = manifest.value(QLatin1String("installedSha256")).toObject();
    if (expected.isEmpty())
        return false;
    const QJsonArray entries = manifest.value(QLatin1String("files")).toArray();
    for (const QJsonValue &value : entries) {
        const QString relative = value.toObject().value(QLatin1String("path")).toString();
        QString destination;
        if (!ensureDestinationSafe(relative, &destination))
            return false;
        const QString actual = sha256File(destination);
        if (actual.isEmpty() || actual.compare(expected.value(relative).toString(),
                                               Qt::CaseInsensitive) != 0)
            return false;
    }
    return true;
}

bool DxvkManager::applyPackageFile(const PackageFile &file, QString *error) const
{
    QString destination;
    if (!ensureDestinationSafe(file.relativePath, &destination, error))
        return false;
    const auto permissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner
                             | QFileDevice::ReadGroup | QFileDevice::ReadOther;
    return writeRegularFile(destination, file.contents, permissions, error);
}

bool DxvkManager::installPackage(const QList<PackageFile> &files, QString *error)
{
    if (files.isEmpty()) {
        if (error)
            *error = QStringLiteral("Le paquet DXVK ne contient aucune DLL.");
        return false;
    }

    if (QFileInfo::exists(manifestPath())) {
        QJsonObject existing;
        if (!readManifest(&existing, error))
            return false;
        if (isInstalledManifestValid(existing)) {
            if (error)
                *error = QStringLiteral("Cette version DXVK est déjà installée sur ce runner.");
            return false;
        }
        if (error)
            *error = QStringLiteral("Une installation DXVK existe déjà ou est incomplète. Restaure d'abord les DLL d'origine.");
        return false;
    }

    QJsonObject manifest;
    if (!createOriginalBackups(files, &manifest, error)) {
        QDir(stateDirectory()).removeRecursively();
        return false;
    }

    QJsonObject installedHashes;
    for (const PackageFile &file : files) {
        if (!applyPackageFile(file, error)) {
            QString restoreError;
            if (!restoreManifest(manifest, &restoreError) && error)
                *error += QStringLiteral(" La restauration automatique a échoué : ") + restoreError;
            return false;
        }
        installedHashes.insert(file.relativePath,
                               QString::fromLatin1(QCryptographicHash::hash(
                                   file.contents, QCryptographicHash::Sha256).toHex()));
    }

    manifest.insert(QStringLiteral("state"), QStringLiteral("installed"));
    manifest.insert(QStringLiteral("installedSha256"), installedHashes);
    if (!writeManifest(manifest, error)) {
        QString restoreError;
        if (!restoreManifest(manifest, &restoreError) && error)
            *error += QStringLiteral(" La restauration automatique a échoué : ") + restoreError;
        return false;
    }
    return true;
}

bool DxvkManager::restoreEntry(const QJsonObject &entry, QString *error) const
{
    const QString relative = entry.value(QLatin1String("path")).toString();
    QString destination;
    if (!ensureDestinationSafe(relative, &destination, error))
        return false;

    if (!entry.value(QLatin1String("existed")).toBool()) {
        if (QFileInfo(destination).exists() || QFileInfo(destination).isSymLink()) {
            if (!QFile::remove(destination)) {
                if (error)
                    *error = QStringLiteral("Impossible de retirer la DLL créée par DXVK : ") + relative;
                return false;
            }
        }
        return true;
    }

    if (entry.value(QLatin1String("symlink")).toBool()) {
        const QByteArray target =
            QByteArray::fromBase64(entry.value(QLatin1String("linkTarget")).toString().toLatin1());
        if (QFileInfo(destination).exists() || QFileInfo(destination).isSymLink())
            QFile::remove(destination);
        const QByteArray nativeDestination = QFile::encodeName(destination);
        if (::symlink(target.constData(), nativeDestination.constData()) != 0) {
            if (error)
                *error = QStringLiteral("Impossible de restaurer le lien symbolique : ") + relative;
            return false;
        }
        return true;
    }

    const QString backupName = entry.value(QLatin1String("backup")).toString();
    const QString backup = stateDirectory() + QStringLiteral("/backups/") + backupName;
    QFile input(backup);
    if (!input.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Impossible de lire la sauvegarde de ") + relative;
        return false;
    }
    const QByteArray contents = input.readAll();
    const auto permissions =
        static_cast<QFileDevice::Permissions>(entry.value(QLatin1String("permissions")).toInt());
    return writeRegularFile(destination, contents, permissions, error);
}

bool DxvkManager::restoreManifest(const QJsonObject &manifest, QString *error)
{
    if (!validateManifest(manifest, error))
        return false;
    const QJsonArray entries = manifest.value(QLatin1String("files")).toArray();
    for (const QJsonValue &value : entries) {
        if (!restoreEntry(value.toObject(), error))
            return false;
    }
    if (!QDir(stateDirectory()).removeRecursively()) {
        if (error)
            *error = QStringLiteral("Les DLL sont restaurées, mais le dossier de sauvegarde n'a pas pu être supprimé.");
        return false;
    }
    return true;
}

void DxvkManager::installAdreno6xx(const QString &protonDir)
{
    if (m_busy)
        return;
    inspectRunner(protonDir);
    QString reason;
    if (!validateRunner(&reason)) {
        setStatus(reason);
        return;
    }
    if (runnerInUse()) {
        setStatus(QStringLiteral("Ferme les jeux utilisant ce GE-Proton avant de modifier ses DLL."));
        return;
    }

    QJsonObject existing;
    if (QFileInfo::exists(manifestPath())) {
        if (!readManifest(&existing, &reason)) {
            setStatus(QStringLiteral("Installation refusée : ") + reason);
            return;
        }
        if (isInstalledManifestValid(existing)) {
            setStatus(QStringLiteral("DXVK A6xx ARM64X %1 est déjà installé.").arg(version()));
            return;
        }
        setStatus(QStringLiteral("Une installation DXVK est déjà présente ou incomplète. Restaure d'abord les DLL d'origine."));
        return;
    }

    const QString cachedArchive = archivePath();
    if (verifyArchive(cachedArchive)) {
        setBusy(true);
        m_progress = 100;
        setStatus(QStringLiteral("Paquet vérifié. Installation des DLL DXVK…"));
        QList<PackageFile> files;
        if (!readPackage(cachedArchive, &files, &reason)
            || !installPackage(files, &reason)) {
            refreshState();
            setStatus(QStringLiteral("Installation DXVK refusée : ") + reason);
        } else {
            refreshState();
            setStatus(QStringLiteral("DXVK A6xx ARM64X %1 installé.").arg(version()));
        }
        setBusy(false);
        Q_EMIT changed();
        return;
    }
    QFile::remove(cachedArchive);

    const QFileInfo archiveInfo(cachedArchive);
    if (!QDir().mkpath(archiveInfo.absolutePath())) {
        setStatus(QStringLiteral("Impossible de créer le cache de téléchargement DXVK."));
        return;
    }
    m_archivePath = cachedArchive;
    m_downloadFile = std::make_unique<QSaveFile>(m_archivePath);
    m_downloadFile->setDirectWriteFallback(false);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        setStatus(QStringLiteral("Impossible de préparer le téléchargement DXVK : ")
                  + m_downloadFile->errorString());
        m_downloadFile.reset();
        return;
    }

    m_cancelRequested = false;
    m_downloadWriteFailed = false;
    m_progress = 0;
    setBusy(true);
    setStatus(QStringLiteral("Téléchargement de DXVK A6xx ARM64X %1…").arg(version()));

    QNetworkRequest request{QUrl(QString::fromLatin1(DxvkPackage::ReleaseUrl))};
    request.setRawHeader("User-Agent", "Wine-Mobile-Launcher");
    request.setRawHeader("Accept", "application/octet-stream");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(120000);
    m_reply = m_network->get(request);

    connect(m_reply, &QNetworkReply::readyRead, this, [this]() {
        if (!m_reply || !m_downloadFile)
            return;
        const QByteArray chunk = m_reply->readAll();
        if (m_downloadFile->size() + chunk.size() > DxvkPackage::FileSize
            || m_downloadFile->write(chunk) != chunk.size()) {
            m_downloadWriteFailed = true;
            m_reply->abort();
        }
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
        if (total > 0)
            m_progress = static_cast<int>(qBound<qint64>(qint64(0), received * 100 / total, qint64(100)));
        Q_EMIT changed();
    });
    connect(m_reply, &QNetworkReply::finished, this, &DxvkManager::finishDownload);
}

void DxvkManager::finishDownload()
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    if (!reply)
        return;

    if (m_downloadFile && reply->bytesAvailable() > 0) {
        const QByteArray chunk = reply->readAll();
        if (m_downloadFile->size() + chunk.size() > DxvkPackage::FileSize
            || m_downloadFile->write(chunk) != chunk.size())
            m_downloadWriteFailed = true;
    }
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError networkError = reply->error();
    const QString networkMessage = reply->errorString();
    reply->deleteLater();

    if (m_cancelRequested) {
        if (m_downloadFile)
            m_downloadFile->cancelWriting();
        m_downloadFile.reset();
        QFile::remove(m_archivePath);
        m_progress = -1;
        setBusy(false);
        setStatus(QStringLiteral("Téléchargement DXVK annulé."));
        return;
    }

    if (!m_downloadFile || m_downloadWriteFailed
        || networkError != QNetworkReply::NoError || httpStatus != 200) {
        if (m_downloadFile)
            m_downloadFile->cancelWriting();
        m_downloadFile.reset();
        QFile::remove(m_archivePath);
        m_progress = -1;
        setBusy(false);
        setStatus(QStringLiteral("Échec du téléchargement DXVK : ")
                  + (m_downloadWriteFailed
                         ? QStringLiteral("écriture du fichier impossible ou taille de téléchargement excessive.")
                         : networkMessage));
        return;
    }

    if (!m_downloadFile->commit()) {
        const QString message = m_downloadFile->errorString();
        m_downloadFile.reset();
        QFile::remove(m_archivePath);
        setBusy(false);
        setStatus(QStringLiteral("Impossible de terminer le téléchargement DXVK : ") + message);
        return;
    }
    m_downloadFile.reset();

    QString error;
    if (!verifyArchive(m_archivePath, &error)) {
        QFile::remove(m_archivePath);
        setBusy(false);
        setStatus(QStringLiteral("Paquet DXVK rejeté : ") + error);
        return;
    }

    setStatus(QStringLiteral("Téléchargement vérifié. Validation du format ARM64X…"));
    QList<PackageFile> files;
    if (!readPackage(m_archivePath, &files, &error)
        || !installPackage(files, &error)) {
        setBusy(false);
        setStatus(QStringLiteral("Installation DXVK refusée : ") + error);
        refreshState();
        Q_EMIT changed();
        return;
    }

    m_progress = 100;
    refreshState();
    setBusy(false);
    setStatus(QStringLiteral("DXVK A6xx ARM64X %1 téléchargé, vérifié et installé.").arg(version()));
    Q_EMIT changed();
}

void DxvkManager::restoreOriginal(const QString &protonDir)
{
    if (m_busy)
        return;
    inspectRunner(protonDir);
    QString error;
    if (!validateRunner(&error)) {
        setStatus(error);
        return;
    }
    if (runnerInUse()) {
        setStatus(QStringLiteral("Ferme les jeux utilisant ce GE-Proton avant de restaurer ses DLL."));
        return;
    }
    QJsonObject manifest;
    if (!readManifest(&manifest, &error)) {
        setStatus(QFileInfo::exists(manifestPath())
                      ? QStringLiteral("Restauration refusée : ") + error
                      : QStringLiteral("Aucun remplacement DXVK à restaurer."));
        return;
    }

    setBusy(true);
    setStatus(QStringLiteral("Restauration des DLL originales de GE-Proton…"));
    if (!restoreManifest(manifest, &error)) {
        refreshState();
        setBusy(false);
        setStatus(QStringLiteral("Restauration DXVK incomplète : ") + error);
        Q_EMIT changed();
        return;
    }
    refreshState();
    setBusy(false);
    setStatus(QStringLiteral("DLL DXVK originales de GE-Proton restaurées."));
    Q_EMIT changed();
}

void DxvkManager::cancelDownload()
{
    if (!m_reply)
        return;
    m_cancelRequested = true;
    m_reply->abort();
}
