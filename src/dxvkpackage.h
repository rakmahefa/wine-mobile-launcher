#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <algorithm>

namespace DxvkPackage {

inline constexpr char FileName[] = "dxvk-gplasync-arm64ec-3.2.1-a6xx-1-linux.wcp";
inline constexpr char Version[] = "3.2.1-a6xx-1";
inline constexpr char ReleaseUrl[] =
    "https://github.com/Droid-Deck/DroidDeck-Components/releases/download/"
    "Dxvk-gplasync-Linux/dxvk-gplasync-arm64ec-3.2.1-a6xx-1-linux.wcp";
inline constexpr char Sha256[] =
    "6bcdc07c803cc51fee0599db00e40105a8aa13dc418d56c711d959b63080045d";
inline constexpr qint64 FileSize = 6551296;

inline const QStringList dllNames()
{
    // d3d8.dll is deliberately left untouched: Proton's steampipe fixups
    // expect its own copy even when a DXVK bundle does not provide one.
    return {
        QStringLiteral("d3d9.dll"),
        QStringLiteral("d3d10.dll"),
        QStringLiteral("d3d10_1.dll"),
        QStringLiteral("d3d10core.dll"),
        QStringLiteral("d3d11.dll"),
        QStringLiteral("dxgi.dll")
    };
}

inline QString normalizeArchivePath(QString path)
{
    path.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (path.startsWith(QStringLiteral("./")))
        path.remove(0, 2);
    if (path.startsWith(QLatin1Char('/')))
        return {};
    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.contains(QStringLiteral("..")) || parts.contains(QStringLiteral(".")))
        return {};
    return parts.join(QLatin1Char('/'));
}

inline bool isManagedDllPath(const QString &path)
{
    const QString prefix = QStringLiteral("files/lib/wine/dxvk/");
    if (!path.startsWith(prefix))
        return false;
    const QString relative = path.mid(prefix.size());
    const int slash = relative.indexOf(QLatin1Char('/'));
    if (slash <= 0)
        return false;
    const QString arch = relative.left(slash);
    const QString name = relative.mid(slash + 1);
    return (arch == QLatin1String("aarch64-windows")
            || arch == QLatin1String("i386-windows"))
           && !name.contains(QLatin1Char('/'))
           && dllNames().contains(name);
}

inline quint16 read16(const QByteArray &bytes, qsizetype offset, bool *ok)
{
    if (offset < 0 || offset + 2 > bytes.size()) {
        *ok = false;
        return 0;
    }
    const auto *p = reinterpret_cast<const unsigned char *>(bytes.constData() + offset);
    return static_cast<quint16>(p[0] | (static_cast<quint16>(p[1]) << 8));
}

inline quint32 read32(const QByteArray &bytes, qsizetype offset, bool *ok)
{
    if (offset < 0 || offset + 4 > bytes.size()) {
        *ok = false;
        return 0;
    }
    const auto *p = reinterpret_cast<const unsigned char *>(bytes.constData() + offset);
    return static_cast<quint32>(p[0])
           | (static_cast<quint32>(p[1]) << 8)
           | (static_cast<quint32>(p[2]) << 16)
           | (static_cast<quint32>(p[3]) << 24);
}

inline quint64 read64(const QByteArray &bytes, qsizetype offset, bool *ok)
{
    if (offset < 0 || offset + 8 > bytes.size()) {
        *ok = false;
        return 0;
    }
    const auto *p = reinterpret_cast<const unsigned char *>(bytes.constData() + offset);
    quint64 result = 0;
    for (int i = 0; i < 8; ++i)
        result |= static_cast<quint64>(p[i]) << (i * 8);
    return result;
}

inline bool hasPeSignature(const QByteArray &bytes, quint16 expectedMachine,
                           quint16 expectedOptionalMagic)
{
    if (bytes.size() < 0x40 || bytes.at(0) != 'M' || bytes.at(1) != 'Z')
        return false;
    bool ok = true;
    const quint32 header = read32(bytes, 0x3c, &ok);
    if (!ok || header > static_cast<quint32>(bytes.size())
        || header + 24 > static_cast<quint32>(bytes.size()))
        return false;
    if (read32(bytes, header, &ok) != 0x00004550 || !ok)
        return false;
    if (read16(bytes, header + 4, &ok) != expectedMachine || !ok)
        return false;
    const quint16 optionalSize = read16(bytes, header + 20, &ok);
    const quint16 optionalMagic = read16(bytes, header + 24, &ok);
    return ok && optionalSize >= 2 && optionalMagic == expectedOptionalMagic;
}

// Validate the ARM64X marker using the PE load-config guard EH continuation
// table, matching the ARM64X check used by DroidDeck's component installer.
// A plain ARM64 or ARM64EC-only DLL is not accepted for an ARM64X Proton.
inline bool isArm64xPe(const QByteArray &bytes)
{
    if (bytes.size() < 0x40 || bytes.at(0) != 'M' || bytes.at(1) != 'Z')
        return false;
    bool ok = true;
    const quint32 header = read32(bytes, 0x3c, &ok);
    if (!ok || header + 24 > static_cast<quint32>(bytes.size()))
        return false;
    if (read32(bytes, header, &ok) != 0x00004550 || !ok)
        return false;
    if (read16(bytes, header + 4, &ok) != 0xaa64 || !ok)
        return false;

    const quint16 sections = read16(bytes, header + 6, &ok);
    const quint16 optionalSize = read16(bytes, header + 20, &ok);
    const qsizetype optional = static_cast<qsizetype>(header) + 24;
    if (!ok || optionalSize < 200 || optional + optionalSize > bytes.size()
        || read16(bytes, optional, &ok) != 0x20b || !ok)
        return false;

    // IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG is data-directory index 10.
    const quint32 loadConfigRva = read32(bytes, optional + 112 + 10 * 8, &ok);
    if (!ok || loadConfigRva == 0)
        return false;

    const qsizetype sectionTable = optional + optionalSize;
    qsizetype loadConfigOffset = -1;
    for (quint16 i = 0; i < sections; ++i) {
        const qsizetype section = sectionTable + static_cast<qsizetype>(i) * 40;
        const quint32 rawSize = read32(bytes, section + 8, &ok);
        const quint32 virtualAddress = read32(bytes, section + 12, &ok);
        const quint32 rawOffset = read32(bytes, section + 20, &ok);
        if (!ok || section + 40 > bytes.size())
            return false;
        const quint64 span = qMax<quint64>(rawSize, 1);
        if (loadConfigRva >= virtualAddress
            && static_cast<quint64>(loadConfigRva) < static_cast<quint64>(virtualAddress) + span) {
            loadConfigOffset = static_cast<qsizetype>(rawOffset)
                               + static_cast<qsizetype>(loadConfigRva - virtualAddress);
            break;
        }
    }
    if (loadConfigOffset < 0 || loadConfigOffset + 0xd0 > bytes.size())
        return false;

    const quint32 loadConfigSize = read32(bytes, loadConfigOffset, &ok);
    const quint64 guardEhContinuationTable =
        read64(bytes, loadConfigOffset + 0xc8, &ok);
    return ok && loadConfigSize >= 0xd0 && guardEhContinuationTable != 0;
}

inline bool isI386Pe(const QByteArray &bytes)
{
    return hasPeSignature(bytes, 0x014c, 0x010b);
}

} // namespace DxvkPackage
